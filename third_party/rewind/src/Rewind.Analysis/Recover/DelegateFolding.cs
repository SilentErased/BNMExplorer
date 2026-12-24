using Rewind.Analysis.Hir;
using Rewind.Model;
using Rewind.Runtime;

namespace Rewind.Analysis.Recover;

/// <summary>
/// Puts inlined delegate constructors back.
///
/// "new D(target, Method)" is compiled as an allocation followed by the delegate constructor IL2CPP generates,
/// which the C++ compiler pastes in place: it fills System.Delegate's private fields (the method, the target,
/// the code pointers). After the normalizer removed the part that picks the invoke stub (see
/// Normalizer.CollapseDelegateInits), what remains are stores to those fields right after the allocation; they
/// become the constructor call again. Code cannot write those fields itself, so leaving them would not be
/// valid either way.
/// </summary>
internal static class DelegateFolding
{
    public static void Run(HMethod method, ProgramAnalysis program)
    {
        foreach (HBlock block in method.Blocks)
            for (int i = block.Statements.Count - 1; i >= 0; i--)
                if (block.Statements[i] is HAssign { Target: HLocal target, Value: HTypeExpr { Op: HTypeOp.Allocate } allocation } &&
                    IsDelegate(allocation.Target))
                    TryFold(method, block, i, target, allocation.Target, program);
        // ConstructorFolding, which comes first, noted the raw allocation of each delegate it saw; what is no
        // longer allocated raw needs no note.
        method.Notes.RemoveAll(note => note.StartsWith("the constructor of ", StringComparison.Ordinal) &&
            note.EndsWith(" was inlined here; the object is allocated raw and its statements follow", StringComparison.Ordinal) &&
            !method.Blocks.Any(b => b.Statements.Any(s => s is HAssign { Value: HTypeExpr { Op: HTypeOp.Allocate } a } &&
                note == $"the constructor of {a.Target.ShortName} was inlined here; the object is allocated raw and its statements follow")));
        InlineClosureInstances(method);
        if (!NoPointerLocals) InlinePointerLocals(method);
        // Anything left writing those fields is a constructor that was not recognized.
        if (method.Method.DeclaringType.FullName is "System.Delegate" or "System.MulticastDelegate") return;
        foreach (HBlock block in method.Blocks)
            foreach (HStmt s in block.Statements)
                if (s is HAssign { Target: HField field } && IsDelegateField(field.Field))
                {
                    method.Problems.Add("inlined delegate constructor not folded back");
                    return;
                }
    }

    private static readonly bool NoClosureInstances = Environment.GetEnvironmentVariable("REWIND_NO_CLOSURE_INSTANCES") != null;

    /// <summary>
    /// A lambda that captures nothing is a method of a class the compiler made, called on the one object of
    /// that class it keeps ("&lt;&gt;c.&lt;&gt;9"). The machine code reads that object before it allocates the
    /// delegate, so it sat in a temporary of its own: "t = &lt;&gt;c.&lt;&gt;9; d = new D(t, method)". No source has
    /// such a statement (the class has no name that can be written). The object is the same whenever it is read
    /// - it is made once, when its class is first used - so it is read where the delegate is made.
    /// </summary>
    private static void InlineClosureInstances(HMethod method)
    {
        if (NoClosureInstances) return;
        foreach (HBlock block in method.Blocks)
            for (int i = 0; i < block.Statements.Count - 1; i++)
            {
                if (block.Statements[i] is not HAssign { Target: HLocal { Variable: var temp }, Value: HField { Object: null, Field: { Name: "<>9", IsStatic: true } } instance } ||
                    temp.AddressTaken) continue;
                int mentions = 0;
                foreach (HBlock b in method.Blocks)
                    foreach (HStmt s in b.Statements)
                        if (ConstructorFolding.Mentions(s, temp)) mentions++;
                if (mentions != 2) continue;
                for (int k = i + 1; k < block.Statements.Count && k <= i + 6; k++)
                {
                    if (!ConstructorFolding.Mentions(block.Statements[k], temp)) continue;
                    if (block.Statements[k] is HAssign { Value: HNewObject { Arguments: [HLocal { Variable: var given }, HMethodPointer] } made } &&
                        ReferenceEquals(given, temp) && made.Type != null && IsDelegate(made.Type))
                    {
                        made.Arguments[0] = instance;
                        block.Statements.RemoveAt(i);
                        method.Locals.Remove(temp);
                        i--;
                    }
                    break;
                }
            }
    }

