using System.Security.Cryptography;
using System.Buffers;
using System.Numerics;
using Rewind.Analysis.Arm64;
using Rewind.Binary;

namespace Rewind.Analysis.Runtime;

public sealed partial class CodeIndex
{
    /// <summary>
    /// The A64 form of <see cref="Compute"/>: instruction words with every field that encodes a distance to other
    /// code or data blanked. Those are the offsets of branches out of the function, ADR/ADRP and literal loads,
    /// and the low 12 bits of an address an ADRP started (the ADD or load/store immediate that follows it).
    /// </summary>
    private FunctionCode? ComputeArm64(ulong address)
    {
        A64Cfg cfg = A64Cfg.Build(context, address);
        if (cfg.Blocks.Count == 0) return null;
        var result = new FunctionCode();
        int instruction_count = cfg.Blocks.Sum(block => block.Instructions.Count);
        var tokens = new List<uint>(instruction_count);
        byte[] bytes = ArrayPool<byte>.Shared.Rent(checked(instruction_count * 4));
        Span<ulong> pages = stackalloc ulong[32];
        int total = 0;
        try
        {
        foreach (A64Block block in cfg.Blocks)
        {
            uint page_mask = 0;
            foreach (A64Instruction ins in block.Instructions)
            {
                if (ins.IsInvalid) return null;
                uint w = ins.Word;
                switch (ins.Op)
                {
                    case A64Op.B or A64Op.Bl:
                        if (!cfg.contains_instruction(ins.Target))
                        {
                            w &= 0xFC000000;
                            result.Callees.Add(ins.Target);
                        }
                        break;
                    case A64Op.BCond or A64Op.Cbz or A64Op.Cbnz:
                        if (!cfg.contains_instruction(ins.Target)) w &= 0xFF00001F;
                        break;
                    case A64Op.Tbz or A64Op.Tbnz:
                        if (!cfg.contains_instruction(ins.Target)) w &= 0xFFF8001F;
                        break;
                    case A64Op.Adr:
                        w &= 0x9F00001F;
                        if (StringAt(ins.Target) is { } adrText) result.Names.Add(adrText);
                        break;
                    case A64Op.Adrp:
                        w &= 0x9F00001F;
                        break;
                    case A64Op.LdrLit:
                        w &= 0xFF00001F;
                        break;
                    case A64Op.AddImm when !ins.SetFlags && ins.Rn < 31 && (page_mask & (1u << ins.Rn)) != 0:
                        w &= 0xFFC003FF;
                        if (StringAt(pages[ins.Rn] + (ulong)ins.Imm) is { } text) result.Names.Add(text);
                        break;
                    case A64Op.Ldr or A64Op.Str when ins.Mode == A64Mode.Offset && ins.Rn < 31 && (page_mask & (1u << ins.Rn)) != 0 &&
                                                     (w & 0x3B000000) == 0x39000000:
                    {
                        w &= 0xFFC003FF;
                        ulong slot = pages[ins.Rn] + (ulong)ins.Imm;
                        if (ins.Op == A64Op.Ldr && _image.ImportSlots.TryGetValue(slot, out string? import)) result.Names.Add("import:" + import);
                        break;
                    }
                }
                if (ins.Op == A64Op.Adrp)
                {
                    pages[ins.Rd] = ins.Target;
                    page_mask |= 1u << ins.Rd;
                }
                else
                {
                    uint remaining = page_mask;
                    while (remaining != 0)
                    {
                        byte register = (byte)BitOperations.TrailingZeroCount(remaining);
                        remaining &= remaining - 1;
                        if (A64Cfg.Writes(ins, register)) page_mask &= ~(1u << register);
                    }
                }

                System.Buffers.Binary.BinaryPrimitives.WriteUInt32LittleEndian(bytes.AsSpan(total, 4), w);
                total += 4;
                tokens.Add(TokenArm64(ins));
            }
        }
        Span<byte> digest = stackalloc byte[32];
        SHA256.HashData(bytes.AsSpan(0, total), digest);
        result.Shallow = new Fingerprint(total, BitConverter.ToUInt64(digest));
        }
        finally { ArrayPool<byte>.Shared.Return(bytes); }
        result.Instructions = tokens.Count;
        result.Sketch = MakeSketch(tokens);
        return result;
    }

    /// <summary>What an A64 instruction does, without the registers and addresses that vary between builds.</summary>
    private static uint TokenArm64(in A64Instruction ins)
    {
        uint h = Mix(0x811C9DC5, (uint)ins.Op);
        h = Mix(h, (ins.Is64 ? 1u : 0u) | (ins.SetFlags ? 2u : 0u) | (ins.Vector ? 4u : 0u) | (ins.Signed ? 8u : 0u));
        h = Mix(h, ins.Size | (uint)ins.FpSize << 8 | (uint)ins.Mode << 16);
        if (ins.Op is A64Op.BCond or A64Op.Csel or A64Op.Csinc or A64Op.Csinv or A64Op.Csneg or A64Op.CcmpImm or A64Op.CcmpReg) h = Mix(h, ins.Cond);
        bool relative = ins.Op is A64Op.Adr or A64Op.Adrp or A64Op.LdrLit or A64Op.B or A64Op.Bl or A64Op.BCond or A64Op.Cbz or A64Op.Cbnz
            or A64Op.Tbz or A64Op.Tbnz;
        if (!relative && ins.Imm is >= 0 and < 0x800) h = Mix(h, (uint)ins.Imm);
        return h;
    }
}
