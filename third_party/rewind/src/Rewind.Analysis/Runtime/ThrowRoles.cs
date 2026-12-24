using Iced.Intel;
using Rewind.Analysis.Arm64;
using Rewind.Binary;
using Rewind.Model;
using Decoder = Iced.Intel.Decoder;

namespace Rewind.Analysis.Runtime;

/// <summary>
/// Finds the two functions that raise the exceptions of a failed null check and a failed bounds check by the part
/// they play in the compiled methods, where no signature library recognizes their code.
///
/// Every dereference IL2CPP compiles is guarded by "if (p == null) raise NullReferenceException", every array
/// access by "if (index >= length) raise IndexOutOfRangeException": a test of a pointer for zero whose zero side
/// is nothing but a call that does not return, and an unsigned comparison with what was read from an array's
/// length field whose failing side is such a call. The functions called there are handed nothing and are called
/// from thousands of places; no other function comes near either count. Their code differs from one Unity version
/// and one compiler to the next (a game built with another version than any library: the bounds check alone left
/// one method in twelve of a real Android game with a call to an unidentified function), the way they are used
/// does not.
/// </summary>
public static class ThrowRoles
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_THROW_ROLES") != null;
    private static readonly bool Debug = Environment.GetEnvironmentVariable("REWIND_ROLES_DEBUG") != null;
    /// <summary>
    /// A check of this step against the signature library: the two functions are looked for by their use even
    /// though the library named them, nothing is registered, and the line says whether both ways agree.
    /// </summary>
    private static readonly bool Check = Environment.GetEnvironmentVariable("REWIND_ROLES_CHECK") != null;

    private const int MinimumEvidence = 50;
    private const int Margin = 4;
    private const int MaximumFunctionBytes = 0x8000;
    /// <summary>Where an array keeps its length (after the object header and the bounds pointer).</summary>
    private const int LengthOffset = 0x18;

    public static string? Identify(Il2CppModel model, ModelCodeContext context, CodeIndex code, RuntimeHelpers helpers, Action<string, int, int>? progress = null)
    {
        if (Disabled || model.Image.Arch is not (CpuArch.Arm64 or CpuArch.X64) || model.Image.PointerSize != 8) return null;
        bool wantNull = !helpers.ByAddress.Values.Any(i => i.Kind == HelperKind.ThrowNullReference);
        bool wantRange = !helpers.ByAddress.Values.Any(i => i.Kind == HelperKind.ThrowIndexOutOfRange);
        if (Check) return Compare(model, context, code, helpers);
        if (!wantNull && !wantRange) return null;

        // By the function a call ends up in (a thunk counts for what it jumps to), with the addresses called.
        var nulls = new Dictionary<ulong, int>();
        var ranges = new Dictionary<ulong, int>();
        var calls = new Dictionary<ulong, int>();
        var called = new Dictionary<ulong, HashSet<ulong>>();
        bool Unknown(ulong target) => !context.IsManaged(target) && helpers.At(target) == null && helpers.At(code.ThunkTarget(target)) == null;
        Count(model, context, code, Unknown, nulls, ranges, calls, called, progress);
        if (Debug)
            foreach (var (what, map) in new[] { ("null checks", nulls), ("bounds checks", ranges) })
                Console.Error.WriteLine($"[roles] {what}: " + string.Join(", ", map.OrderByDescending(kv => kv.Value).Take(5).Select(kv => $"0x{kv.Key:X}={kv.Value} (of {calls.GetValueOrDefault(kv.Key)} calls)")));

        var found = new List<string>();
        void Add(ulong function, HelperInfo info)
        {
            if (helpers.At(function) == null) helpers.Add(function, info);
            foreach (ulong address in called[function])
                if (helpers.At(address) == null)
                    helpers.Add(address, info);
        }
        ulong nullThrower = 0;
        if (wantNull && Clear(nulls, calls, 0) is { } n)
        {
            nullThrower = n.Address;
            Add(n.Address, new HelperInfo(HelperKind.ThrowNullReference, 0, true, false, "il2cpp_codegen_raise_null_reference_exception (by its use)"));
            found.Add($"what a failed null check calls at 0x{n.Address:X} ({n.Count} null tests lead to it)");
        }
        if (wantRange && Clear(ranges, calls, nullThrower) is { } r)
        {
            Add(r.Address, new HelperInfo(HelperKind.ThrowIndexOutOfRange, 0, true, false, "il2cpp_codegen_raise_index_out_of_range_exception (by its use)"));
            found.Add($"what a failed bounds check calls at 0x{r.Address:X} ({r.Count} comparisons with an array's length lead to it)");
        }
        return found.Count == 0 ? null : "roles:    found by their use: " + string.Join("; ", found);
    }

    /// <summary>Every managed function read once: what its null tests and its comparisons with a length lead to.</summary>
    private static void Count(Il2CppModel model, ModelCodeContext context, CodeIndex code, Func<ulong, bool> unknown,
        Dictionary<ulong, int> nulls, Dictionary<ulong, int> ranges, Dictionary<ulong, int> calls, Dictionary<ulong, HashSet<ulong>> called, Action<string, int, int>? progress = null)
    {
        // By the function a call ends up in (a thunk counts for what it jumps to), with the addresses called.
        ulong Function(ulong target)
        {
            ulong onward = code.ThunkTarget(target);
            ulong function = onward != 0 ? onward : target;
            if (!called.TryGetValue(function, out HashSet<ulong>? set)) called[function] = set = [];
            set.Add(target);
            return function;
        }
        void Call(ulong target)
        {
            if (unknown(target)) calls[Function(target)] = calls.GetValueOrDefault(Function(target)) + 1;
        }
        void Null(ulong target)
        {
            if (unknown(target)) nulls[Function(target)] = nulls.GetValueOrDefault(Function(target)) + 1;
        }
        void Range(ulong target)
        {
            if (unknown(target)) ranges[Function(target)] = ranges.GetValueOrDefault(Function(target)) + 1;
        }
        foreach (ulong start in scan_progress.track(context.FunctionStarts, "throw_roles", progress))
        {
            if (!context.IsManaged(start)) continue;
            if (model.Image.Arch == CpuArch.Arm64) ScanArm64(model, context, start, Call, Null, Range);
            else ScanX64(model, context, start, Call, Null, Range);
        }
    }

    private static string Compare(Il2CppModel model, ModelCodeContext context, CodeIndex code, RuntimeHelpers helpers)
    {
        var nulls = new Dictionary<ulong, int>();
        var ranges = new Dictionary<ulong, int>();
        var calls = new Dictionary<ulong, int>();
        var called = new Dictionary<ulong, HashSet<ulong>>();
        HelperKind? Kind(ulong target) => (helpers.At(target) ?? helpers.At(code.ThunkTarget(target)))?.Kind;
        Count(model, context, code, t => !context.IsManaged(t) && Kind(t) is null or HelperKind.ThrowNullReference or HelperKind.ThrowIndexOutOfRange, nulls, ranges, calls, called);
        var lines = new List<string>();
        ulong nullThrower = 0;
        foreach (var (what, kind, map) in new[] { ("null check", HelperKind.ThrowNullReference, nulls), ("bounds check", HelperKind.ThrowIndexOutOfRange, ranges) })
        {
            var found = Clear(map, calls, kind == HelperKind.ThrowIndexOutOfRange ? nullThrower : 0);
            if (kind == HelperKind.ThrowNullReference && found != null) nullThrower = found.Value.Address;
            string top = string.Join(", ", map.OrderByDescending(kv => kv.Value).Take(3).Select(kv => $"0x{kv.Key:X}={kv.Value} of {calls.GetValueOrDefault(kv.Key)} calls [{Kind(kv.Key)?.ToString() ?? "unknown"}]"));
            string verdict = found == null ? "nothing clear" : Kind(found.Value.Address) == kind ? "AGREES with the library" : Kind(found.Value.Address) == null ? "the library has no name for it" : "DISAGREES with the library";
            lines.Add($"{what}: {(found == null ? "-" : $"0x{found.Value.Address:X}")} {verdict} ({top})");
        }
        return "roles:    check of the by-use step: " + string.Join("; ", lines);
    }

    /// <summary>
    /// The one function with clearly the most evidence: enough of it, several times what the next has, and most of
    /// the calls of the function are such calls (a function that also does other work is not it).
    /// </summary>
    private static (ulong Address, int Count)? Clear(Dictionary<ulong, int> evidence, Dictionary<ulong, int> calls, ulong not)
    {
        var ranked = evidence.Where(kv => kv.Key != not).OrderByDescending(kv => kv.Value).Take(2).ToList();
        if (ranked.Count == 0 || ranked[0].Value < MinimumEvidence) return null;
        if (ranked.Count > 1 && ranked[0].Value < Margin * ranked[1].Value) return null;
        // (Several tests may share one call: there can be more tests than calls, never many fewer.)
        if (ranked[0].Value * 4 < calls.GetValueOrDefault(ranked[0].Key) * 3) return null;
        return (ranked[0].Key, ranked[0].Value);
    }

    // ---- ARM64 ---------------------------------------------------------------------------------------------------

    internal static void ScanArm64(Il2CppModel model, ModelCodeContext context, ulong start, Action<ulong> call, Action<ulong> isNull, Action<ulong> outOfRange)
    {
        NativeImage image = model.Image;
        ulong end = context.NextFunctionStart(start);
        ulong length = end > start ? Math.Min(end - start, MaximumFunctionBytes) : 0x400;
        int count = (int)(length / 4);
        if (count <= 0 || !image.IsMapped(start, count * 4)) return;
        var body = new A64Instruction[count];
        for (int k = 0; k < count; k++) body[k] = A64Decoder.DecodeAt(image, start + (ulong)k * 4);
        A64Instruction? At(ulong address) => address >= start && address < start + (ulong)count * 4 && (address & 3) == 0 ? body[(address - start) / 4] : null;
        // The call a failing check leads to: the first instruction on that side, or behind a move or two that set
        // nothing the callee is handed (clang now and then keeps a register's value across it).
        ulong Thrower(ulong side)
        {
            for (int hop = 0; hop < 2; hop++, side += 4)
            {
                if (At(side) is not { } i) return 0;
                if (i.Op == A64Op.Bl) return i.Target;
                if (i.Op is not (A64Op.Nop)) return 0;
            }
            return 0;
        }
        for (int k = 0; k < count; k++)
        {
            A64Instruction i = body[k];
            if (i.Op == A64Op.Bl) call(i.Target);
            // "cbz x8, throw" / "cbnz x8, on; throw": a pointer tested for zero.
            if (i.Op is A64Op.Cbz or A64Op.Cbnz && i.Is64)
            {
                if (Thrower(i.Op == A64Op.Cbz ? i.Target : i.NextAddress) is var target and not 0) isNull(target);
                continue;
            }
            // "ldr w9, [x8, #0x18]; cmp w10, w9; b.hs throw": an index compared, unsigned, with an array's length.
            if (i.Op != A64Op.BCond || i.Cond is not (2 or 3 or 8 or 9) || k == 0) continue;
            A64Instruction compare = body[k - 1];
            if (compare.Op is not (A64Op.SubReg or A64Op.SubExt) || !compare.SetFlags || compare.Rd != A64Instruction.Zr || compare.Is64) continue;
            bool length32 = false;
            for (int back = k - 2; back >= 0 && back >= k - 10 && !length32; back--)
            {
                A64Instruction load = body[back];
                if (load.Op == A64Op.Ldr && !load.Vector && load.Mode == A64Mode.Offset && load.Imm == LengthOffset && load.Size == 4 &&
                    (load.Rd == compare.Rn || load.Rd == compare.Rm))
                    length32 = true;
                if (load.IsCall || load.IsBranch) break;
            }
            if (!length32) continue;
            // (Which side fails depends on the order of the operands: the side that is nothing but a call.)
            ulong thrower = Thrower(i.Target);
            if (thrower == 0 && i.Cond is 3 or 9) thrower = Thrower(i.NextAddress);
            if (thrower != 0) outOfRange(thrower);
        }
    }

    // ---- x64 -----------------------------------------------------------------------------------------------------

    internal static void ScanX64(Il2CppModel model, ModelCodeContext context, ulong start, Action<ulong> call, Action<ulong> isNull, Action<ulong> outOfRange)
    {
        ulong end = context.NextFunctionStart(start);
        ulong length = end > start ? Math.Min(end - start, MaximumFunctionBytes) : 0x400;
        ReadOnlySpan<byte> bytes = model.Image.SpanToSectionEnd(start);
        if (bytes.Length == 0) return;
        int take = (int)Math.Min((ulong)bytes.Length, length);
        byte[] raw = bytes[..take].ToArray();
        var decoder = Decoder.Create(64, new ByteArrayCodeReader(raw), start);
        var body = new List<Instruction>();
        var at = new Dictionary<ulong, int>();
        ulong stop = start + (ulong)take;
        while (decoder.IP < stop)
        {
            decoder.Decode(out Instruction ins);
            if (ins.IsInvalid) break;
            at[ins.IP] = body.Count;
            body.Add(ins);
        }
        // A call that does not return: MSVC puts a trap right behind it.
        ulong Thrower(ulong side)
        {
            if (!at.TryGetValue(side, out int index)) return 0;
            Instruction i = body[index];
            if (i.Mnemonic != Mnemonic.Call || i.Op0Kind != OpKind.NearBranch64) return 0;
            ulong next = i.NextIP;
            return next >= start && next < stop && raw[next - start] == 0xCC ? i.NearBranchTarget : 0;
        }
        for (int k = 0; k < body.Count; k++)
        {
            Instruction i = body[k];
            if (i.Mnemonic == Mnemonic.Call && i.Op0Kind == OpKind.NearBranch64) call(i.NearBranchTarget);
            if (k == 0 || i.Op0Kind != OpKind.NearBranch64) continue;
            Instruction before = body[k - 1];
            // "test rcx, rcx; je throw" / "jne on; throw": a pointer tested for zero.
            if (i.Mnemonic is Mnemonic.Je or Mnemonic.Jne && before.Mnemonic == Mnemonic.Test && before.Op0Kind == OpKind.Register &&
                before.Op1Kind == OpKind.Register && before.Op0Register == before.Op1Register && before.Op0Register.GetSize() == 8)
            {
                if (Thrower(i.Mnemonic == Mnemonic.Je ? i.NearBranchTarget : i.NextIP) is var target and not 0) isNull(target);
                continue;
            }
            // "cmp eax, [rcx+18h]; jae throw": an index compared, unsigned, with an array's length.
            if (i.Mnemonic is not (Mnemonic.Jae or Mnemonic.Ja or Mnemonic.Jbe or Mnemonic.Jb) || before.Mnemonic != Mnemonic.Cmp) continue;
            bool withLength = (before.Op0Kind == OpKind.Memory || before.Op1Kind == OpKind.Memory) && before.MemoryDisplacement64 == LengthOffset &&
                              before.MemoryBase != Register.RSP && before.MemoryBase != Register.RBP && before.MemoryIndex == Register.None;
            for (int back = k - 2; back >= 0 && back >= k - 8 && !withLength; back--)
            {
                Instruction load = body[back];
                if (load.Mnemonic is Mnemonic.Mov or Mnemonic.Movsxd && load.Op0Kind == OpKind.Register && load.Op1Kind == OpKind.Memory &&
                    load.MemoryDisplacement64 == LengthOffset && load.MemoryBase != Register.RSP && load.MemoryBase != Register.RBP && load.MemoryIndex == Register.None &&
                    ((before.Op0Kind == OpKind.Register && before.Op0Register.GetFullRegister() == load.Op0Register.GetFullRegister()) ||
                     (before.Op1Kind == OpKind.Register && before.Op1Register.GetFullRegister() == load.Op0Register.GetFullRegister())))
                    withLength = true;
                if (load.FlowControl != FlowControl.Next) break;
            }
            if (!withLength) continue;
            ulong thrower = Thrower(i.NearBranchTarget);
            if (thrower == 0 && i.Mnemonic is Mnemonic.Jb or Mnemonic.Jbe) thrower = Thrower(i.NextIP);
            if (thrower != 0) outOfRange(thrower);
        }
    }
}
