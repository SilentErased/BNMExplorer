using Rewind.Analysis.Hir;

namespace Rewind.Analysis.Recover;

/// <summary>
/// "t = x - 1; ... if (t == 1)" is "if (x == 2)".
///
/// A compiler tests a value for several numbers in a row by counting it down: "sub eax, 1; je ...; cmp eax, 1;
/// je ..." - the state of an iterator or of an async method, the cases of a small switch. Read back, the later
/// tests are of a variable that is the value less something, which hides what is asked. It also misleads the C#
/// decompiler: it follows an iterator's state through tests of the state itself, not through tests of a number
/// worked out from it; given those it still turned MoveNext into "yield return" statements, with the state taken
/// for an ordinary variable that nothing sets - an iterator that yields its first item for ever.
///
/// Where a variable is set once, to another once-set variable (or a parameter) plus or minus a constant, and is
/// only ever compared for equality with constants, each comparison is of that other variable with the constant
/// moved over, and the variable goes. (Equal or not is the same question after adding the same to both sides,
/// whatever wraps around.)
/// </summary>
internal static class ShiftedTests
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_SHIFTED_TESTS") != null;
    private static readonly bool NoNarrowConstants = Environment.GetEnvironmentVariable("REWIND_NO_NARROW_CONSTANTS") != null;
    private static readonly bool NoStateReads = Environment.GetEnvironmentVariable("REWIND_NO_STATE_READS") != null;

    /// <summary>
    /// "x == 2L" for a 32-bit x is "x == 2": the compiler compared a widened copy of the value, and what is left of
    /// that is a constant of the wider kind (which the C# decompiler does not take for a test of an iterator's
    /// state either). Only for constants from 0 to int.MaxValue, where it does not matter how x was widened.
    /// </summary>
    private static void NarrowConstants(HMethod method)
    {
        static bool Word(Rewind.Model.TypeSig? t) => t is Rewind.Model.PrimitiveSig { Element: Rewind.Runtime.Il2CppTypeEnum.I4 or Rewind.Runtime.Il2CppTypeEnum.U4 };
        HExpr? Map(HExpr e)
        {
            if (e is not HCompare { Op: HCompareOp.Eq or HCompareOp.Ne } test) return null;
            if (test.Right is HConst { Value: long r and >= 0 and <= int.MaxValue } && Word(test.Left.Type) && test.Left is not HConst)
                test.Right = new HConst((int)r, test.Left.Type);
            else if (test.Left is HConst { Value: long l and >= 0 and <= int.MaxValue } && Word(test.Right.Type) && test.Right is not HConst)
                test.Left = new HConst((int)l, test.Right.Type);
            return null;
        }
        foreach (HBlock b in method.Blocks)
            foreach (HStmt s in b.Statements)
                EnumeratorLoops.Rewrite(s, Map);
    }

    /// <summary>
    /// In a state machine's MoveNext, the state is read and then tested: the C# decompiler follows it from the
    /// read into the tests that come right behind. Where the compiler put other first things in between (the
    /// object read out of the state machine, a local set to zero), the read moves down to stand before the first
    /// test - nothing in between writes anything, so it reads the same there.
    /// </summary>
    private static void StateReadBeforeTests(HMethod method)
    {
        if (method.Method.Name != "MoveNext" || !method.Method.DeclaringType.Name.Contains("d__", StringComparison.Ordinal) || method.Blocks.Count == 0) return;
        List<HStmt> entry = method.Blocks[0].Statements;
        if (entry.Count < 3 || entry[^1] is not (HBranch or HSwitch)) return;
        int at = entry.FindIndex(s => s is HAssign { Target: HLocal, Value: HField { Object: HArg { Index: < 0 }, Field.Name: "<>1__state" } });
        if (at < 0 || at == entry.Count - 2) return;
        HVar state = ((HLocal)((HAssign)entry[at]).Target).Variable;
        for (int k = at + 1; k < entry.Count - 1; k++)
        {
            // Only variables set to things that are read: nothing that could change the state or read the copy.
            if (entry[k] is not HAssign { Target: HLocal { Variable: var set }, Value: var value } || ReferenceEquals(set, state) ||
                !HirBuilder.IsPure(value) || ConstructorFolding.Mentions(value, state)) return;
        }
        HStmt read = entry[at];
        entry.RemoveAt(at);
        entry.Insert(entry.Count - 1, read);
    }

    public static bool Run(HMethod method)
    {
        if (Disabled) return false;
        if (!NoNarrowConstants) NarrowConstants(method);
        if (!NoStateReads) StateReadBeforeTests(method);
        var sets = new Dictionary<HVar, int>();
        var setArguments = new HashSet<int>();
        var defined = new Dictionary<HVar, (HBlock Block, HAssign Assign)>();
        foreach (HBlock b in method.Blocks)
            foreach (HStmt s in b.Statements)
            {
                if (s is HAssign { Target: HArg { Index: var index } }) setArguments.Add(index);
                if (s is not HAssign { Target: HLocal { Variable: var set } } assign) continue;
                sets[set] = sets.GetValueOrDefault(set) + 1;
                defined[set] = (b, assign);
            }

        bool Steady(HExpr e) => e switch
        {
            HLocal { Variable: var v } => !v.AddressTaken && sets.GetValueOrDefault(v) == 1,
            HArg { Index: >= 0 and var index } a => !setArguments.Contains(index) && a.Type is not Rewind.Model.ByRefSig,
            _ => false,
        };
        static long? Number(HExpr e) => e is HConst { Value: int or long } c ? Convert.ToInt64(c.Value) : null;

        // The candidates: t = x + c, or x - c.
        var shifted = new Dictionary<HVar, (HExpr Of, long By)>();
        foreach (var (variable, (_, assign)) in defined)
        {
            if (variable.AddressTaken || sets[variable] != 1 || assign.Value is not HBinary { Op: HBinaryOp.Add or HBinaryOp.Sub } sum) continue;
            if (Number(sum.Right) is not long by || !Steady(sum.Left) || ReferenceEquals((sum.Left as HLocal)?.Variable, variable)) continue;
            if (!ReferenceEquals(sum.Left.Type, variable.Type) && sum.Left.Type?.Key != variable.Type.Key) continue;
            shifted[variable] = (sum.Left, sum.Op == HBinaryOp.Add ? by : -by);
        }
        if (shifted.Count == 0) return false;

        // Every mention besides the one that sets it must be an equality test against a constant.
        var mentions = new Dictionary<HVar, int>();
        var tests = new Dictionary<HVar, int>();
        foreach (HBlock b in method.Blocks)
            foreach (HStmt s in b.Statements)
                FinallyFolding.Visit(s, e =>
                {
                    if (e is HLocal { Variable: var v } && shifted.ContainsKey(v)) mentions[v] = mentions.GetValueOrDefault(v) + 1;
                    if (e is HCompare { Op: HCompareOp.Eq or HCompareOp.Ne } test)
                    {
                        if (test.Left is HLocal { Variable: var l } && shifted.ContainsKey(l) && Number(test.Right) != null) tests[l] = tests.GetValueOrDefault(l) + 1;
                        else if (test.Right is HLocal { Variable: var r } && shifted.ContainsKey(r) && Number(test.Left) != null) tests[r] = tests.GetValueOrDefault(r) + 1;
                    }
                });
        var gone = new HashSet<HVar>();
        foreach (var (variable, _) in shifted)
            if (tests.GetValueOrDefault(variable) != 0 && mentions.GetValueOrDefault(variable) == tests[variable] + 1)
                gone.Add(variable);
        // (A variable that is another one of these, shifted: left for the next round.)
        gone.RemoveWhere(v => shifted[v].Of is HLocal { Variable: var of } && gone.Contains(of));
        if (gone.Count == 0) return false;

        HExpr? Map(HExpr e)
        {
            if (e is not HCompare { Op: HCompareOp.Eq or HCompareOp.Ne } test) return null;
            bool left = test.Left is HLocal { Variable: var l } && gone.Contains(l) && Number(test.Right) != null;
            bool right = !left && test.Right is HLocal { Variable: var r } && gone.Contains(r) && Number(test.Left) != null;
            if (!left && !right) return null;
            HVar variable = ((HLocal)(left ? test.Left : test.Right)).Variable;
            HConst number = (HConst)(left ? test.Right : test.Left);
            var (of, by) = shifted[variable];
            // x + by == k  is  x == k - by, in the width of x (a counted-down copy is often compared as a wider
            // number than the variable it was made from: "state == 2L" is not a test of the state the C# decompiler
            // follows).
            bool wide = of.Type is Rewind.Model.PrimitiveSig { Element: Rewind.Runtime.Il2CppTypeEnum.I8 or Rewind.Runtime.Il2CppTypeEnum.U8 };
            long difference = unchecked(Convert.ToInt64(number.Value) - by);
            var constant = new HConst(wide ? difference : unchecked((int)difference), wide ? number.Type : of.Type);
            HExpr value = HirCopy.Of(of);
            return new HCompare(test.Op, left ? value : constant, left ? constant : value) { Type = test.Type };
        }
        foreach (HBlock b in method.Blocks)
        {
            foreach (HStmt s in b.Statements) EnumeratorLoops.Rewrite(s, Map);
            b.Statements.RemoveAll(s => s is HAssign { Target: HLocal { Variable: var v } } && gone.Contains(v));
        }
        return true;
    }
}
