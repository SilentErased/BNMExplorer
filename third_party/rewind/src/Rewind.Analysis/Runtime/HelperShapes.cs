using System.Buffers.Binary;
using Rewind.Analysis.Arm64;
using Rewind.Binary;
using Iced.Intel;
using Rewind.Model;
using Decoder = Iced.Intel.Decoder;

namespace Rewind.Analysis.Runtime;

/// <summary>
/// Finds runtime support functions whose own few instructions say what they are, where no signature library
/// recognized them.
/// </summary>
public static class HelperShapes
{
    private static readonly bool NoWidened = Environment.GetEnvironmentVariable("REWIND_NO_WIDENED_HELPERS") != null;

    /// <summary>Adds what the code shows to <paramref name="helpers"/>; returns a line for the log, or null.</summary>
    public static string? Identify(Il2CppModel model, ModelCodeContext context, CodeIndex code, RuntimeHelpers helpers)
    {
        if (model.Image.Arch != Rewind.Binary.CpuArch.X64) return null;
        var found = new List<string>();
        if (!NoWidened && AddWidenedTargets(model, context, code, helpers) is > 0 and var widened)
            found.Add($"{widened} called through a function that only widens arguments");
        if (!NoAccessors && AddArrayAccessors(model, context, code, helpers) is { Count: > 0 } accessors)
            found.Add($"{accessors.Count} array element accessors (" + string.Join(", ", accessors.Take(8).Select(a => $"0x{a:X}")) + (accessors.Count > 8 ? ", ...)" : ")"));
        return found.Count == 0 ? null : "shapes:   found by their code: " + string.Join("; ", found);
    }

    internal static HelperInfo? array_forwarder(ModelCodeContext context, CodeIndex code, RuntimeHelpers helpers, ulong address)
    {
        const uint widen_length = 0x2a0103e1;
        if (NoWidened || context.Image.Arch != CpuArch.Arm64 || (address & 3) != 0 ||
            context.IsManaged(address) || helpers.At(address) != null || !context.Image.IsCodeAddress(address) ||
            !context.Image.TrySpan(address, 8, out var bytes) || BinaryPrimitives.ReadUInt32LittleEndian(bytes) != widen_length ||
            context.IsFunctionStart(address + 4)) return null;
        var jump = A64Decoder.Decode(BinaryPrimitives.ReadUInt32LittleEndian(bytes[4..]), address + 4);
        if (jump.Op != A64Op.B || jump.Target == address || context.IsManaged(jump.Target)) return null;
        var target = code.ThunkTarget(jump.Target);
        if (context.IsManaged(target)) return null;
        var info = helpers.At(jump.Target) ?? helpers.At(target);
        return info?.Kind == HelperKind.SzArrayNew ? info with { Name = "SZArrayNew (unsigned array length)" } : null;
    }

    private static bool copy_register(A64Instruction ins, byte source, byte destination) =>
        ins is { Op: A64Op.Orr, Is64: true, Rn: A64Instruction.Zr, Amount: 0, Shift: A64Shift.Lsl } &&
        ins.Rm == source && ins.Rd == destination;

    internal static bool reference_exchange(ModelCodeContext context, ulong start)
    {
        if (context.Image.Arch != CpuArch.Arm64 || (start & 3) != 0 || !context.Image.IsCodeAddress(start) ||
            context.IsManaged(start) || !context.Image.TrySpan(start, 40, out _)) return false;
        A64Instruction read(int i) => A64Decoder.Decode(context.Image.U32(start + (ulong)i * 4), start + (ulong)i * 4);
        var move = read(0);
        byte pointer = move.Rd;
        if (pointer is < 3 or > 17 || !copy_register(move, 0, pointer)) return false;
        var next = context.NextFunctionStart(start);
        if (next != 0 && next < start + 40) return false;
        var store = read(4);
        return read(1) is { Op: A64Op.Ldaxr, Size: 8, Rd: 0 } load && load.Rn == pointer &&
            read(2) is { Op: A64Op.SubReg, Is64: true, SetFlags: true, Rd: A64Instruction.Zr, Rn: 0, Rm: 2, Amount: 0 } &&
            read(3) is { Op: A64Op.BCond, Cond: 1 } miss && miss.Target == start + 28 &&
            store is { Op: A64Op.Stlxr, Size: 8, Rd: 1, Ra: >= 3 and <= 17 } && store.Rn == pointer && store.Ra != pointer &&
            read(5) is { Op: A64Op.Cbnz, Is64: false } retry && retry.Rd == store.Ra && retry.Target == start + 4 &&
            read(6) is { Op: A64Op.B } done && done.Target == start + 32 &&
            read(7).Op == A64Op.Clrex && read(8).Word == 0xd5033bbf && read(9).Word == 0xd65f03c0;
    }

