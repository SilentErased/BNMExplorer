using Rewind.Analysis.Hir;
using Rewind.Model;

namespace Rewind.Analysis.Recover;

/// <summary>
/// "new &lt;Steps&gt;d__7(0) { &lt;&gt;4__this = this, count = n }" outside Steps is "Steps(n)".
///
/// An iterator method is compiled to a few statements: its state machine is created and given "this" and the
/// arguments, and that is all (the method's own statements run later, in the state machine's MoveNext). Short as
/// it is, the C++ compiler pastes it into nearly every caller, where it reads as the creation of a class nobody
/// wrote - a private class of the iterator's type, which code of another type may not even name. Only the
/// iterator method itself creates its state machine, so wherever else those statements stand they are a call of
/// it, and are written as one.
///
/// Done where the method is found for certain: the one method of that name in the type that owns the class whose
/// parameters are exactly what is stored (by the names the compiler gives the fields), and whose own statements
/// create that class (or, where those were not recovered, that has no namesake). The values stored only compute,
/// so their order does not matter; a virtual iterator that a subclass may replace is left as it is, since the
/// pasted statements are those of one particular method.
/// </summary>
internal static class IteratorCalls
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_ITERATOR_CALLS") != null;

    public static void Run(HMethod method, MethodPipeline pipeline)
    {
        if (Disabled) return;
        Dictionary<HVar, int>? sets = null;
        foreach (HBlock block in method.Blocks)
        {
            List<HStmt> list = block.Statements;
            for (int i = 0; i < list.Count; i++)
            {
                if (list[i] is not HAssign { Target: HLocal { Variable: var made } target, Value: HNewObject { Arguments: [HConst { Value: int state }] } creation } assign) continue;
                TypeDef machine = creation.Constructor.DeclaringType;
                if (state is not (0 or -2) || creation.DeclaringType is GenericInstSig || machine.GenericParameters.Length != 0) continue;
                if (IteratorName(machine) is not { } name || machine.DeclaringType is not { GenericParameters.Length: 0 } owner) continue;
                // (The state machine makes copies of itself, in GetEnumerator.)
                if (ReferenceEquals(method.Method.DeclaringType, machine)) continue;

                // What the new object is given: "this" and the arguments, each a value that only computes.
                int end = i + 1;
                HExpr? receiver = null;
                var stored = new Dictionary<string, (HExpr Value, FieldDef Field)>(StringComparer.Ordinal);
                bool plain = true;
                while (end < list.Count && list[end] is HAssign { Target: HField { Object: HLocal { Variable: var into }, Field: var field }, Value: var value } &&
                       ReferenceEquals(into, made))
                {
                    if (!HirBuilder.IsPure(value) || ConstructorFolding.Mentions(value, made) || field.IsStatic) { plain = false; break; }
                    if (field.Name == "<>4__this")
                    {
                        if (receiver != null) { plain = false; break; }
                        receiver = value;
                    }
                    else if (!stored.TryAdd(field.Name, (value, field))) { plain = false; break; }
                    end++;
                }
                if (!plain) continue;
                if (Find(owner, machine, name, state, receiver != null, stored, method.Method, pipeline) is not { } iterator) continue;

                // The variable holds the iterator from here on, as what the method returns: nothing may use it as
                // the class it was (a field of it read, a method of the class called on it).
                sets ??= CountSets(method);
                if (made.AddressTaken || sets.GetValueOrDefault(made) != 1 || !OnlyHandedOn(method, made, assign, list, i + 1, end)) continue;

                var arguments = new HExpr[iterator.Parameters.Length];
                string prefix = state == -2 ? "<>3__" : "";
                for (int p = 0; p < arguments.Length; p++) arguments[p] = stored[prefix + iterator.Parameters[p].Name].Value;
                var call = new HCall
                {
                    Method = iterator,
                    This = receiver,
                    Arguments = arguments,
                    Virtual = iterator.IsVirtual,
                    Type = iterator.ReturnType,
                };
                list.RemoveRange(i + 1, end - i - 1);
                list[i] = new HAssign(target, call) { Address = assign.Address };
                made.Type = iterator.ReturnType;
                foreach (HBlock b in method.Blocks)
                    foreach (HStmt s in b.Statements)
                        FinallyFolding.Visit(s, e =>
                        {
                            if (e is HLocal l && ReferenceEquals(l.Variable, made)) l.Type = iterator.ReturnType;
                        });
            }
        }
    }

    /// <summary>"Steps" for the class "&lt;Steps&gt;d__7" the compiler makes for the iterator Steps; null for any other class.</summary>
    private static string? IteratorName(TypeDef machine)
    {
        string full = machine.Name;
        int close = full.IndexOf(">d__", StringComparison.Ordinal);
        if (close <= 1 || full[0] != '<' || machine.IsValueType) return null;
        for (int k = close + 4; k < full.Length; k++)
            if (!char.IsAsciiDigit(full[k]))
                return null;
        if (close + 4 == full.Length) return null;
        return machine.Fields.Any(f => f.Name == "<>1__state" && !f.IsStatic) ? full[1..close] : null;
    }

    private static MethodDef? Find(TypeDef owner, TypeDef machine, string name, int state, bool onObject,
        Dictionary<string, (HExpr Value, FieldDef Field)> stored, MethodDef here, MethodPipeline pipeline)
    {
        // An iterator that returns a sequence starts as -2 with its arguments kept as "<>3__name"; one that
        // returns an enumerator starts as 0 with them as "name".
        string prefix = state == -2 ? "<>3__" : "";
        MethodDef? found = null;
        int namesakes = 0;
        foreach (MethodDef candidate in owner.Methods)
        {
            if (candidate.Name != name) continue;
            namesakes++;
            if (candidate.IsStatic == onObject || candidate.GenericParameters.Length != 0 || candidate.Parameters.Length != stored.Count) continue;
            string? returned = candidate.ReturnType.Definition?.Name;
            if (returned == null || returned.StartsWith("IEnumerable", StringComparison.Ordinal) != (state == -2) ||
                (state == 0 && !returned.StartsWith("IEnumerator", StringComparison.Ordinal)))
                continue;
            bool all = true;
            foreach (ParamDef parameter in candidate.Parameters)
                all &= stored.TryGetValue(prefix + parameter.Name, out var kept) && kept.Field.Type.Key == parameter.Type.Key && parameter.Type is not ByRefSig;
            if (!all) continue;
            if (found != null) return null;
            found = candidate;
        }
        if (found == null || ReferenceEquals(found, here)) return null;
        // (What a subclass may replace: the statements pasted here are this method's, a call might run another's.)
        if (found.IsVirtual && (found.Flags & MethodDef.Final) == 0 && !owner.IsSealed) return null;
        // Its own statements create this class - or, where they were not recovered, no other method has the name.
        if (pipeline.CoreBody(found) is { } body)
        {
            bool creates = false;
            foreach (HBlock b in body.Blocks)
                foreach (HStmt s in b.Statements)
                    FinallyFolding.Visit(s, e => creates |= e is HNewObject made && ReferenceEquals(made.Constructor.DeclaringType, machine) ||
                                                 e is HTypeExpr { Op: HTypeOp.Allocate } raw && ReferenceEquals(raw.Target.Definition, machine));
            return creates ? found : null;
        }
        return namesakes == 1 ? found : null;
    }

    private static Dictionary<HVar, int> CountSets(HMethod method)
    {
        var sets = new Dictionary<HVar, int>();
        foreach (HBlock b in method.Blocks)
            foreach (HStmt s in b.Statements)
                if (s is HAssign { Target: HLocal { Variable: var v } })
                    sets[v] = sets.GetValueOrDefault(v) + 1;
        return sets;
    }

    /// <summary>
    /// Whether every mention of the variable, besides the statement that makes the object and the stores into
    /// it, hands it on whole: as an argument, as what is returned, or as what is stored somewhere.
    /// </summary>
    private static bool OnlyHandedOn(HMethod method, HVar made, HAssign creation, List<HStmt> site, int from, int to)
    {
        int mentions = 0, handed = 0;
        bool Is(HExpr? e) => e is HLocal l && ReferenceEquals(l.Variable, made);
        foreach (HBlock b in method.Blocks)
            for (int k = 0; k < b.Statements.Count; k++)
            {
                HStmt s = b.Statements[k];
                if (ReferenceEquals(s, creation) || (ReferenceEquals(b.Statements, site) && k >= from && k < to)) continue;
                if (s is HAssign { Target: HLocal { Variable: var again } } && ReferenceEquals(again, made)) return false;
                if (s is HReturn { Value: var returned } && Is(returned)) handed++;
                if (s is HAssign { Value: var value, Target: not HLocal } && Is(value)) handed++;
                FinallyFolding.Visit(s, e =>
                {
                    if (Is(e)) mentions++;
                    if (e is HCall call)
                        foreach (HExpr argument in call.Arguments)
                            if (Is(argument))
                                handed++;
                    if (e is HNewObject created)
                        foreach (HExpr argument in created.Arguments)
                            if (Is(argument))
                                handed++;
                });
            }
        return mentions == handed;
    }
}