    private static readonly bool NoPointerLocals = Environment.GetEnvironmentVariable("REWIND_NO_POINTER_LOCALS") != null;

    /// <summary>
    /// "p = &amp;M; d = new D(target, p)": the method's address kept in a variable first. C# has no way to write a
    /// method's address into a variable; "new D(target.M)" is what the C# decompiler writes only when the address
    /// is taken right where the delegate is made. Where a variable is set to methods' addresses and to nothing
    /// else, and every read of it is the method of a delegate made in the same block after the variable was set
    /// there (one variable may serve two ways, each with its own method), each read is the address it was set to,
    /// and the variable is not needed. (A virtual method's address is taken on an argument of the method, which
    /// keeps its value; the delegate must be made on that same argument.)
    /// </summary>
    private static void InlinePointerLocals(HMethod method)
    {
        static HMethodPointer? PointerOf(HExpr e) => e switch
        {
            HMethodPointer p => p,
            HConv { Operand: HMethodPointer p } => p,
            _ => null,
        };
        // The variables set to methods' addresses, and to nothing else.
        var candidates = new HashSet<HVar>();
        var unfit = new HashSet<HVar>();
        foreach (HBlock block in method.Blocks)
            foreach (HStmt s in block.Statements)
                if (s is HAssign { Target: HLocal { Variable: var v } } assign)
                {
                    if (PointerOf(assign.Value) != null && !v.AddressTaken) candidates.Add(v);
                    else unfit.Add(v);
                }
        candidates.ExceptWith(unfit);
        if (candidates.Count == 0) return;

        // Every read: the method of a delegate, with the address set earlier in the same block.
        var paired = new Dictionary<HNewObject, HMethodPointer>(ReferenceEqualityComparer.Instance);
        foreach (HBlock block in method.Blocks)
        {
            var last = new Dictionary<HVar, HMethodPointer>();
            foreach (HStmt s in block.Statements)
            {
                if (s is HAssign { Target: HLocal { Variable: var set } } setting && candidates.Contains(set))
                {
                    last[set] = PointerOf(setting.Value)!;
                    continue;
                }
                var reads = new Dictionary<HVar, int>();
                var asMethod = new Dictionary<HVar, int>();
                FinallyFolding.Visit(s, e =>
                {
                    if (e is HLocal { Variable: var v } && candidates.Contains(v)) reads[v] = reads.GetValueOrDefault(v) + 1;
                    if (e is HNewObject { Arguments: [var target, HLocal { Variable: var held }] } made && candidates.Contains(held) &&
                        last.TryGetValue(held, out HMethodPointer? p) && made.Type != null && IsDelegate(made.Type) &&
                        (p.VirtualOn == null || target is HArg { Index: var on } && on == p.VirtualOn.Index))
                    {
                        asMethod[held] = asMethod.GetValueOrDefault(held) + 1;
                        paired[made] = p;
                    }
                });
                foreach (var (v, n) in reads)
                    if (asMethod.GetValueOrDefault(v) != n) candidates.Remove(v);
            }
        }
        var done = new HashSet<HVar>(candidates.Where(v => paired.Keys.Any(made => made.Arguments[1] is HLocal { Variable: var held } && ReferenceEquals(held, v))));
        if (done.Count == 0) return;
        foreach (HBlock block in method.Blocks)
        {
            for (int i = block.Statements.Count - 1; i >= 0; i--)
            {
                HStmt s = block.Statements[i];
                if (s is HAssign { Target: HLocal { Variable: var set } } && done.Contains(set))
                {
                    block.Statements.RemoveAt(i);
                    continue;
                }
                EnumeratorLoops.Rewrite(s, e =>
                {
                    if (e is not HNewObject { Arguments: [_, HLocal { Variable: var held }] } made || !done.Contains(held) || !paired.TryGetValue(made, out HMethodPointer? p)) return null;
                    made.Arguments[1] = HirCopy.Of(p);
                    return made;
                });
            }
        }
        foreach (HVar v in done) method.Locals.Remove(v);
    }

    private static bool IsDelegate(TypeSig type)
    {
        TypeDef? definition = type.Definition;
        for (int depth = 0; definition != null && depth < 8; depth++)
        {
            if (definition.FullName is "System.MulticastDelegate" or "System.Delegate") return depth > 0;
            definition = definition.BaseType?.Definition;
        }
        return false;
    }

    private static bool IsDelegateField(FieldDef field) => field.DeclaringType.FullName is "System.Delegate" or "System.MulticastDelegate";