    internal static bool class_init_return(ModelCodeContext context, FunctionRole role)
    {
        if (context.Image.Arch != CpuArch.Arm64 || context.IsManaged(role.Address) || !context.Image.IsCodeAddress(role.Address) ||
            role.Sites < 100 || role.Share(SiteTrait.BehindFlag0) < 0.8 ||
            role.Share(SiteTrait.ResultUsed) < 0.9 || !context.Image.TrySpan(role.Address, 32, out _)) return false;
        var layout = KlassLayout.For(context.Model.Version, context.Image.PointerSize, context.Model.UnityVersion);
        if (role.TopFlagOffset != layout.Bitflags && role.TopFlagOffset != layout.Bitflags + 1) return false;
        A64Instruction read(int i) => A64Decoder.Decode(context.Image.U32(role.Address + (ulong)i * 4), role.Address + (ulong)i * 4);
        byte saved = read(1).Rd;
        return saved is >= 19 and <= 28 &&
            read(0) is { Op: A64Op.Stp, Mode: A64Mode.PreIndex, Rn: A64Instruction.Sp, Ra: 30, Size: 8, Imm: -16, Vector: false } save && save.Rd == saved &&
            copy_register(read(1), 0, saved) && read(2).Op == A64Op.Bl &&
            read(3) is { Op: A64Op.Ldr, Rd: 0, Size: 4, Mode: A64Mode.Offset, Vector: false } field && field.Rn == saved && field.Imm == layout.CctorStarted - 4 &&
            read(4) is { Op: A64Op.Cbnz, Rd: 0, Is64: false } failed && failed.Target == role.Address + 32 &&
            copy_register(read(5), saved, 0) &&
            read(6) is { Op: A64Op.Ldp, Mode: A64Mode.PostIndex, Rn: A64Instruction.Sp, Ra: 30, Size: 8, Imm: 16, Vector: false } restore &&
            restore.Rd == saved && read(7).Word == 0xd65f03c0;
    }

    internal static bool managed_rethrow(ModelCodeContext context, ulong start, IReadOnlyDictionary<ulong, string> imports)
    {
        var image = context.Image;
        if (image.Arch != CpuArch.Arm64 || image.PointerSize != 8 || (start & 3) != 0 ||
            !image.IsCodeAddress(start) || context.IsManaged(start) || !image.TrySpan(start, 8, out _)) return false;
        A64Instruction read(int i) => A64Decoder.Decode(image.U32(start + (ulong)i * 4), start + (ulong)i * 4);
        if (read(0) is { Op: A64Op.Str, Mode: A64Mode.PreIndex, Rd: 30, Rn: A64Instruction.Sp, Size: 8, Imm: -16, Vector: false } &&
            read(1) is { Op: A64Op.Bl } forward)
        {
            if (context.IsFunctionStart(start + 4) || context.IsManaged(forward.Target) || !image.IsCodeAddress(forward.Target)) return false;
            start = forward.Target;
        }
        if (!image.TrySpan(start, 36, out _) || read(0) is not { Op: A64Op.Stp, Mode: A64Mode.PreIndex, Rn: A64Instruction.Sp, Ra: 30, Size: 8, Imm: -16, Vector: false } save ||
            save.Rd is < 19 or > 28 || !copy_register(read(1), 0, save.Rd) || read(2).Word != 0x52800100 ||
            read(3) is not { Op: A64Op.Bl } allocate || imports.GetValueOrDefault(allocate.Target) != "__cxa_allocate_exception" ||
            read(4) is not { Op: A64Op.Adrp, Rd: 1 } page ||
            read(5) is not { Op: A64Op.AddImm, Is64: true, SetFlags: false, Rn: 1, Rd: 1 } offset ||
            !copy_register(read(6), A64Instruction.Zr, 2) ||
            read(7) is not { Op: A64Op.Str, Mode: A64Mode.Offset, Rn: 0, Size: 8, Imm: 0, Vector: false } store || store.Rd != save.Rd ||
            read(8) is not { Op: A64Op.Bl } raise || imports.GetValueOrDefault(raise.Target) != "__cxa_throw") return false;
        var type_info = page.Target + (ulong)offset.Imm;
        return type_info >= page.Target && image.IsMapped(type_info, 16) &&
            image.TryCString(image.U64(type_info + 8), 64) == "22Il2CppExceptionWrapper";
    }

