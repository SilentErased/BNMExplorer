using Rewind.Analysis.Hir;
using Rewind.Model;

namespace Rewind.Analysis.Recover;

/// <summary>
/// "new T(args)" whose allocation the C++ compiler made on each way to the constructor call: the object is
/// allocated raw in two branches (each computing some of the arguments), the branches meet, and the constructor
/// runs on what they made - "obj = alloc T" twice, then "obj..ctor(args)". Written so, it is no C#, and the
/// method that holds it cannot be compiled. Where every assignment of the variable is such an allocation of the
/// class whose constructor is called, and nothing reads the variable before the constructor on any way to it,
/// the allocations are dropped and the call is "obj = new T(args)". (What an allocation alone does - make an
/// object nothing has seen - is no part of what the program does until the constructor runs on it.)
/// </summary>
internal static partial class ConstructorFolding
{
    private static readonly bool NoMergedAllocations = Environment.GetEnvironmentVariable("REWIND_NO_MERGED_ALLOCATIONS") != null;

    private static bool MergedAllocations(HMethod method, MethodPipeline pipeline)
    {
        if (NoMergedAllocations) return false;
        bool any = false;
        for (int round = 0; round < 32; round++)
        {
            bool folded = false;
            foreach (HBlock block in method.Blocks)
            {
                for (int i = 0; i < block.Statements.Count; i++)
                    if (block.Statements[i] is HEval { Expression: HCall { Method.Name: ".ctor", Method.IsStatic: false, This: HLocal { Variable: var made } } call } &&
                        TryMergedAllocation(method, block, i, made, call, pipeline))
                    {
                        folded = any = true;
                        break;
                    }
                if (folded) break;
            }
            if (!folded) break;
        }
        return any;
    }

