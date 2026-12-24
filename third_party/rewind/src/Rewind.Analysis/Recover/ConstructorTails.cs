using Rewind.Analysis.Hir;
using Rewind.Model;

namespace Rewind.Analysis.Recover;

/// <summary>
/// Gives each branch its own constructor call again where the compiler made them share one.
///
/// "x = a ? new Entry(first, kind) : new Entry(second, kind)" - or the two halves of an if that each make an
/// object - is two allocations and two constructor calls. Two calls of the same function at the end of two
/// branches are one call after the branches meet as far as the C++ compiler is concerned: each branch allocates,
/// puts its own values where the arguments go, and both go on to the single call. What that leaves is an
/// allocation in each branch and, after them, a constructor run on "whichever object it was" - nothing IL allows
/// outside a constructor, and nothing C# can say.
///
/// Here the call goes back to the end of every branch it was taken from, where it and that branch's allocation
/// are "x = new T(arguments)" again. Only where that is plainly the same thing: every way into the place where
/// the call stands is a branch that ends by going there and nowhere else, each allocates its object and does
/// nothing else with it, and the call is the first thing that happens after they meet.
/// </summary>
internal static class ConstructorTails
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_CONSTRUCTOR_TAILS") != null;

    public static bool Run(HMethod method)
    {
        if (Disabled || method.Blocks.Count < 3) return false;
        bool any = false;
        for (int round = 0; round < 16; round++)
        {
            Dictionary<HBlock, List<HBlock>> into = Predecessors(method);
            bool changed = false;
            foreach (HBlock merge in method.Blocks)
            {
                if (merge.Statements.Count == 0 || ReferenceEquals(merge, method.Blocks[0])) continue;
                if (merge.Statements[0] is not HEval { Expression: HCall { Method: { Name: ".ctor", IsStatic: false }, This: HLocal, Constrained: null } call } shared) continue;
                if (!into.TryGetValue(merge, out List<HBlock>? branches) || branches.Count < 2) continue;
                if (method.TryRegions.Values.Any(r => ReferenceEquals(r.Entry, merge) || ReferenceEquals(r.HandlerEntry, merge))) continue;
                if (!Hoist(method, merge, shared, call, branches)) continue;
                changed = any = true;
                break;
            }
            if (!changed) break;
        }
        return any;
    }

    private static Dictionary<HBlock, List<HBlock>> Predecessors(HMethod method)
    {
        var into = new Dictionary<HBlock, List<HBlock>>();
        void Add(HBlock from, HBlock to)
        {
            if (!into.TryGetValue(to, out List<HBlock>? list)) into[to] = list = [];
            list.Add(from);
        }
        foreach (HBlock b in method.Blocks)
        {
            if (b.Statements.Count == 0) continue;
            switch (b.Statements[^1])
            {
                case HJump j: Add(b, j.Target); break;
                case HBranch br: Add(b, br.WhenTrue); Add(b, br.WhenFalse); break;
                case HSwitch sw:
                    foreach (HBlock t in sw.Targets) Add(b, t);
                    Add(b, sw.Default);
                    break;
            }
        }
        return into;
    }

    /// <summary>A copy of an argument, where it is something plain enough to be written once per branch; else null.</summary>
    private static HExpr? Copy(HExpr e)
    {
        switch (e)
        {
            case HConst c: return new HConst(c.Value, c.Type);
            case HLocal l: return new HLocal(l.Variable) { Type = l.Type };
            case HArg a: return new HArg(a.Index) { Type = a.Type };
            case HField f:
            {
                HExpr? on = null;
                if (f.Object != null && (on = Copy(f.Object)) == null) return null;
                return new HField { Object = on, Field = f.Field, DeclaringType = f.DeclaringType, Type = f.Type };
            }
            case HConv c: return Copy(c.Operand) is { } converted ? new HConv(c.Kind, converted) { Type = c.Type } : null;
            case HAddressOf a: return Copy(a.Target) is { } target ? new HAddressOf(target) { Type = a.Type } : null;
            case HTypeExpr { Op: not HTypeOp.Allocate } t:
            {
                HExpr? inner = null;
                if (t.Operand != null && (inner = Copy(t.Operand)) == null) return null;
                return new HTypeExpr(t.Op, t.Target, inner) { Type = t.Type };
            }
            case HMethodPointer p:
                return new HMethodPointer { Method = p.Method, DeclaringType = p.DeclaringType, MethodArguments = p.MethodArguments, VirtualOn = p.VirtualOn, Type = p.Type };
            default: return null;
        }
    }

    private static int Mentions(HMethod method, HVar variable)
    {
        int count = 0;
        foreach (HBlock b in method.Blocks)
            foreach (HStmt s in b.Statements)
                if (ConstructorFolding.Mentions(s, variable))
                    count++;
        return count;
    }

    private static bool Hoist(HMethod method, HBlock merge, HEval shared, HCall call, List<HBlock> branches)
    {
        HVar held = ((HLocal)call.This!).Variable;
        MethodDef constructor = call.Method;
        // (The arguments must not be the object itself, and must be something each branch can write out.)
        foreach (HExpr argument in call.Arguments)
            if (argument == null || ConstructorFolding.Mentions(argument, held) || Copy(argument) == null)
                return false;

        // Each branch: ends by going here and nowhere else, in the same try region; allocates an object of the
        // constructor's class, hands it to the shared variable, and does nothing else with either.
        var plans = new List<(HBlock Block, int Allocation, int Handed, TypeSig Type)>();
        foreach (HBlock branch in branches)
        {
            if (ReferenceEquals(branch, merge) || branch.Scope != merge.Scope) return false;
            if (plans.Any(p => ReferenceEquals(p.Block, branch))) return false;
            List<HStmt> s = branch.Statements;
            if (s.Count < 2 || s[^1] is not HJump { Target: var target } || !ReferenceEquals(target, merge)) return false;
            int handed = -1;
            for (int k = s.Count - 2; k >= 0 && handed < 0; k--)
            {
                if (s[k] is HAssign { Target: HLocal { Variable: var to } } && ReferenceEquals(to, held)) handed = k;
                else if (ConstructorFolding.Mentions(s[k], held)) return false;
            }
            if (handed < 0) return false;
            var given = (HAssign)s[handed];
            int allocation = handed;
            TypeSig? type;
            if (given.Value is HTypeExpr { Op: HTypeOp.Allocate } direct) type = direct.Target;
            else if (given.Value is HLocal { Variable: var fresh })
            {
                // "o = allocate; ...; x = o": o is nothing but this object on its way to x.
                allocation = -1;
                for (int k = handed - 1; k >= 0 && allocation < 0; k--)
                {
                    if (s[k] is HAssign { Target: HLocal { Variable: var made }, Value: HTypeExpr { Op: HTypeOp.Allocate } } && ReferenceEquals(made, fresh)) allocation = k;
                    else if (ConstructorFolding.Mentions(s[k], fresh)) return false;
                }
                if (allocation < 0 || Mentions(method, fresh) != 2) return false;
                type = ((HTypeExpr)((HAssign)s[allocation]).Value).Target;
            }
            else return false;
            if (type.Definition == null || !ReferenceEquals(type.Definition, constructor.DeclaringType)) return false;
            plans.Add((branch, allocation, handed, type));
        }

        foreach (var (branch, allocation, handed, type) in plans)
        {
            List<HStmt> s = branch.Statements;
            var arguments = new HExpr[call.Arguments.Length];
            for (int i = 0; i < arguments.Length; i++) arguments[i] = Copy(call.Arguments[i])!;
            var created = new HNewObject
            {
                Constructor = constructor,
                DeclaringType = call.DeclaringType ?? (type is GenericInstSig ? type : null),
                Arguments = arguments,
                Type = type,
            };
            var made = new HAssign(new HLocal(held) { Type = call.This!.Type }, created) { Address = shared.Address };
            // (Later one first, so that the earlier index still holds.)
            s.RemoveAt(handed);
            if (allocation != handed) s.RemoveAt(allocation);
            s.Insert(s.Count - 1, made);
        }
        merge.Statements.RemoveAt(0);
        return true;
    }
}