    private static readonly bool NoAccessors = Environment.GetEnvironmentVariable("REWIND_NO_ACCESSOR_SHAPES") != null;

    /// <summary>
    /// An array type's own element accessors (GetAt, SetAt, GetAddressAt), which the compiler keeps as functions
    /// of their own, one per element type: the library has those of the types its builds used. Each is the
    /// bounds check and one access, and nothing else: "cmp edx, [rcx+max_length]; jae throw; one load, store or
    /// lea of [rcx+rdx*size+elements] from or into the argument or result register; ret", the throw being a call
    /// to the identified index-out-of-range thrower. Only accessors of values in one register come out this way
    /// (references go through a write barrier, structs are copied), which is what the translation takes.
    /// </summary>
    private static List<ulong> AddArrayAccessors(Il2CppModel model, ModelCodeContext context, CodeIndex code, RuntimeHelpers helpers)
    {
        var added = new List<ulong>();
        if (!helpers.ByAddress.Values.Any(i => i.Kind == HelperKind.ThrowIndexOutOfRange)) return added;
        foreach (ulong start in context.FunctionStarts)
        {
            if (context.IsManaged(start) || helpers.At(start) != null || ArrayAccessor(model, code, helpers, start) is not { } kind) continue;
            string name = kind switch { HelperKind.ArrayGetAt => "GetAt", HelperKind.ArraySetAt => "SetAt", _ => "GetAddressAt" };
            helpers.Add(start, kind == HelperKind.ArraySetAt
                ? new HelperInfo(kind, 3, false, false, name + " (by its code)")
                : new HelperInfo(kind, 2, false, true, name + " (by its code)"));
            added.Add(start);
        }
        return added;
    }

    private const int ArrayLengthOffset = 0x18, ArrayElementsOffset = 0x20;

    private static HelperKind? ArrayAccessor(Il2CppModel model, CodeIndex code, RuntimeHelpers helpers, ulong start)
    {
        List<Instruction> body = Decode(model, start, 8);
        int i = 0;
        int frame = 0;
        if (i < body.Count && body[i] is { Mnemonic: Mnemonic.Sub, Op0Register: Register.RSP, Op1Kind: OpKind.Immediate8to64 or OpKind.Immediate32to64 } sub)
        {
            frame = (int)sub.GetImmediate(1);
            i++;
        }
        // The bounds check.
        if (i + 1 >= body.Count || body[i] is not { Mnemonic: Mnemonic.Cmp, Op0Kind: OpKind.Register, Op1Kind: OpKind.Memory } check ||
            check.Op0Register is not (Register.EDX or Register.RDX) || check.MemoryBase != Register.RCX || check.MemoryIndex != Register.None ||
            check.MemoryDisplacement64 != ArrayLengthOffset)
            return null;
        if (body[i + 1] is not { Mnemonic: Mnemonic.Jae, Op0Kind: OpKind.NearBranch64 } jump || !Throws(model, code, helpers, jump.NearBranchTarget)) return null;
        i += 2;
        // The access.
        if (i >= body.Count) return null;
        Instruction access = body[i++];
        HelperKind kind;
        bool element(int operand) =>
            access.GetOpKind(operand) == OpKind.Memory && access.MemoryBase == Register.RCX && access.MemoryIndex == Register.RDX &&
            access.MemoryDisplacement64 == ArrayElementsOffset && access.MemorySegment == Register.DS;
        if (access.Mnemonic == Mnemonic.Lea && access.Op0Register == Register.RAX && element(1)) kind = HelperKind.ArrayGetAddressAt;
        else if (access.Mnemonic is Mnemonic.Mov or Mnemonic.Movss or Mnemonic.Movsd && element(0) && access.Op1Kind == OpKind.Register &&
                 access.Op1Register.GetFullRegister() is Register.R8 or Register.ZMM2)
            kind = HelperKind.ArraySetAt;
        else if (access.Mnemonic is Mnemonic.Mov or Mnemonic.Movzx or Mnemonic.Movsx or Mnemonic.Movss or Mnemonic.Movsd && element(1) &&
                 access.Op0Kind == OpKind.Register && access.Op0Register.GetFullRegister() is Register.RAX or Register.ZMM0)
            kind = HelperKind.ArrayGetAt;
        else return null;
        // Nothing else before the return.
        if (frame != 0)
        {
            if (i >= body.Count || body[i] is not { Mnemonic: Mnemonic.Add, Op0Register: Register.RSP } add || (int)add.GetImmediate(1) != frame) return null;
            i++;
        }
        return i < body.Count && body[i].Mnemonic == Mnemonic.Ret && body[i].OpCount == 0 ? kind : null;
    }

