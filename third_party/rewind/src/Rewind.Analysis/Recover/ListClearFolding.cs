using Rewind.Analysis.Hir;
using Rewind.Model;
using Rewind.Runtime;

namespace Rewind.Analysis.Recover;

/// <summary>
/// "list.Clear()" where the C++ compiler pasted List&lt;T&gt;.Clear in. It is
/// <code>
///   _version++;
///   if (T holds references) { int size = _size; _size = 0; if (size &gt; 0) Array.Clear(_items, 0, size); }
///   else _size = 0;
/// </code>
/// and at the site, for a T that holds references:
/// <code>
///   [count = list.Count;] v = list._version; list._size = 0; list._version = v + 1;
///   if (count &lt; 1) goto next; else goto clear;
///   clear: Array.Clear(list._items, 0, count); goto next;
/// </code>
/// for one that holds none, the two stores alone. The count of changes is written in one of three ways (one
/// more than it, through a temporary read before, or a temporary that is one more); the size may be read at
/// the site or be one the compiler knows already (from a loop, from the caller) - it reuses a value only where
/// it is the same.
///
/// Where the caller's own next test follows, the compiler often keeps it on the clearing way only: on the
/// other it knows how the test comes out (nothing was called there that could change what it reads) and goes
/// straight where the test would lead. Put back, that test runs on both ways and leads there on that one too;
/// so it is allowed where it computes nothing with an effect and that place is one of its targets.
/// </summary>
internal static class ListClearFolding
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_LIST_CLEAR_FOLD") != null;
    private static readonly bool NoMergedTests = Environment.GetEnvironmentVariable("REWIND_NO_LIST_CLEAR_MERGED") != null;

    public static int Run(HMethod method)
    {
        if (Disabled || ListAddFolding.IsList(method.Method.DeclaringType)) return 0;
        int folded = 0;
        for (int round = 0; round < 64; round++)
        {
            var predecessors = ListAddFolding.Predecessors(method);
            bool any = false;
            foreach (HBlock block in method.Blocks.ToList())
                if (TryFold(method, block, predecessors))
                {
                    folded++;
                    any = true;
                    break;
                }
            if (!any) break;
        }
        if (folded != 0) HirCleanup.RemoveUnreachable(method);
        return folded;
    }

    private static bool IsListField(HExpr e, HExpr list, string name) => ListAddFolding.IsListField(e, list, name);

    /// <summary>Whether a list of this element type clears its items (Array.Clear): it does unless they are values without references.</summary>
    private static bool? ClearsItems(TypeSig? listType)
    {
        if (listType is not GenericInstSig { Arguments: [var element] }) return null;
        switch (element)
        {
            case PrimitiveSig p: return !p.IsValueType;
            case PointerSig: return false;
        }
        if (element.Definition is not { } definition || element.ContainsGenericParameter) return null;
        if (!definition.IsValueType) return true;
        if (definition.IsEnum) return false;
        // (A blittable struct holds no references; any other struct may, so it is taken to.)
        return element is GenericInstSig ? null : definition.IsBlittable ? false : null;
    }

    private static bool TryFold(HMethod method, HBlock head, Dictionary<HBlock, int> predecessors)
    {
        if (head.Statements.Count < 2) return false;
        // The size set to nothing: the list.
        int sizeAt = -1;
        HExpr? list = null;
        for (int i = 0; i < head.Statements.Count; i++)
            if (head.Statements[i] is HAssign { Target: HField { Field.Name: "_size", Field.DeclaringType: var owner, Object: (HLocal or HArg) and var on }, Value: HConst { Value: 0 } } &&
                ListAddFolding.IsList(owner))
            {
                sizeAt = i;
                list = on;
                break;
            }
        if (list == null) return false;
        TypeSig? listType = list is HLocal { Variable: var lv } ? lv.Type : list.Type;

        // The count of changes made one more.
        int versionAt = -1, versionTempAt = -1;
        HVar? versionTemp = null;
        for (int i = 0; i < head.Statements.Count; i++)
        {
            if (head.Statements[i] is not HAssign { Target: var target, Value: var value } || !IsListField(target, list, "_version")) continue;
            if (value is HBinary { Op: HBinaryOp.Add, Left: var old, Right: HConst { Value: 1 } })
            {
                if (IsListField(old, list, "_version")) versionAt = i;
                else if (old is HLocal { Variable: var temp })
                    for (int k = 0; k < i; k++)
                        if (head.Statements[k] is HAssign { Target: HLocal { Variable: var read }, Value: var readValue } && ReferenceEquals(read, temp) && IsListField(readValue, list, "_version"))
                            (versionAt, versionTempAt, versionTemp) = (i, k, temp);
            }
            else if (value is HLocal { Variable: var plusOne })
                for (int k = 0; k < i; k++)
                    if (head.Statements[k] is HAssign { Target: HLocal { Variable: var read }, Value: HBinary { Op: HBinaryOp.Add, Left: var old2, Right: HConst { Value: 1 } } } &&
                        ReferenceEquals(read, plusOne) && IsListField(old2, list, "_version"))
                        (versionAt, versionTempAt, versionTemp) = (i, k, plusOne);
        }
        if (versionAt < 0) return false;
        if (versionTemp != null && Mentions(method, versionTemp) != 2) return false;

        bool? clears = ClearsItems(listType);
        int countAt = -1;
        HVar? count = null;
        HBranch? branch = null;
        HBlock? clear = null, skip = null;
        HStmt? tail = null;
        int last = Math.Max(sizeAt, versionAt);
        if (clears == false)
        {
            // Nothing to clear: the two stores are all.
        }
        else if (head.Statements[^1] is HBranch)
        {
            branch = (HBranch)head.Statements[^1];
            if (!EmptyTest(branch.Condition, out count, out bool emptyWhenTrue)) return false;
            clear = emptyWhenTrue ? branch.WhenFalse : branch.WhenTrue;
            skip = emptyWhenTrue ? branch.WhenTrue : branch.WhenFalse;
            if (ReferenceEquals(clear, skip) || predecessors.GetValueOrDefault(clear) != 1 || clear.Scope != head.Scope || clear.Statements.Count != 2) return false;
            if (clear.Statements[0] is not HEval { Expression: HCall { Method: { Name: "Clear", IsStatic: true } arrayClear, Arguments: [var items, HConst { Value: 0 }, HLocal { Variable: var cleared }] } } ||
                arrayClear.DeclaringType.FullName != "System.Array" || !ReferenceEquals(cleared, count) || !IsListField(items, list, "_items"))
                return false;
            // What follows on the clearing way: a jump to where the other way goes, or the caller's test that leads there too.
            tail = clear.Statements[1];
            if (tail is HJump { Target: var to }) { if (!ReferenceEquals(to, skip)) return false; }
            else if (tail is HBranch { Condition: var second } merged)
            {
                if (NoMergedTests || !ListAddFolding.Quiet(second) || ListAddFolding.MentionsExpr(second, list) ||
                    !(ReferenceEquals(merged.WhenTrue, skip) || ReferenceEquals(merged.WhenFalse, skip)))
                    return false;
            }
            else return false;
            // The size before: read here, or a value the compiler knows to be it (a local set before).
            for (int i = 0; i < sizeAt; i++)
                if (head.Statements[i] is HAssign { Target: HLocal { Variable: var counted }, Value: var sizeRead } && ReferenceEquals(counted, count) &&
                    (IsListField(sizeRead, list, "_size") || sizeRead is HCall { Method.Name: "get_Count", This: { } on, Arguments.Length: 0 } getter &&
                     ListAddFolding.IsList(getter.Method.DeclaringType) && HirCleanup.Same(on, list)))
                    countAt = i;
            if (countAt < 0 && AssignedIn(head, count!)) return false;
        }
        else return false;

        // The caller's own statements between the parts: values only, nothing about the list.
        int first = new[] { countAt, versionAt, sizeAt, versionTempAt }.Where(i => i >= 0).Min();
        int end = branch != null ? head.Statements.Count - 1 : last;
        for (int i = first; i < end; i++)
        {
            if (i == countAt || i == versionAt || i == sizeAt || i == versionTempAt) continue;
            HStmt s = head.Statements[i];
            if (s is not HAssign { Target: HLocal { Variable: var local } } assign || ListAddFolding.MentionsExpr(assign.Value, list) || !ListAddFolding.Quiet(assign.Value) ||
                ReferenceEquals(local, count) || (list is HLocal { Variable: var held } && ReferenceEquals(held, local)))
                return false;
        }

        TypeDef listDef = ((HField)((HAssign)head.Statements[sizeAt]).Target).Field.DeclaringType;
        MethodDef? clearMethod = listDef.Methods.FirstOrDefault(m => m.Name == "Clear" && !m.IsStatic && m.Parameters.Length == 0);
        if (clearMethod == null) return false;
        var call = new HEval(new HCall
        {
            Method = clearMethod, DeclaringType = listType is GenericInstSig ? listType : null, This = list, Arguments = [], Type = clearMethod.ReturnType,
        }) { Address = head.Statements[sizeAt].Address };

        // The count: the caller may use it later (it is the size before the Clear: read as Count, first).
        bool countUsed = count != null && countAt >= 0 && Mentions(method, count) > 3;
        var remove = new List<int> { versionAt, sizeAt };
        if (versionTempAt >= 0) remove.Add(versionTempAt);
        if (countAt >= 0 && !countUsed) remove.Add(countAt);
        if (branch != null)
        {
            head.Statements.RemoveAt(head.Statements.Count - 1);
            foreach (int i in remove.OrderByDescending(i => i)) head.Statements.RemoveAt(i);
            head.Statements.Add(call);
            head.Statements.Add(tail!);
            clear!.Statements.Clear();
            clear.Statements.Add(new HJump(skip!) { Address = call.Address }); // (unreachable now; removed with the others)
        }
        else
        {
            // Where the last of the stores was.
            head.Statements.Insert(last + 1, call);
            foreach (int i in remove.OrderByDescending(i => i)) head.Statements.RemoveAt(i);
        }
        if (versionTemp != null) method.Locals.Remove(versionTemp);
        if (count != null && countAt >= 0 && !countUsed) method.Locals.Remove(count);
        return true;
    }

    private static bool AssignedIn(HBlock block, HVar v) =>
        block.Statements.Any(s => s is HAssign { Target: HLocal { Variable: var set } } && ReferenceEquals(set, v));

    /// <summary>The test "there is nothing to clear": count &lt; 1, count &lt;= 0, count == 0 (or the opposite, emptyWhenTrue false).</summary>
    private static bool EmptyTest(HExpr condition, out HVar? count, out bool emptyWhenTrue)
    {
        count = null;
        emptyWhenTrue = false;
        if (condition is not HCompare { Left: var l, Right: var r, Op: var op }) return false;
        long? Constant(HExpr e) => e is HConst { Value: int i } ? i : e is HConst { Value: long g } ? g : null;
        long k;
        if (l is HLocal { Variable: var left } && Constant(r) is { } kr) (count, k) = (left, kr);
        else if (r is HLocal { Variable: var right } && Constant(l) is { } kl)
        {
            // (Written the other way round.)
            op = op switch { HCompareOp.Lt => HCompareOp.Gt, HCompareOp.Le => HCompareOp.Ge, HCompareOp.Gt => HCompareOp.Lt, HCompareOp.Ge => HCompareOp.Le, _ => op };
            (count, k) = (right, kl);
        }
        else return false;
        // (A count is never negative: "< 1", "<= 0" and "== 0" say the same.)
        switch (op, k)
        {
            case (HCompareOp.Lt, 1) or (HCompareOp.Le, 0) or (HCompareOp.Eq, 0): emptyWhenTrue = true; return true;
            case (HCompareOp.Ge, 1) or (HCompareOp.Gt, 0) or (HCompareOp.Ne, 0): emptyWhenTrue = false; return true;
            default: return false;
        }
    }

    private static int Mentions(HMethod method, HVar v)
    {
        int n = 0;
        foreach (HBlock block in method.Blocks)
            foreach (HStmt s in block.Statements)
                FinallyFolding.Visit(s, x => { if (x is HLocal { Variable: var l } && ReferenceEquals(l, v)) n++; });
        return n;
    }
}
