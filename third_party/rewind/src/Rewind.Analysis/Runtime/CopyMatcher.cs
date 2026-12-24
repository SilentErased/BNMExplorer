using System.Buffers;
using System.Buffers.Binary;
using System.Security.Cryptography;
using Iced.Intel;
using Rewind.Analysis.X64;
using Rewind.Binary;
using Decoder = Iced.Intel.Decoder;

namespace Rewind.Analysis.Runtime;

/// <summary>
/// Finds functions that no table lists but that are, instruction for instruction, a listed method.
///
/// The C++ compiler keeps private copies of small methods next to their callers. Such a copy is compiled
/// from the same text as the method itself, so its machine code is the method's machine code: the same bytes
/// at the same offsets, referring to the same classes, strings and functions. Only two things differ - where
/// the copy sits, and which private "already initialized" flag it uses. Comparing everything else exactly
/// identifies the copy with certainty: a function that executes the same instructions on the same data does
/// the same thing, so a call to the copy is a call to the method.
///
/// A copy may call other copies, so identities are refined until they stop changing: two functions are the
/// same when their own code is the same and the functions they call are the same.
/// </summary>
public static partial class CopyMatcher
{
    private sealed class Body
    {
        public UInt128 Code;
        public ulong[] Callees = [];
        public int Instructions;
    }

    public sealed class Result
    {
        /// <summary>Unlisted function to the listed addresses whose code it equals.</summary>
        public Dictionary<ulong, ulong[]> Copies = [];
        public int Examined, Rounds;
    }

    private static UInt128 Digest(ReadOnlySpan<byte> bytes)
    {
        Span<byte> digest = stackalloc byte[32];
        SHA256.HashData(bytes, digest);
        return new UInt128(BinaryPrimitives.ReadUInt64LittleEndian(digest), BinaryPrimitives.ReadUInt64LittleEndian(digest[8..]));
    }

    private static void Put(ArrayBufferWriter<byte> data, ReadOnlySpan<byte> bytes)
    {
        bytes.CopyTo(data.GetSpan(bytes.Length));
        data.Advance(bytes.Length);
    }