    /// <summary>Whether the code at the address calls or jumps to the index-out-of-range thrower first thing.</summary>
    private static bool Throws(Il2CppModel model, CodeIndex code, RuntimeHelpers helpers, ulong at)
    {
        List<Instruction> body = Decode(model, at, 1);
        return body.Count == 1 && body[0].Mnemonic is Mnemonic.Call or Mnemonic.Jmp && body[0].Op0Kind == OpKind.NearBranch64 &&
               (helpers.KindAt(body[0].NearBranchTarget) == HelperKind.ThrowIndexOutOfRange ||
                helpers.KindAt(code.ThunkTarget(body[0].NearBranchTarget)) == HelperKind.ThrowIndexOutOfRange);
    }

    private static List<Instruction> Decode(Il2CppModel model, ulong start, int count)
    {
        var list = new List<Instruction>();
        ReadOnlySpan<byte> bytes = model.Image.SpanToSectionEnd(start);
        if (bytes.Length == 0) return list;
        var decoder = Decoder.Create(64, new ByteArrayCodeReader(bytes[..Math.Min(bytes.Length, count * 15)].ToArray()), start);
        while (list.Count < count)
        {
            decoder.Decode(out Instruction ins);
            if (ins.IsInvalid) break;
            list.Add(ins);
            if (ins.FlowControl is FlowControl.Return or FlowControl.UnconditionalBranch) break;
        }
        return list;
    }

    /// <summary>
    /// A support function can be a wrapper that does nothing but widen its 32-bit arguments to 64 bits and jump to
    /// the function that does the work: SZArrayNew(klass, uint32 length) is "mov edx, edx; jmp Array::NewSpecific".
    /// The library recognizes the wrapper, but code built with whole-program optimization mostly calls the function
    /// behind it, passing the length already widened. That function does what the wrapper does, for every argument
    /// the wrapper can pass on, and is the same helper. (Not where something else is known to be there, nor a
    /// compiled method, nor where the wrapper does anything but widen a register into itself.)
    /// </summary>
    private static int AddWidenedTargets(Il2CppModel model, ModelCodeContext context, CodeIndex code, RuntimeHelpers helpers)
    {
        int added = 0;
        foreach (var (address, info) in helpers.ByAddress.ToList())
        {
            if (info.Kind == HelperKind.None || WidenedJumpTarget(model, address) is not { } next) continue;
            ulong target = code.ThunkTarget(next);
            foreach (ulong at in new[] { next, target }.Distinct())
            {
                if (at == address || context.IsManaged(at) || helpers.At(at) != null) continue;
                helpers.Add(at, info with { Name = info.Name + " (the function it widens its arguments for)" });
                added++;
            }
        }
        return added;
    }

    /// <summary>Where the function jumps when all it does before is "mov r32, r32" of an argument register into itself.</summary>
    private static ulong? WidenedJumpTarget(Il2CppModel model, ulong start)
    {
        ReadOnlySpan<byte> bytes = model.Image.SpanToSectionEnd(start);
        if (bytes.Length == 0) return null;
        var decoder = Decoder.Create(64, new ByteArrayCodeReader(bytes[..Math.Min(bytes.Length, 64)].ToArray()), start);
        bool widens = false;
        for (int i = 0; i < 5; i++)
        {
            decoder.Decode(out Instruction ins);
            if (ins.IsInvalid) return null;
            if (ins.Mnemonic == Mnemonic.Jmp && ins.Op0Kind == OpKind.NearBranch64)
                return widens ? ins.NearBranchTarget : null;
            if (ins.Mnemonic != Mnemonic.Mov || ins.Op0Kind != OpKind.Register || ins.Op1Kind != OpKind.Register ||
                ins.Op0Register != ins.Op1Register || ins.Op0Register is not (Register.ECX or Register.EDX or Register.R8D or Register.R9D))
                return null;
            widens = true;
        }
        return null;
    }
}