    private static bool TryMergedAllocation(HMethod method, HBlock site, int at, HVar made, HCall call, MethodPipeline pipeline)
    {
        TypeDef owner = call.Method.DeclaringType;
        if (owner.IsValueType || call.Arguments.Any(a => Names(a, made))) return false;
        MethodDef constructor = call.Method;
        TypeSig? declaring = call.DeclaringType;
        // The constructor of a base class, on an object of a class whose own constructor was pasted in and did
        // nothing but call it: "new T(args)" with that constructor of T (see OnlyCallsBase).
        if (AllocatedClass(method, made) is { } allocated && !ReferenceEquals(allocated.Definition, owner))
        {
            if (allocated.Definition is not { } derived || OnlyCallsBase(derived, allocated, call, pipeline) is not { } own) return false;
            owner = derived;
            constructor = own;
            declaring = allocated is GenericInstSig ? allocated : null;
        }
        if (owner.IsAbstract) return false;
        // Every assignment of the variable: an allocation of that very class, or another variable that holds
        // one - on as many steps as the ways meet (each of those variables assigned only so, and read only to be
        // handed on that way).
        var chain = new HashSet<HVar> { made };
        var pending = new Stack<HVar>();
        pending.Push(made);
        var allocations = new List<(HBlock Block, HStmt Statement)>();
        while (pending.Count > 0)
        {
            HVar v = pending.Pop();
            int defs = 0;
            foreach (HBlock b in method.Blocks)
                foreach (HStmt s in b.Statements)
                {
                    if (s is not HAssign { Target: HLocal { Variable: var set } } assign || !ReferenceEquals(set, v)) continue;
                    defs++;
                    if (IsAllocationOf(assign.Value, owner)) allocations.Add((b, s));
                    else if (assign.Value is HLocal { Variable: var from } && !ReferenceEquals(from, made))
                    {
                        allocations.Add((b, s));
                        if (chain.Add(from)) pending.Push(from);
                    }
                    else return false;
                }
            if (defs == 0 || chain.Count > 64) return false;
        }
        var allocationStatements = allocations.Select(a => a.Statement).ToHashSet();
        foreach (HBlock b in method.Blocks)
            foreach (HStmt s in b.Statements)
            {
                if (allocationStatements.Contains(s)) continue;
                foreach (HVar v in chain)
                    if (!ReferenceEquals(v, made) && MentionsStatement(s, v))
                        return false;
            }
        var holders = chain;
        foreach (HTryRegion r in method.TryRegions.Values)
            if (ReferenceEquals(r.Exception, made) || holders.Contains(r.Exception))
                return false;

        // Nothing reads the variable before the constructor: every other use comes after it. (Where the variable
        // is given the object only in the constructor's own block, before the call, every use elsewhere comes
        // after the constructor: the object is in the variable from there on, and nowhere before.)
        bool givenHereOnly = true;
        foreach (HBlock b in method.Blocks)
            for (int k = 0; k < b.Statements.Count; k++)
                if (b.Statements[k] is HAssign { Target: HLocal { Variable: var set } } && ReferenceEquals(set, made) && !(ReferenceEquals(b, site) && k < at))
                    givenHereOnly = false;
        Dictionary<HBlock, HashSet<HBlock>>? dominators = null;
        foreach (HBlock b in method.Blocks)
            for (int k = 0; k < b.Statements.Count; k++)
            {
                HStmt s = b.Statements[k];
                if (allocationStatements.Contains(s) || (ReferenceEquals(b, site) && k == at) || !MentionsStatement(s, made)) continue;
                bool after = ReferenceEquals(b, site) ? k > at
                    : givenHereOnly || ((dominators ??= Dominators(method)).TryGetValue(b, out HashSet<HBlock>? doms) && doms.Contains(site));
                if (!after) return false;
            }

        foreach (var (b, s) in allocations) b.Statements.Remove(s);
        int index = site.Statements.FindIndex(s => s is HEval { Expression: var e } && ReferenceEquals(e, call));
        if (index < 0) return false;
        TypeSig type = call.DeclaringType ?? owner.Sig;
        if (!ReferenceEquals(constructor, call.Method)) type = declaring ?? owner.Sig;
        site.Statements[index] = new HAssign(new HLocal(made) { Type = made.Type }, new HNewObject
        {
            Constructor = constructor,
            DeclaringType = declaring,
            Arguments = call.Arguments,
            Type = type,
        }) { Address = site.Statements[index].Address };
        return true;
    }

    /// <summary>The class the variable's object is allocated as: the one class of every allocation that reaches it, directly or through variables; null otherwise.</summary>
    private static TypeSig? AllocatedClass(HMethod method, HVar made)
    {
        TypeSig? found = null;
        var seen = new HashSet<HVar> { made };
        var pending = new Stack<HVar>();
        pending.Push(made);
        while (pending.Count > 0 && seen.Count < 64)
        {
            HVar v = pending.Pop();
            foreach (HBlock b in method.Blocks)
                foreach (HStmt s in b.Statements)
                {
                    if (s is not HAssign { Target: HLocal { Variable: var set }, Value: var value } || !ReferenceEquals(set, v)) continue;
                    if (value is HTypeExpr { Op: HTypeOp.Allocate, Target: var type })
                    {
                        if (found != null && found.Key != type.Key) return null;
                        found = type;
                    }
                    else if (value is HLocal { Variable: var from }) { if (seen.Add(from)) pending.Push(from); }
                    else return null;
                }
        }
        return found;
    }