    /// <summary>A function as it is compared. What its code is hashed from goes to <paramref name="data"/>; Body.Code is for the caller to set.</summary>
    private static Body? Describe(ProgramAnalysis program, ArrayBufferWriter<byte> data, ulong address, ulong imageSpan)
    {
        NativeImage image = program.Model.Image;
        X64Cfg cfg = X64Cfg.Build(program.Context, address);
        if (cfg.Blocks.Count == 0) return null;
        var inside = new HashSet<ulong>();
        foreach (RawBlock block in cfg.Blocks)
            foreach (Instruction ins in block.Instructions)
                inside.Add(ins.IP);

        var callees = new List<ulong>();
        Dictionary<ulong, int>? privates = null;
        Span<byte> bytes = stackalloc byte[16];
        Span<byte> note = stackalloc byte[16];
        int count = 0;
        foreach (RawBlock block in cfg.Blocks.OrderBy(b => b.Start))
        {
            foreach (Instruction decoded in block.Instructions)
            {
                if (decoded.IsInvalid) return null;
                int length = decoded.Length;
                if (!image.TrySpan(decoded.IP, length, out ReadOnlySpan<byte> raw)) return null;
                Span<byte> code = bytes[..length];
                raw.CopyTo(code);
                var decoder = Decoder.Create(64, new ByteArrayCodeReader(code.ToArray()), decoded.IP);
                decoder.Decode(out Instruction ins);
                ConstantOffsets offsets = decoder.GetConstantOffsets(ins);

                // Where the instruction sits inside the function: jumps within the function are kept as they
                // are, and mean the same only when everything is at the same place.
                BinaryPrimitives.WriteUInt32LittleEndian(note, (uint)(decoded.IP - address));
                Put(data, note[..4]);

                byte tag = 0;
                ulong identity = 0;
                if (ins.IsIPRelativeMemoryOperand)
                {
                    if (offsets.HasDisplacement) code.Slice(offsets.DisplacementOffset, offsets.DisplacementSize).Clear();
                    ulong target = ins.IPRelativeMemoryAddress;
                    ImageSection? section = image.SectionAt(target);
                    bool shared = section is not { IsWritable: true } || program.Model.ResolveUsageSlot(target) != null ||
                                  program.Defaults.Slots.ContainsKey(target);
                    if (shared)
                    {
                        // A class, a string, a constant, a function: the very same one in the method and its copy.
                        tag = 1;
                        identity = target;
                    }
                    else
                    {
                        // A variable of the function's own (its "initialized" flag, a remembered pointer): each
                        // copy has its own, used in the same places.
                        privates ??= [];
                        if (!privates.TryGetValue(target, out int ordinal)) privates[target] = ordinal = privates.Count;
                        tag = 2;
                        identity = (ulong)ordinal;
                    }
                }
                else if (offsets.HasDisplacement && offsets.DisplacementSize == 4 && ins.MemoryBase != Register.None &&
                         ins.MemoryBase != Register.RSP && ins.MemoryBase != Register.RBP)
                {
                    // "image base + offset" addresses the function's own jump table.
                    ulong displacement = ins.MemoryDisplacement64 & 0xFFFFFFFF;
                    if (displacement >= 0x10000 && displacement < imageSpan)
                    {
                        bool hasMemory = false;
                        for (int i = 0; i < ins.OpCount; i++) hasMemory |= ins.GetOpKind(i) == OpKind.Memory;
                        if (hasMemory)
                        {
                            code.Slice(offsets.DisplacementOffset, 4).Clear();
                            tag = 3;
                        }
                    }
                }

                if (ins.FlowControl is FlowControl.Call or FlowControl.UnconditionalBranch or FlowControl.ConditionalBranch &&
                    ins.Op0Kind is OpKind.NearBranch64 or OpKind.NearBranch32)
                {
                    ulong target = ins.NearBranchTarget;
                    if (!inside.Contains(target))
                    {
                        if (offsets.HasImmediate) code.Slice(offsets.ImmediateOffset, offsets.ImmediateSize).Clear();
                        callees.Add(target);
                        tag |= 4;
                    }
                }

                Put(data, code);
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

    private static readonly bool NoUnlistedTwins = Environment.GetEnvironmentVariable("REWIND_NO_UNLISTED_TWINS") != null;

    public static Result Find(ProgramAnalysis program, Action<string, int, int>? detail = null)
    {
        var result = new Result();
        NativeImage image = program.Model.Image;
        if (image.Arch is not (CpuArch.X64 or CpuArch.Arm64)) return result;
        ModelCodeContext context = program.Context;
        ulong imageSpan = 0;
        foreach (ImageSection section in image.Sections) imageSpan = Math.Max(imageSpan, section.Va + section.Size - image.ImageBase);

        var listed = new List<ulong>();
        var unlisted = new List<ulong>();
        foreach (ulong start in context.FunctionStarts)
        {
            if (!image.IsCodeAddress(start)) continue;
            if (context.IsManaged(start)) listed.Add(start);
            else if (program.Helpers.At(start) == null) unlisted.Add(start);
        }
        result.Examined = unlisted.Count;

        Body? DescribeAt(ulong address, ArrayBufferWriter<byte> into) =>
            image.Arch == CpuArch.Arm64 ? DescribeArm64(program, into, address) : Describe(program, into, address, imageSpan);
        ulong[] order = [.. listed, .. unlisted];
        var described = new Body?[order.Length];
        void describe(int index, ArrayBufferWriter<byte> into)
        {
            into.ResetWrittenCount();
            try
            {
                if (DescribeAt(order[index], into) is { } body)
                {
                    body.Code = Digest(into.WrittenSpan);
                    described[index] = body;
                }
            }
            catch (Exception error) when (error is not OutOfMemoryException)
            {
            }
        }
        if (OperatingSystem.IsBrowser())
        {
            var into = new ArrayBufferWriter<byte>();
            detail?.Invoke("native_copies", 0, order.Length);
            for (int index = 0; index < order.Length; index++)
            {
                describe(index, into);
                if ((index & 255) == 255 || index + 1 == order.Length) detail?.Invoke("native_copies", index + 1, order.Length);
            }
        }
        else
        {
            Parallel.For(0, order.Length, new ParallelOptions { MaxDegreeOfParallelism = Recover.RecoveryThreads.Default }, () => new ArrayBufferWriter<byte>(),
                (index, _, into) => { describe(index, into); return into; }, _ => { });
        }
        foreach (var body in described)
        {
            if (body == null) continue;
            for (int i = 0; i < body.Callees.Length; i++)
                body.Callees[i] = program.Code.ThunkTarget(body.Callees[i]);
        }

        // The identity of a function: its class representative. Starts as the function itself (through
        // jump-only stubs); functions found equal to a listed method take that method's identity.
        var identityOf = new Dictionary<ulong, ulong>();
        var key_data = new ArrayBufferWriter<byte>();
        var keys = new UInt128[order.Length];
        var changed = new HashSet<ulong>();
        UInt128 key_of(int index, Body body, int round)
        {
            if (round > 0)
            {
                bool update = false;
                foreach (ulong callee in body.Callees)
                    if (changed.Contains(callee)) { update = true; break; }
                if (!update) return keys[index];
            }
            key_data.ResetWrittenCount();
            int size = 16 + body.Callees.Length * 8;
            var bytes = key_data.GetSpan(size)[..size];
            BinaryPrimitives.WriteUInt64LittleEndian(bytes, (ulong)body.Code);
            BinaryPrimitives.WriteUInt64LittleEndian(bytes[8..], (ulong)(body.Code >> 64));
            int offset = 16;
            foreach (ulong callee in body.Callees)
            {
                BinaryPrimitives.WriteUInt64LittleEndian(bytes[offset..], identityOf.GetValueOrDefault(callee, callee));
                offset += 8;
            }
            return keys[index] = Digest(bytes);
        }

        for (int round = 0; round < 6; round++)
        {
            result.Rounds = round + 1;
            string phase = "copy_groups_" + result.Rounds;
            detail?.Invoke(phase, 0, order.Length);
            // Listed methods with equal code form one class, named by its lowest address.
            var classes = new Dictionary<UInt128, List<ulong>>();
            for (int i = 0; i < listed.Count; i++)
            {
                if (i > 0 && (i & 1023) == 0) detail?.Invoke(phase, i, order.Length);
                if (described[i] is not { } body) continue;
                ulong address = order[i];
                UInt128 key = key_of(i, body, round);
                if (!classes.TryGetValue(key, out List<ulong>? members)) classes[key] = members = [];
                members.Add(address);
            }
            var next = new Dictionary<ulong, ulong>();
            foreach (List<ulong> members in classes.Values)
                if (members.Count > 1)
                    foreach (ulong member in members)
                        next[member] = members[0];

            var copies = new Dictionary<ulong, ulong[]>();
            var twins = new Dictionary<UInt128, List<ulong>>();
            for (int i = listed.Count; i < order.Length; i++)
            {
                if (i > 0 && (i & 1023) == 0) detail?.Invoke(phase, i, order.Length);
                if (described[i] is not { } body) continue;
                ulong address = order[i];
                UInt128 key = key_of(i, body, round);
                if (!classes.TryGetValue(key, out List<ulong>? members))
                {
                    if (!NoUnlistedTwins)
                    {
                        if (!twins.TryGetValue(key, out List<ulong>? alike)) twins[key] = alike = [];
                        alike.Add(address);
                    }
                    continue;
                }
                copies[address] = members.ToArray();
                next[address] = members[0];
            }
            // Functions no table lists that are equal to each other are one function as well: the pieces the C++
            // compiler makes functions of inside a method - the "finally" block of a try, written as a lambda -
            // are copied with the method, so the copy calls a copy of its own, where the method calls the first.
            // (Named by the lowest address of them.)
            foreach (List<ulong> alike in twins.Values)
                if (alike.Count > 1)
                {
                    ulong first = alike.Min();
                    foreach (ulong twin in alike) next[twin] = first;
                }

            changed.Clear();
            foreach (var (address, identity) in next)
                if (identityOf.GetValueOrDefault(address, address) != identity) changed.Add(address);
            foreach (var (address, identity) in identityOf)
                if (identity != address && !next.ContainsKey(address)) changed.Add(address);
            identityOf = next;
            result.Copies = copies;
            detail?.Invoke(phase, order.Length, order.Length);
            if (changed.Count == 0) break;
        }
        return result;
    }
}