    private static void TryFold(HMethod method, HBlock block, int at, HLocal target, TypeSig type, ProgramAnalysis program)
    {
        List<HStmt> site = block.Statements;
        HVar created = target.Variable;
        HExpr? function = null, instance = null;
        var internalStores = new List<int>();
        int end = at + 1;
        for (; end < site.Count && end - at <= 24; end++)
        {
            HStmt s = site[end];
            if (s is HAssign { Target: HField { Object: HLocal owner } field } assign && ReferenceEquals(owner.Variable, created) && IsDelegateField(field.Field))
            {
                internalStores.Add(end);
                if (field.Field.Name == "method") function = assign.Value;
                else if (field.Field.Name == "m_target") instance = assign.Value;
                else if (ConstructorFolding.Mentions(assign.Value, created) && assign.Value is not HLocal) break;
                continue;
            }
            if (ConstructorFolding.Mentions(s, created) || s is HJump or HBranch or HSwitch or HReturn or HThrow) break;
        }
        if (function is not HMethodPointer pointer || internalStores.Count == 0) return;
        TypeSig objectType = program.Model.Sigs.Primitive(Il2CppTypeEnum.Object);
        instance ??= new HConst(null, objectType);

        // Every other mention of the delegate's private fields would be left dangling.
        foreach (HBlock b in method.Blocks)
            for (int k = 0; k < b.Statements.Count; k++)
            {
                if (ReferenceEquals(b, block) && internalStores.Contains(k)) continue;
                if (MentionsDelegateField(b.Statements[k], created)) return;
            }

        TypeDef definition = type.Definition!;
        MethodDef? constructor = definition.Methods.FirstOrDefault(m => m.Name == ".ctor" && !m.IsStatic && m.Parameters.Length == 2);
        if (constructor == null) return;
        var creation = new HAssign(target, new HNewObject
        {
            Constructor = constructor,
            DeclaringType = type is GenericInstSig ? type : null,
            Arguments = [instance, pointer],
            Type = type,
        })
        { Address = site[at].Address };
        for (int k = internalStores.Count - 1; k >= 0; k--) site.RemoveAt(internalStores[k]);
        site[at] = creation;
    }

    private static bool MentionsDelegateField(HStmt statement, HVar variable) => statement switch
    {
        HAssign a => MentionsDelegateField(a.Target, variable) || MentionsDelegateField(a.Value, variable),
        HEval e => MentionsDelegateField(e.Expression, variable),
        HReturn r => MentionsDelegateField(r.Value, variable),
        HThrow t => MentionsDelegateField(t.Exception, variable),
        HBranch b => MentionsDelegateField(b.Condition, variable),
        HSwitch s => MentionsDelegateField(s.Value, variable),
        _ => false,
    };

    private static bool MentionsDelegateField(HExpr? e, HVar variable) => e switch
    {
        null => false,
        HField { Object: HLocal owner } f when ReferenceEquals(owner.Variable, variable) && IsDelegateField(f.Field) => true,
        HField f => MentionsDelegateField(f.Object, variable),
        HElement el => MentionsDelegateField(el.Array, variable) || MentionsDelegateField(el.Index, variable),
        HArrayLength len => MentionsDelegateField(len.Array, variable),
        HAddressOf a => MentionsDelegateField(a.Target, variable),
        HDeref d => MentionsDelegateField(d.Pointer, variable),
        HUnary u => MentionsDelegateField(u.Operand, variable),
        HBinary b => MentionsDelegateField(b.Left, variable) || MentionsDelegateField(b.Right, variable),
        HCompare c => MentionsDelegateField(c.Left, variable) || MentionsDelegateField(c.Right, variable),
        HConv c => MentionsDelegateField(c.Operand, variable),
        HCall call => MentionsDelegateField(call.This, variable) || call.Arguments.Any(a => MentionsDelegateField(a, variable)),
        HNewObject n => n.Arguments.Any(a => MentionsDelegateField(a, variable)),
        HNewArray na => MentionsDelegateField(na.Length, variable),
        HTypeExpr t => MentionsDelegateField(t.Operand, variable),
        HSelect s => MentionsDelegateField(s.Condition, variable) || MentionsDelegateField(s.WhenTrue, variable) || MentionsDelegateField(s.WhenFalse, variable),
        HOpaque o => o.Operands.Any(a => MentionsDelegateField(a, variable)),
        _ => false,
    };
}
