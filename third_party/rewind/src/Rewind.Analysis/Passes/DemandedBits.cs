using Rewind.Analysis.Ir;

namespace Rewind.Analysis.Passes;

/// <summary>
/// Bits of a value nothing looks at. x64 sets a flag with SETcc, which writes only the low byte of its register:
/// the rest of the register keeps whatever it held before - a count, a reference, the result of an unrelated call
/// - and the compiler is right not to care, because only the low byte is read afterwards. The lifter writes that
/// faithfully, "(old &amp; ~0xFF) | flag", and where the old value is a reference the recovery sees a reference
/// used as a number, though not one of its bits reaches anything (the same with the 16- and 32-bit forms, and
/// wherever a value is masked and later cut down to fewer bits).
///
/// This works out, for every value, which of its bits some use can tell apart (a use that cuts it to 8 bits
/// looks at 8; a sum looks at as many low bits as are looked at of the result; a load address, a stored value,
/// a call argument, a comparison look at all of them), and turns an AND with a constant that keeps none of the
/// bits looked at into 0 - and an OR or XOR with 0 into its other operand. What was masked away then has no use
/// left.
/// </summary>
public static class DemandedBits
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_DEMANDED_BITS") != null;

    /// <param name="argumentBits">
    /// For an input of a call: the bits of it the called code can look at (what every method that may be called
    /// takes in that register: eight bits for a bool or a byte, say), or null for all of them.
    /// </param>
    public static bool Run(Function fn, Func<Node, int, ulong?>? argumentBits = null)
    {
        if (Disabled || Compute(fn, argumentBits) is not { } demand) return false;
        return Rewrite(fn, demand);
    }

    /// <summary>For every value of the function, the bits of it some use can tell apart; null when the analysis does not settle.</summary>
    public static Dictionary<Node, ulong>? Compute(Function fn, Func<Node, int, ulong?>? argumentBits = null)
    {
        var demand = new Dictionary<Node, ulong>();
        ulong D(Node n) => demand.TryGetValue(n, out ulong d) ? d : 0;
        static ulong All(Node n) => n.Type.IsInt() ? n.Type.Mask() : ulong.MaxValue;
        static ulong LowUpTo(ulong bits) => bits == 0 ? 0 : bits >= 1UL << 63 ? ulong.MaxValue : (1UL << (64 - System.Numerics.BitOperations.LeadingZeroCount(bits))) - 1;
        bool changed;
        bool Need(Node input, ulong bits)
        {
            bits &= All(input);
            ulong old = D(input);
            if ((old | bits) == old) return false;
            demand[input] = old | bits;
            return true;
        }

        var nodes = new List<Node>();
        foreach (Block b in fn.Blocks)
        {
            foreach (Node n in b.Phis) if (!n.Dead) nodes.Add(n);
            foreach (Node n in b.Nodes) if (!n.Dead) nodes.Add(n);
        }
        for (int round = 0; round < 64; round++)
        {
            changed = false;
            for (int k = nodes.Count - 1; k >= 0; k--)
            {
                Node n = nodes[k];
                ulong d = D(n);
                Node[] input = n.In;
                switch (n.Op)
                {
                    case Op.Phi:
                        foreach (Node i in input) changed |= Need(i, d);
                        break;
                    case Op.Trunc:
                    case Op.ZExt when input.Length == 1:
                        changed |= Need(input[0], d);
                        break;
                    case Op.SExt when input.Length == 1:
                    {
                        ulong inside = All(input[0]);
                        changed |= Need(input[0], (d & inside) | ((d & ~inside) != 0 ? 1UL << (input[0].Type.Bits() - 1) : 0));
                        break;
                    }
                    case Op.And when input.Length == 2:
                        changed |= Need(input[0], input[1].IsConst ? d & input[1].UImm : d);
                        changed |= Need(input[1], input[0].IsConst ? d & input[0].UImm : d);
                        break;
                    case Op.Or or Op.Xor when input.Length == 2:
                        changed |= Need(input[0], d);
                        changed |= Need(input[1], d);
                        break;
                    case Op.Not when input.Length == 1:
                        changed |= Need(input[0], d);
                        break;
                    case Op.Add or Op.Sub or Op.Mul when input.Length == 2:
                        changed |= Need(input[0], LowUpTo(d));
                        changed |= Need(input[1], LowUpTo(d));
                        break;
                    case Op.Neg when input.Length == 1:
                        changed |= Need(input[0], LowUpTo(d));
                        break;
                    case Op.Shl when input.Length == 2 && input[1].IsConst && input[1].Imm is >= 0 and < 64:
                        changed |= Need(input[0], d >> (int)input[1].Imm);
                        changed |= Need(input[1], All(input[1]));
                        break;
                    case Op.ShrU when input.Length == 2 && input[1].IsConst && input[1].Imm is >= 0 and < 64:
                        changed |= Need(input[0], d << (int)input[1].Imm);
                        changed |= Need(input[1], All(input[1]));
                        break;
                    case Op.ShrS when input.Length == 2 && input[1].IsConst && input[1].Imm is >= 0 and < 64:
                    {
                        int shift = (int)input[1].Imm, width = input[0].Type.Bits();
                        ulong moved = d << shift;
                        // (Bits shifted in at the top are copies of the sign bit.)
                        bool signCopies = width > 0 && shift > 0 && (d >> Math.Max(0, width - shift)) != 0;
                        changed |= Need(input[0], moved | (signCopies || shift == 0 && (d >> (width - 1)) != 0 ? 1UL << (width - 1) : 0));
                        changed |= Need(input[1], All(input[1]));
                        break;
                    }
                    case Op.Select when input.Length == 3:
                        changed |= Need(input[0], All(input[0]));
                        changed |= Need(input[1], d);
                        changed |= Need(input[2], d);
                        break;
                    case Op.Concat when input.Length == 2:
                        changed |= Need(input[0], d >> 32);
                        changed |= Need(input[1], d & 0xFFFFFFFFUL);
                        break;
                    case Op.Call or Op.TailCall when argumentBits != null:
                        for (int a = 0; a < input.Length; a++) changed |= Need(input[a], argumentBits(n, a) ?? All(input[a]));
                        break;
                    default:
                        // Effects, comparisons, conversions to and from floats, everything else: every bit.
                        foreach (Node i in input) changed |= Need(i, All(i));
                        break;
                }
            }
            if (!changed) break;
            if (round == 63) return null; // (no fixed point: leave everything as it is)
        }
        return demand;
    }

    private static bool Rewrite(Function fn, Dictionary<Node, ulong> demand)
    {
        ulong D(Node n) => demand.TryGetValue(n, out ulong d) ? d : 0;
        var nodes = new List<Node>();
        foreach (Block b in fn.Blocks)
        {
            foreach (Node n in b.Phis) if (!n.Dead) nodes.Add(n);
            foreach (Node n in b.Nodes) if (!n.Dead) nodes.Add(n);
        }
        bool any = false;
        // An AND that keeps none of the bits looked at is 0; an OR or XOR with 0 is its other operand.
        var replace = new Dictionary<Node, Node>();
        Node Resolve(Node n)
        {
            for (int guard = 0; guard < 64 && replace.TryGetValue(n, out Node? r); guard++) n = r;
            return n;
        }
        foreach (Node n in nodes)
        {
            if (n.Op != Op.And || n.In.Length != 2 || !n.Type.IsInt()) continue;
            ulong d = D(n);
            if (d == 0) continue;
            ulong kept = n.In[1].IsConst ? n.In[1].UImm : n.In[0].IsConst ? n.In[0].UImm : ulong.MaxValue;
            if ((kept & d) != 0) continue;
            Node zero = fn.NewNode(Op.Const, n.Type, null);
            zero.Imm = 0;
            replace[n] = zero;
            any = true;
        }
        if (!any) return false;
        foreach (Node n in nodes)
            for (int i = 0; i < n.In.Length; i++) n.In[i] = Resolve(n.In[i]);
        foreach (Node n in nodes)
        {
            if (n.Op is not (Op.Or or Op.Xor) || n.In.Length != 2) continue;
            if (n.In[0].IsConstValue(0) && n.In[1].Type == n.Type) replace[n] = n.In[1];
            else if (n.In[1].IsConstValue(0) && n.In[0].Type == n.Type) replace[n] = n.In[0];
        }
        foreach (Node n in nodes)
            for (int i = 0; i < n.In.Length; i++) n.In[i] = Resolve(n.In[i]);
        foreach (var (key, value) in fn.Params.ToList()) fn.Params[key] = Resolve(value);
        return true;
    }
}