    /// <summary>
    /// The constructor of <paramref name="derived"/> that takes what the base class constructor called takes, where
    /// its own recovered statements are that call alone, with its parameters in order (and the return): calling
    /// it is calling the base class constructor. Null otherwise.
    /// </summary>
    private static MethodDef? OnlyCallsBase(TypeDef derived, TypeSig allocated, HCall call, MethodPipeline pipeline)
    {
        // (The base class must be one the derived class derives from.)
        bool derives = false;
        for (TypeDef? t = derived; t != null && !derives; t = t.BaseType?.Definition)
            if (!ReferenceEquals(t, derived) && ReferenceEquals(t, call.Method.DeclaringType)) derives = true;
        if (!derives) return null;
        TypeSig[] classArguments = allocated is GenericInstSig g ? g.Arguments : [];
        foreach (MethodDef candidate in derived.Methods)
        {
            if (candidate.Name != ".ctor" || candidate.IsStatic || candidate.Parameters.Length != call.Method.Parameters.Length) continue;
            if (pipeline.ConstructorBody(candidate, classArguments) is not { } body) continue;
            List<HStmt> statements = body.Blocks[0].Statements;
            if (statements.Count != 2 || statements[0] is not HEval { Expression: HCall { Method: var called, This: HArg { Index: -1 }, Arguments: var given } } ||
                !ReferenceEquals(called, call.Method) || given.Length != candidate.Parameters.Length)
                continue;
            bool inOrder = true;
            for (int i = 0; i < given.Length; i++)
                if (given[i] is not HArg { Index: var index } || index != i) inOrder = false;
            if (inOrder) return candidate;
        }
        return null;
    }

    private static bool IsAllocationOf(HExpr value, TypeDef owner) =>
        value is HTypeExpr { Op: HTypeOp.Allocate, Target: var made } && ReferenceEquals(made.Definition, owner);

    private static bool Names(HExpr? e, HVar variable)
    {
        bool found = false;
        EnumeratorLoops.Rewrite(new HEval(e ?? new HConst(null, null)), x =>
        {
            if (x is HLocal l && ReferenceEquals(l.Variable, variable)) found = true;
            return null;
        });
        return found;
    }

    private static bool MentionsStatement(HStmt s, HVar variable)
    {
        bool found = false;
        EnumeratorLoops.Rewrite(s, x =>
        {
            if (x is HLocal l && ReferenceEquals(l.Variable, variable)) found = true;
            return null;
        });
        return found;
    }

    internal static Dictionary<HBlock, HashSet<HBlock>> DominatorsOf(HMethod method) => Dominators(method);

    /// <summary>For each block, the blocks every way to it from the method's start (or a handler's) goes through, itself included.</summary>
    private static Dictionary<HBlock, HashSet<HBlock>> Dominators(HMethod method)
    {
        var preds = new Dictionary<HBlock, List<HBlock>>();
        foreach (HBlock b in method.Blocks) preds[b] = [];
        void Edge(HBlock from, HBlock to)
        {
            if (preds.TryGetValue(to, out List<HBlock>? list)) list.Add(from);
        }
        foreach (HBlock b in method.Blocks)
            if (b.Statements.Count != 0)
                switch (b.Statements[^1])
                {
                    case HJump j: Edge(b, j.Target); break;
                    case HBranch br: Edge(b, br.WhenTrue); Edge(b, br.WhenFalse); break;
                    case HSwitch sw: foreach (HBlock t in sw.Targets) Edge(b, t); Edge(b, sw.Default); break;
                }
        var roots = new HashSet<HBlock>();
        if (method.Blocks.Count != 0) roots.Add(method.Blocks[0]);
        foreach (HTryRegion r in method.TryRegions.Values) roots.Add(r.HandlerEntry);
        var all = method.Blocks.ToHashSet();
        var dom = new Dictionary<HBlock, HashSet<HBlock>>();
        foreach (HBlock b in method.Blocks) dom[b] = roots.Contains(b) ? [b] : [.. all];
        for (bool changed = true; changed;)
        {
            changed = false;
            foreach (HBlock b in method.Blocks)
            {
                if (roots.Contains(b)) continue;
                HashSet<HBlock>? meet = null;
                foreach (HBlock p in preds[b])
                {
                    if (meet == null) meet = [.. dom[p]];
                    else meet.IntersectWith(dom[p]);
                }
                meet ??= [];
                meet.Add(b);
                if (!meet.SetEquals(dom[b]))
                {
                    dom[b] = meet;
                    changed = true;
                }
            }
        }
        return dom;
    }
}
