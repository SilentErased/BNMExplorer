using System.Buffers.Binary;
using Rewind.Analysis.Arm64;
using Rewind.Analysis.X64;
using Rewind.Binary;
using Rewind.Model;

namespace Rewind.Analysis.Runtime;

public static partial class PInvokeImports
{
    private enum Kind : byte { Number, Stack, Resolved }

    /// <summary>What a register holds: a number (an address in the image among them), a stack address (as an offset from the entry stack pointer), or the resolver's result.</summary>
    private readonly record struct Held(Kind Kind, long Number);

    private sealed class Machine
    {
        public Dictionary<int, Held> Registers = [];
        /// <summary>SIMD registers holding constant bytes read from the image.</summary>
        public Dictionary<int, byte[]> Vectors = [];
        /// <summary>The bytes of the frame that are known (by offset from the entry stack pointer).</summary>
        public Dictionary<long, byte> Frame = [];
        public long Depth;

        public Machine Fork() => new()
        {
            Registers = new Dictionary<int, Held>(Registers),
            Vectors = new Dictionary<int, byte[]>(Vectors),
            Frame = new Dictionary<long, byte>(Frame),
            Depth = Depth,
        };
    }

    private sealed class Found
    {
        public long? Arguments;
        public Dictionary<long, byte>? Described;
        public ulong Slot;
        public bool SetLastError;
        /// <summary>When looking for the resolver itself: every function handed a stack address whose result is then kept in a static.</summary>
        public Dictionary<ulong, long>? Candidates;
        public ulong Pending;
    }

    /// <summary>
    /// The A64 wrapper, read by following its code with the few facts that matter: which registers hold image
    /// addresses, numbers or frame addresses, and what was written to the frame. The call of the resolver is
    /// handed the address of the PInvokeArguments it built in the frame; the result is stored in the cache static.
    /// </summary>
    private static PInvokeImport? ReadArm64(ICodeContext context, MethodDef method, HashSet<ulong> resolvers, HashSet<ulong> lastError,
        Dictionary<ulong, int>? candidates = null)
    {
        NativeImage image = context.Image;
        A64Cfg cfg = A64Cfg.Build(context, method.Address);
        if (cfg.Blocks.Count == 0 || cfg.Blocks.Count > 300) return null;
        var blocks = new Dictionary<ulong, A64Block>();
        foreach (A64Block block in cfg.Blocks) blocks.TryAdd(block.Start, block);

        var found = new Found { Candidates = candidates != null ? [] : null };
        var seen = new HashSet<ulong>();
        var work = new Stack<(A64Block Block, Machine State)>();
        work.Push((cfg.Blocks[0], new Machine()));
        while (work.Count > 0)
        {
            (A64Block block, Machine state) = work.Pop();
            if (!seen.Add(block.Start)) continue;
            foreach (A64Instruction ins in block.Instructions) Step(image, ins, state, found, resolvers, lastError);
            for (int k = block.Successors.Count - 1; k >= 0; k--)
                if (blocks.TryGetValue(block.Successors[k], out A64Block? next) && !seen.Contains(next.Start))
                    work.Push((next, k == 0 ? state : state.Fork()));
        }

        if (candidates != null)
        {
            foreach (ulong target in found.Candidates!.Keys) candidates[target] = candidates.GetValueOrDefault(target) + 1;
            return null;
        }
        if (found.Arguments is not long p || found.Slot == 0 || found.Described == null) return null;
        // PInvokeArguments: StringView<Il2CppNativeChar> moduleName { str, length }, StringView<char> entryPoint,
        // callingConvention, charSet, parameterSize, isNoMangle.
        if (Field(found.Described, p, 8) is not long moduleAt || Field(found.Described, p + 8, 8) is not long moduleLength ||
            Field(found.Described, p + 16, 8) is not long entryAt || Field(found.Described, p + 24, 8) is not long entryLength) return null;
        if (moduleLength is <= 0 or > 260 || entryLength is <= 0 or > 1024) return null;
        string? module = ReadString(image, (ulong)moduleAt, (int)moduleLength, allowWide: false);
        string? entry = ReadString(image, (ulong)entryAt, (int)entryLength, allowWide: false);
        if (module == null || entry == null) return null;
        int convention = (int)(Field(found.Described, p + 32, 4) ?? 0);
        int charSet = (int)(Field(found.Described, p + 36, 4) ?? PInvokeImport.CharSetAnsi);
        bool noMangle = (Field(found.Described, p + 44, 1) ?? 0) != 0;
        return new PInvokeImport(method, module, entry, convention, charSet, noMangle, found.SetLastError, found.Slot);
    }

