using System.Buffers.Binary;
using System.Security.Cryptography;
using Rewind.Analysis.Abi;
using Rewind.Analysis.Arm64;
using Rewind.Binary;
using Rewind.Model;

namespace Rewind.Analysis.Runtime;

public static partial class CopyMatcher
{
    /// <summary>
    /// The A64 form of <see cref="Describe"/>: instruction words with the fields that say where things are
    /// blanked, and what they refer to added by identity - the address itself for what is shared (classes,
    /// strings, constants, the GOT), the order of first use for a variable of the function's own.
    /// </summary>
    private static Body? DescribeArm64(ProgramAnalysis program, System.Buffers.ArrayBufferWriter<byte> data, ulong address)
    {
        NativeImage image = program.Model.Image;
        A64Cfg cfg = A64Cfg.Build(program.Context, address);
        if (cfg.Blocks.Count == 0) return null;
        var callees = new List<ulong>();
        Dictionary<ulong, int>? privates = null;
        Span<byte> word = stackalloc byte[4];
        Span<byte> note = stackalloc byte[16];
        int count = 0;
        Span<ulong> pages = stackalloc ulong[32];
        foreach (A64Block block in cfg.Blocks)
        {
            uint page_mask = 0;
            foreach (A64Instruction ins in block.Instructions)
            {
                if (ins.IsInvalid) return null;
                BinaryPrimitives.WriteUInt32LittleEndian(note, (uint)(ins.Address - address));
                Put(data, note[..4]);
                uint w = ins.Word;
                byte tag = 0;
                ulong identity = 0;
                void Refer(ulong target)
                {
                    ImageSection? section = image.SectionAt(target);
                    bool shared = section is not { IsWritable: true } || image.IsReadOnlyAfterLoad(target) ||
                                  program.Model.ResolveUsageSlot(target) != null || program.Defaults.Slots.ContainsKey(target);
                    if (shared)
                    {
                        tag = 1;
                        identity = target;
                    }
                    else
                    {
                        privates ??= [];
                        if (!privates.TryGetValue(target, out int ordinal)) privates[target] = ordinal = privates.Count;
                        tag = 2;
                        identity = (ulong)ordinal;
                    }
                }
                switch (ins.Op)
                {
                    case A64Op.B or A64Op.Bl:
                        if (!cfg.contains_instruction(ins.Target))
                        {
                            w &= 0xFC000000;
                            callees.Add(ins.Target);
                            tag = 4;
                        }
                        break;
                    case A64Op.BCond or A64Op.Cbz or A64Op.Cbnz:
                        if (!cfg.contains_instruction(ins.Target)) { w &= 0xFF00001F; callees.Add(ins.Target); tag = 4; }
                        break;
                    case A64Op.Tbz or A64Op.Tbnz:
                        if (!cfg.contains_instruction(ins.Target)) { w &= 0xFFF8001F; callees.Add(ins.Target); tag = 4; }
                        break;
                    case A64Op.Adr:
                        w &= 0x9F00001F;
                        Refer(ins.Target);
                        break;
                    case A64Op.Adrp:
                        w &= 0x9F00001F;
                        break;
                    case A64Op.LdrLit:
                        w &= 0xFF00001F;
                        Refer(ins.Target);
                        break;
                    case A64Op.AddImm when !ins.SetFlags && ins.Rn < 31 && (page_mask & (1u << ins.Rn)) != 0:
                        w &= 0xFFC003FF;
                        Refer(pages[ins.Rn] + (ulong)ins.Imm);
                        break;
                    case A64Op.Ldr or A64Op.Str when ins.Mode == A64Mode.Offset && ins.Rn < 31 && (w & 0x3B000000) == 0x39000000 &&
                                                     (page_mask & (1u << ins.Rn)) != 0:
                        w &= 0xFFC003FF;
                        Refer(pages[ins.Rn] + (ulong)ins.Imm);
                        break;
                }
                if (ins.Op == A64Op.Adrp) { pages[ins.Rd] = ins.Target; page_mask |= 1u << ins.Rd; }
                else if (page_mask != 0) page_mask = A64Cfg.remaining_registers(ins, page_mask);
                BinaryPrimitives.WriteUInt32LittleEndian(word, w);
                Put(data, word);
                if (tag != 0)
                {
                    note[0] = tag;
                    BinaryPrimitives.WriteUInt64LittleEndian(note[1..], identity);
                    Put(data, note[..9]);
                }
                count++;
            }
        }
        return new Body { Callees = callees.ToArray(), Instructions = count };
    }
}

