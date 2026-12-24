using Rewind.Analysis.Hir;

namespace Rewind.Analysis.Recover;

/// <summary>
/// Puts the statements of a catch clause back inside it.
///
/// The C++ handler IL2CPP writes for "catch (T e) { ... }" does little: it tests the exception's class, keeps the
/// exception and goes on - MSVC's funclet returns the place to go on at, clang's landing pad ends the catch
/// (__cxa_end_catch) - and the statements of the C# clause run after that as ordinary code of the function. Read
/// back as they stand, they follow the try statement behind a jump out of an almost empty catch:
/// "catch (T e) { e2 = e; goto L; } ... L: Log(e2); return -1;". Which code that is can be told: it is reached
/// through the handler and no other way.
///
/// So the blocks that only the handler leads to, and that stand where the try statement stands, become part of
/// the handler - up to where they meet code that is reached without an exception too. Nothing runs in another
/// order, and the same try statements stand around a clause's code as around the code after its try statement.
/// A try statement that begins in such code is then one inside the clause.
///
/// In a clause, throwing the caught exception on the way IL2CPP's "rethrow" does is "throw;" again.
/// </summary>
internal static class CatchBodies
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_CATCH_BODIES") != null;
    private static readonly bool NoRethrows = Environment.GetEnvironmentVariable("REWIND_NO_CATCH_RETHROWS") != null;

    private static IEnumerable<HBlock> Successors(HBlock block)
    {
        if (block.Statements.Count == 0) yield break;
        switch (block.Statements[^1])
        {
            case HJump j: yield return j.Target; break;
            case HBranch b: yield return b.WhenTrue; yield return b.WhenFalse; break;
            case HSwitch s:
                foreach (HBlock t in s.Targets) yield return t;
                yield return s.Default;
                break;
        }
    }

    public static void Run(HMethod method)
    {
        if (Disabled || method.TryRegions.Count == 0 || method.Blocks.Count == 0) return;
        if (HirCleanup.CheckTryRegions(method) != null) return; // not a shape to build on
        // (In any order: a clause's code stands where its try statement stands, and a try statement found to begin
        // in a clause's code moves in with it, whichever of the two is looked at first.)
        foreach (HTryRegion r in method.TryRegions.Values.OrderBy(r => r.Index).ToList())
        {
            if (r.Finally || !method.TryRegions.ContainsKey(r.Index)) continue;
            TakeIn(method, r);
        }
        if (!NoRethrows) Rethrows(method);
    }

    /// <summary>The blocks control reaches from the start without passing through <paramref name="without"/>.</summary>
    private static HashSet<HBlock> Reached(HMethod method, HBlock? without)
    {
        var handlers = new Dictionary<HBlock, List<HBlock>>();
        foreach (HTryRegion r in method.TryRegions.Values)
        {
            if (!handlers.TryGetValue(r.Entry, out List<HBlock>? list)) handlers[r.Entry] = list = [];
            list.Add(r.HandlerEntry);
        }
        var reached = new HashSet<HBlock>();
        var work = new Stack<HBlock>();
        if (!ReferenceEquals(method.Blocks[0], without)) work.Push(method.Blocks[0]);
        while (work.Count > 0)
        {
            HBlock b = work.Pop();
            if (!reached.Add(b)) continue;
            foreach (HBlock s in Successors(b))
                if (!ReferenceEquals(s, without)) work.Push(s);
            // A handler is entered from anywhere in its protected code: when that is reached, so is the handler.
            if (handlers.TryGetValue(b, out List<HBlock>? entered))
                foreach (HBlock h in entered)
                    if (!ReferenceEquals(h, without)) work.Push(h);
        }
        return reached;
    }

    private static void TakeIn(HMethod method, HTryRegion r)
    {
        int handlerScope = 2 * r.Index + 1, outer = r.Outer;
        HashSet<HBlock> all = Reached(method, null), others = Reached(method, r.HandlerEntry);
        // Only through the handler, and where the try statement stands.
        var mine = new List<HBlock>();
        foreach (HBlock b in method.Blocks)
            if (all.Contains(b) && !others.Contains(b) && b.Scope == outer)
                mine.Add(b);
        if (mine.Count == 0) return;
        var taken = new HashSet<HBlock>(mine);
        // Try statements that begin there are inside the clause from now on.
        var nested = new List<HTryRegion>();
        foreach (HTryRegion q in method.TryRegions.Values)
            if (!ReferenceEquals(q, r) && q.Outer == outer && all.Contains(q.Entry) && !others.Contains(q.Entry))
                nested.Add(q);
        foreach (HBlock b in mine) b.Scope = handlerScope;
        foreach (HTryRegion q in nested) q.Outer = handlerScope;
        if (HirCleanup.CheckTryRegions(method) == null) return;
        // (Not a shape the statements can be written in: as it was.)
        foreach (HBlock b in mine) b.Scope = outer;
        foreach (HTryRegion q in nested) q.Outer = outer;
    }

    /// <summary>
    /// "throw kept;" in a catch clause, thrown the way a rethrow is, where kept is the exception that clause caught
    /// (or the one variable that was given it): "throw;".
    /// </summary>
    private static void Rethrows(HMethod method)
    {
        // The variables given a caught exception and nothing else, by the region whose exception it is.
        var sets = new Dictionary<HVar, int>();
        var copies = new Dictionary<HVar, HVar>();
        foreach (HBlock b in method.Blocks)
            foreach (HStmt s in b.Statements)
            {
                if (s is not HAssign { Target: HLocal { Variable: var set }, Value: var value }) continue;
                sets[set] = sets.GetValueOrDefault(set) + 1;
                if (value is HLocal { Variable: var from }) copies[set] = from;
                else copies.Remove(set);
            }
        foreach (HBlock b in method.Blocks)
        {
            if (b.Scope < 0 || (b.Scope & 1) == 0 || !method.TryRegions.TryGetValue(b.Scope >> 1, out HTryRegion? r) || r.Finally) continue;
            if (b.Statements.Count == 0 || b.Statements[^1] is not HThrow { Again: true, Exception: HLocal { Variable: var thrown } } rethrow) continue;
            bool caught = ReferenceEquals(thrown, r.Exception) ||
                          (sets.GetValueOrDefault(thrown) == 1 && copies.TryGetValue(thrown, out HVar? source) && ReferenceEquals(source, r.Exception) && !thrown.AddressTaken);
            if (caught) rethrow.Exception = null;
        }
    }
}