    private static long? Field(Dictionary<long, byte> frame, long at, int size)
    {
        long value = 0;
        for (int k = size - 1; k >= 0; k--)
        {
            if (!frame.TryGetValue(at + k, out byte b)) return null;
            value = (value << 8) | b;
        }
        return value;
    }

    private static void Step(NativeImage image, in A64Instruction i, Machine s, Found found, HashSet<ulong> resolvers, HashSet<ulong> lastError)
    {
        Held? Get(byte r) => r switch
        {
            A64Instruction.Zr => new Held(Kind.Number, 0),
            A64Instruction.Sp => new Held(Kind.Stack, s.Depth),
            _ => s.Registers.TryGetValue(r, out Held held) ? held : null,
        };

        void Set(byte r, Held? value)
        {
            if (r == A64Instruction.Zr) return;
            if (r == A64Instruction.Sp)
            {
                if (value is { Kind: Kind.Stack } stack) s.Depth = stack.Number;
                return;
            }
            if (value is { } held) s.Registers[r] = held;
            else s.Registers.Remove(r);
        }

        // The address of a memory operand, with the base register's write-back applied.
        Held? Address(in A64Instruction m)
        {
            if (m.Mode == A64Mode.RegOffset || Get(m.Rn) is not { } b || b.Kind == Kind.Resolved) return null;
            switch (m.Mode)
            {
                case A64Mode.PreIndex:
                    b = b with { Number = b.Number + m.Imm };
                    Set(m.Rn, b);
                    return b;
                case A64Mode.PostIndex:
                    Set(m.Rn, b with { Number = b.Number + m.Imm });
                    return b;
                default:
                    return b with { Number = b.Number + m.Imm };
            }
        }

        void Write(Held at, int size, Held? value, byte[]? bytes)
        {
            if (at.Kind == Kind.Number)
            {
                // The resolver's result, stored where it is cached: a static of the image.
                if (value is { Kind: Kind.Resolved } && size == 8 && image.SectionAt((ulong)at.Number) is { IsWritable: true })
                {
                    if (found.Slot == 0 && found.Arguments != null) found.Slot = (ulong)at.Number;
                    if (found.Candidates != null && found.Pending != 0) found.Candidates[found.Pending] = at.Number;
                }
                return;
            }
            for (int k = 0; k < size; k++)
            {
                if (bytes != null && k < bytes.Length) s.Frame[at.Number + k] = bytes[k];
                else if (value is { Kind: Kind.Number } number) s.Frame[at.Number + k] = (byte)(number.Number >> (8 * k));
                else s.Frame.Remove(at.Number + k);
            }
        }

        byte[]? ConstantBytes(Held at, int size)
        {
            if (at.Kind != Kind.Number || image.SectionAt((ulong)at.Number) is not { IsExecutable: false, IsWritable: false }) return null;
            return image.TrySpan((ulong)at.Number, size, out ReadOnlySpan<byte> span) ? span.ToArray() : null;
        }

        void Read(in A64Instruction m, byte register, Held? at, int offset)
        {
            byte[]? bytes = at is { } a ? ConstantBytes(a with { Number = a.Number + offset }, m.Size) : null;
            if (m.Vector)
            {
                if (bytes != null) s.Vectors[register] = bytes;
                else s.Vectors.Remove(register);
                return;
            }
            if (bytes == null || m.Signed || bytes.Length > 8) { Set(register, null); return; }
            long value = 0;
            for (int k = bytes.Length - 1; k >= 0; k--) value = (value << 8) | bytes[k];
            Set(register, new Held(Kind.Number, value));
        }

        switch (i.Op)
        {
            case A64Op.Adr or A64Op.Adrp:
                Set(i.Rd, new Held(Kind.Number, (long)i.Target));
                return;
            case A64Op.AddImm or A64Op.SubImm when !i.SetFlags:
            {
                long delta = i.Op == A64Op.AddImm ? i.Imm : -i.Imm;
                Set(i.Rd, Get(i.Rn) is { Kind: not Kind.Resolved } source ? source with { Number = source.Number + delta } : null);
                return;
            }
            case A64Op.MovZ:
                Set(i.Rd, new Held(Kind.Number, i.Imm << i.Amount));
                return;
            case A64Op.MovN:
            {
                long value = ~(i.Imm << i.Amount);
                Set(i.Rd, new Held(Kind.Number, i.Is64 ? value : (long)(uint)value));
                return;
            }
            case A64Op.MovK:
                Set(i.Rd, Get(i.Rd) is { Kind: Kind.Number } old
                    ? new Held(Kind.Number, (old.Number & ~(0xFFFFL << i.Amount)) | (i.Imm << i.Amount))
                    : null);
                return;
            case A64Op.OrrImm when i.Rn == A64Instruction.Zr:
                Set(i.Rd, new Held(Kind.Number, i.Imm));
                return;
            case A64Op.Orr when i.Rn == A64Instruction.Zr && i.Amount == 0:
            {
                Held? copied = Get(i.Rm);
                if (!i.Is64) copied = copied is { Kind: Kind.Number } n ? new Held(Kind.Number, (long)(uint)n.Number) : null;
                Set(i.Rd, copied);
                return;
            }
            case A64Op.Str:
            {
                Held? value = i.Vector ? null : Get(i.Rd);
                byte[]? bytes = i.Vector ? s.Vectors.GetValueOrDefault(i.Rd) : null;
                if (Address(i) is { } at) Write(at, i.Size, value, bytes);
                return;
            }
            case A64Op.Stp:
            {
                Held? first = i.Vector ? null : Get(i.Rd), second = i.Vector ? null : Get(i.Ra);
                byte[]? firstBytes = i.Vector ? s.Vectors.GetValueOrDefault(i.Rd) : null, secondBytes = i.Vector ? s.Vectors.GetValueOrDefault(i.Ra) : null;
                if (Address(i) is { } at)
                {
                    Write(at, i.Size, first, firstBytes);
                    Write(at with { Number = at.Number + i.Size }, i.Size, second, secondBytes);
                }
                return;
            }
            case A64Op.Ldr:
                Read(i, i.Rd, Address(i), 0);
                return;
            case A64Op.Ldp:
            {
                Held? at = Address(i);
                Read(i, i.Rd, at, 0);
                Read(i, i.Ra, at, i.Size);
                return;
            }
            case A64Op.LdrLit:
                Read(i, i.Rd, new Held(Kind.Number, (long)i.Target), 0);
                return;
            case A64Op.Bl or A64Op.Blr:
            {
                bool resolver = i.Op == A64Op.Bl && resolvers.Contains(i.Target);
                Held? handed = Get(0);
                if (resolver && found.Arguments == null && handed is { Kind: Kind.Stack } arguments)
                {
                    // Only the first one, with the frame as it is now.
                    found.Arguments = arguments.Number;
                    found.Described = new Dictionary<long, byte>(s.Frame);
                }
                if (i.Op == A64Op.Bl && lastError.Contains(i.Target)) found.SetLastError = true;
                for (int r = 0; r <= 18; r++) s.Registers.Remove(r);
                s.Registers.Remove(30);
                s.Vectors.Clear();
                found.Pending = 0;
                if (resolver || (found.Candidates != null && i.Op == A64Op.Bl && handed is { Kind: Kind.Stack }))
                {
                    s.Registers[0] = new Held(Kind.Resolved, 0);
                    found.Pending = i.Target;
                }
                return;
            }
            case A64Op.B or A64Op.BCond or A64Op.Cbz or A64Op.Cbnz or A64Op.Tbz or A64Op.Tbnz or A64Op.Br or A64Op.Ret or A64Op.Nop or A64Op.Prfm
                or A64Op.Brk or A64Op.Udf or A64Op.Hlt or A64Op.Barrier:
                return;
        }
        // Anything else: its result is not followed.
        if (i.Rd < A64Instruction.Zr) s.Registers.Remove(i.Rd);
    }

    /// <summary>
    /// The resolver, where no library names it, by what the wrappers do with it: each hands one function the
    /// address of a record in its frame and keeps the result in a static. The function most of them agree on.
    /// </summary>
    private static ulong ResolverByUse(ICodeContext context, List<MethodDef> declarations)
    {
        var candidates = new Dictionary<ulong, int>();
        var none = new HashSet<ulong>();
        int read = 0;
        foreach (MethodDef method in declarations)
        {
            ReadArm64(context, method, none, none, candidates);
            if (++read >= 4000) break;
        }
        if (candidates.Count == 0) return 0;
        var (target, count) = candidates.MaxBy(c => c.Value);
        int total = candidates.Values.Sum();
        return count >= 3 && count * 10 >= total * 9 ? target : 0;
    }
}