public static partial class InlineCopyFinder
{
    /// <summary>
    /// The A64 form of <see cref="Find"/>: which metadata slot each argument register was loaded from (through
    /// ADRP, the GOT and the slot itself), at every call of a function the tables do not list.
    /// </summary>
    private static Dictionary<ulong, Dictionary<MethodDef, List<MethodInst?>>> VotesArm64(ProgramAnalysis program, Action<string, int, int>? detail)
    {
        var votes = new Dictionary<ulong, Dictionary<MethodDef, List<MethodInst?>>>();
        Il2CppModel model = program.Model;
        NativeImage image = model.Image;
        var constant = new ulong[32];
        var slotOf = new ulong[32];
        foreach (FunctionRange f in scan_progress.track(image.FunctionTable, "inline_copies", detail))
        {
            Array.Clear(constant);
            Array.Clear(slotOf);
            uint active = 0;
            for (ulong at = f.Start; at + 4 <= f.End && image.IsMapped(at, 4); at += 4)
            {
                A64Instruction ins = A64Decoder.DecodeAt(image, at);
                if (ins.IsInvalid) break;
                if (ins.Op == A64Op.Bl && (active & 255u) != 0)
                {
                    CallTarget known = program.Resolve(ins.Target);
                    if (!known.IsManaged && known.Helper == null)
                        for (int position = 0; position < 8; position++)
                        {
                            ulong slot = slotOf[position];
                            if (slot == 0 || model.ResolveUsageSlot(slot) is not { Method: { } method } usage) continue;
                            if (usage.Kind is not (UsageKind.MethodDef or UsageKind.MethodRef)) continue;
                            if ((method.ImplFlags & AggressiveInlining) == 0) continue;
                            MethodInst? inst = usage.MethodInst;
                            MethodAbi abi = inst != null ? program.Abi.For(inst) : program.Abi.For(method, [], []);
                            if (abi.Params.Count == 0 || abi.Params[^1].Role != ParamRole.MethodInfo || abi.Params[^1].Position != position) continue;
                            if (!votes.TryGetValue(ins.Target, out var byMethod)) votes[ins.Target] = byMethod = [];
                            if (!byMethod.TryGetValue(method, out List<MethodInst?>? list)) byMethod[method] = list = [];
                            list.Add(inst);
                        }
                }
                switch (ins.Op)
                {
                    case A64Op.Adrp or A64Op.Adr:
                        constant[ins.Rd] = ins.Target;
                        slotOf[ins.Rd] = 0;
                        active |= 1u << ins.Rd;
                        continue;
                    case A64Op.AddImm when !ins.SetFlags && ins.Rn < 31 && ins.Rd < 31 && constant[ins.Rn] != 0:
                        constant[ins.Rd] = constant[ins.Rn] + (ulong)ins.Imm;
                        slotOf[ins.Rd] = 0;
                        active |= 1u << ins.Rd;
                        continue;
                    case A64Op.Ldr when !ins.Vector && ins.Size == 8 && ins.Mode == A64Mode.Offset && ins.Rn < 31 && ins.Rd < 31 && constant[ins.Rn] != 0:
                    {
                        active |= 1u << ins.Rd;
                        ulong from = constant[ins.Rn] + (ulong)ins.Imm;
                        // A GOT entry holds the address of a global (a slot); a slot holds what it was set to.
                        if (image.IsReadOnlyAfterLoad(from)) { constant[ins.Rd] = image.U64(from); slotOf[ins.Rd] = 0; }
                        else { constant[ins.Rd] = 0; slotOf[ins.Rd] = model.ResolveUsageSlot(from) != null ? from : 0; }
                        continue;
                    }
                    case A64Op.Orr when ins.Rn == A64Instruction.Zr && ins.Amount == 0 && ins.Is64 && ins.Rd < 31 && ins.Rm < 31:
                        constant[ins.Rd] = constant[ins.Rm];
                        slotOf[ins.Rd] = slotOf[ins.Rm];
                        active |= 1u << ins.Rd;
                        continue;
                    case A64Op.Bl or A64Op.Blr:
                        Array.Clear(constant, 0, 19);
                        Array.Clear(slotOf, 0, 19);
                        active &= ~0x7ffffu;
                        continue;
                    case A64Op.B or A64Op.Br or A64Op.Ret or A64Op.BCond or A64Op.Cbz or A64Op.Cbnz or A64Op.Tbz or A64Op.Tbnz:
                        if (active == 0) continue;
                        active = 0;
                        Array.Clear(constant);
                        Array.Clear(slotOf);
                        continue;
                }
                for (uint bits = active; bits != 0; bits &= bits - 1)
                {
                    byte reg = (byte)System.Numerics.BitOperations.TrailingZeroCount(bits);
                    if (!A64Cfg.Writes(ins, reg)) continue;
                    active &= ~(1u << reg);
                    constant[reg] = 0;
                    slotOf[reg] = 0;
                }
            }
        }
        return votes;
    }
}
