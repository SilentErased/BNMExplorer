using ICSharpCode.Decompiler.CSharp;
using ICSharpCode.Decompiler.CSharp.Syntax;
using ICSharpCode.Decompiler.IL;
using ICSharpCode.Decompiler.Semantics;
using ICSharpCode.Decompiler.TypeSystem;

namespace Rewind.Output;

/// <summary>
/// Puts the initializers of fields and automatic properties back on their declarations where the C# decompiler
/// left them in the constructor.
///
/// "public float Volume { get; set; } = 10f;" is compiled as a store into the property's storage at the start
/// of every constructor, before the base class's constructor runs. The decompiler moves such stores back to the
/// declarations - one after the other, and stops at the first it cannot place. The storage of an automatic
/// property it places by the name inside the storage's name; where the names do not go together (a program
/// whose names were changed), that store stays, every one after it stays, and the constructor is written as
/// "Volume = 10f; base..ctor();": a call of the base constructor that is not the first thing is nothing C# has.
///
/// Here the stores a constructor has before that call go to the declarations: of an automatic property of the
/// class, or of a field of it, that has no initializer yet, given something that names no parameter, no local
/// and not the object itself - and only where every constructor that calls the base class's has the very same
/// stores there, as it does when they were initializers. What is left of the explicit call is then the first
/// statement, and is written as ": base(...)" again (or not at all, without arguments).
/// </summary>
internal static class ConstructorInitializers
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_CONSTRUCTOR_INITIALIZERS") != null;

    /// <summary>How many initializers went back to their declarations.</summary>
    public static int Apply(AstNode tree)
    {
        if (Disabled) return 0;
        int moved = 0;
        foreach (TypeDeclaration type in tree.Descendants.OfType<TypeDeclaration>().ToList())
            moved += ApplyTo(type);
        return moved;
    }

    /// <summary>The statement "base..ctor(args)" or "this..ctor(args)" as the decompiler writes one that is not first.</summary>
    private static InvocationExpression? ExplicitCall(Statement statement, out bool toBase)
    {
        toBase = false;
        if (statement is not ExpressionStatement { Expression: InvocationExpression { Target: MemberReferenceExpression { MemberName: ".ctor", Target: var on } } call }) return null;
        if (on is BaseReferenceExpression) toBase = true;
        else if (on is not ThisReferenceExpression) return null;
        return call;
    }

    private static int ApplyTo(TypeDeclaration type)
    {
        if (type.ClassType is not (ClassType.Class or ClassType.Struct)) return 0;
        var constructors = type.Members.OfType<ConstructorDeclaration>().Where(c => !c.HasModifier(Modifiers.Static) && c.Body != null).ToList();
        if (constructors.Count == 0) return 0;

        // The constructors that run the initializers: all but those that go on to another constructor of the class.
        var running = new List<(ConstructorDeclaration Constructor, int CallAt)>();
        foreach (ConstructorDeclaration c in constructors)
        {
            if (c.Initializer is { ConstructorInitializerType: ConstructorInitializerType.This }) continue;
            int at = -1;
            bool chained = false;
            Statement[] statements = c.Body.Statements.ToArray();
            for (int i = 0; i < statements.Length && at < 0; i++)
                if (ExplicitCall(statements[i], out bool toBase) != null)
                {
                    at = i;
                    chained = !toBase;
                }
            if (chained) continue;
            // (Temporaries the compiler made for an initializer's value: put back into it first.)
            if (at > 0 && !NoInitializerLocals && InlineLocals(c, at) is var inlined and > 0) at -= inlined;
            running.Add((c, at));
        }
        // Stores stand before an explicit call only; where one constructor has none, nothing was an initializer.
        if (running.Count == 0 || running.Any(r => r.CallAt <= 0)) return 0;
        // The stores each of them starts with, word for word the same, each to a declaration of this class that can
        // take it: as far as that goes (the decompiler too moves them one after the other, and stops at the first
        // it cannot place).
        int most = running.Min(r => r.CallAt);
        Statement[] first = running[0].Constructor.Body.Statements.Take(most).ToArray();
        var targets = new List<(EntityDeclaration Declaration, VariableInitializer? Variable)>();
        var taken = new HashSet<AstNode>();
        int leading = 0;
        for (; leading < first.Length; leading++)
        {
            Statement statement = first[leading];
            string text = statement.ToString();
            int at = leading;
            if (running.Skip(1).Any(r => r.Constructor.Body.Statements.ElementAt(at).ToString() != text)) break;
            if (statement is not ExpressionStatement { Expression: AssignmentExpression { Operator: AssignmentOperatorType.Assign, Left: var left, Right: var right } }) break;
            if (left is MemberReferenceExpression { Target: not ThisReferenceExpression }) break;
            if (left is not (IdentifierExpression or MemberReferenceExpression)) break;
            if (left.Annotation<MemberResolveResult>() is not { Member: { IsStatic: false } member }) break;
            if (!Plain(right)) break;
            (EntityDeclaration Declaration, VariableInitializer? Variable)? place = null;
            foreach (EntityDeclaration declared in type.Members)
            {
                if (declared is PropertyDeclaration { Getter.Body: null, Initializer: null } property && (property.Setter == null || property.Setter.Body == null) &&
                    property.GetSymbol() is IProperty symbol && member is IProperty && symbol.MemberDefinition.MetadataToken == member.MemberDefinition.MetadataToken)
                    place = (property, null);
                else if (declared is FieldDeclaration field && member is IField)
                    foreach (VariableInitializer variable in field.Variables)
                        if (variable.Initializer == null && (variable.GetSymbol() ?? (field.Variables.Count == 1 ? field.GetSymbol() : null)) is IField stored &&
                            stored.MemberDefinition.MetadataToken == member.MemberDefinition.MetadataToken)
                            place = (field, variable);
                if (place != null) break;
            }
            if (place == null || !taken.Add((AstNode?)place.Value.Variable ?? place.Value.Declaration)) break;
            targets.Add(place.Value);
        }
        if (leading == 0) return 0;
        first = first[..leading];

        // Moved: the first constructor's go to the declarations, the others' go away.
        for (int i = 0; i < first.Length; i++)
        {
            Expression value = ((AssignmentExpression)((ExpressionStatement)first[i]).Expression).Right;
            value.Remove();
            if (targets[i].Variable is { } variable) variable.Initializer = value;
            else ((PropertyDeclaration)targets[i].Declaration).Initializer = value;
        }
        foreach (var (constructor, _) in running)
            foreach (Statement statement in constructor.Body.Statements.Take(leading).ToArray())
                statement.Remove();

        // The explicit call, now first: the constructor's initializer.
        foreach (ConstructorDeclaration constructor in constructors)
        {
            if (constructor.Body.Statements.FirstOrDefault() is not { } head || ExplicitCall(head, out bool toBase) is not { } call) continue;
            if (constructor.Initializer != null) continue;
            if (toBase && call.Arguments.Count == 0)
            {
                head.Remove();
                continue;
            }
            var initializer = new ConstructorInitializer { ConstructorInitializerType = toBase ? ConstructorInitializerType.Base : ConstructorInitializerType.This };
            foreach (Expression argument in call.Arguments.ToArray())
            {
                argument.Remove();
                initializer.Arguments.Add(argument);
            }
            initializer.CopyAnnotationsFrom(call);
            constructor.Initializer = initializer;
            head.Remove();
        }
        return first.Length;
    }

    private static readonly bool NoInitializerLocals = Environment.GetEnvironmentVariable("REWIND_NO_INITIALIZER_LOCALS") != null;

    /// <summary>
    /// "float x = Vector3.up.x; ...; field = new Vector3(0f - x, ...)": the compiler computed part of an
    /// initializer into a temporary first, and an initializer cannot name a local. A local declared before the
    /// explicit constructor call, with a value that could be an initializer, of exactly its own type, and read
    /// once in all the constructor - in a store before the call - is that value, put where it is read. The order
    /// things are evaluated in stays as it was: what stands between the declaration and the read gives constants
    /// only (nothing there can see or change what the value reads), and the locals put into one statement are
    /// read there in the order they were declared. Returns how many statements went.
    /// </summary>
    private static int InlineLocals(ConstructorDeclaration constructor, int callAt)
    {
        Statement[] statements = constructor.Body.Statements.ToArray();
        int removed = 0;
        // Declarations, nearest the call first: a later one may be read by nothing but stores, an earlier one by a later declaration.
        for (int i = callAt - 1; i >= 0; i--)
        {
            if (statements[i] is not VariableDeclarationStatement { Variables.Count: 1 } declaration || declaration.Variables.Single() is not { Initializer: { } value } variable) continue;
            if (!Plain(value)) continue;
            IType? declared = (variable.Annotation<ILVariable>() ?? (variable.GetResolveResult() as ILVariableResolveResult)?.Variable)?.Type
                              ?? declaration.Type.GetResolveResult()?.Type;
            IType? given = value.GetResolveResult()?.Type;
            if (declared == null || given == null || declared.Kind == TypeKind.Unknown || !declared.Equals(given)) continue;
            string name = variable.Name;
            var reads = constructor.Body.Descendants.OfType<IdentifierExpression>().Where(id => id.Identifier == name).ToList();
            if (reads.Count != 1) continue;
            IdentifierExpression read = reads[0];
            // The statement the read is in: a store before the call, after the declaration.
            Statement? at = read.Ancestors.OfType<Statement>().FirstOrDefault(s => s.Parent == constructor.Body);
            int use = at == null ? -1 : Array.IndexOf(statements, at);
            if (use <= i || use >= callAt || at is not ExpressionStatement { Expression: AssignmentExpression }) continue;
            // Between them: constants only, or declarations put back already (gone from the body).
            bool inert = true;
            for (int k = i + 1; k < use && inert; k++)
            {
                if (statements[k].Parent == null) continue;
                inert = statements[k] is ExpressionStatement { Expression: AssignmentExpression { Operator: AssignmentOperatorType.Assign, Right: var constant } } && Constant(constant);
            }
            if (!inert) continue;
            // In the statement itself: no local declared before this one read ahead of it (it would now come after).
            // In the statement itself: nothing evaluated before the read that could have an effect (a call, an
            // object made, a member read - or a value put back before, which was computed after this one).
            bool ordered = true;
            var enclosing = new HashSet<AstNode>(read.Ancestors);
            foreach (AstNode node in at.Descendants)
            {
                if (node == read) break;
                if (node is not Expression || enclosing.Contains(node)) continue;
                if (node is IdentifierExpression or PrimitiveExpression or BinaryOperatorExpression or UnaryOperatorExpression or ParenthesizedExpression
                    or CastExpression or TypeReferenceExpression) continue;
                ordered = false;
                break;
            }
            if (!ordered) continue;
            value.Remove();
            read.ReplaceWith(value is PrimitiveExpression or IdentifierExpression or MemberReferenceExpression or InvocationExpression or ObjectCreateExpression
                or ParenthesizedExpression or TypeOfExpression or DefaultValueExpression ? value : new ParenthesizedExpression(value));
            declaration.Remove();
            removed++;
        }
        return removed;
    }

    /// <summary>A value that is the same whenever it is computed and reads nothing: a literal, default, typeof, or a struct made of those.</summary>
    private static bool Constant(Expression value) => value switch
    {
        PrimitiveExpression or NullReferenceExpression or DefaultValueExpression or TypeOfExpression => true,
        UnaryOperatorExpression { Operator: UnaryOperatorType.Minus or UnaryOperatorType.Plus or UnaryOperatorType.Not or UnaryOperatorType.BitNot } u => Constant(u.Expression),
        CastExpression c => Constant(c.Expression),
        ParenthesizedExpression p => Constant(p.Expression),
        BinaryOperatorExpression b => Constant(b.Left) && Constant(b.Right),
        ObjectCreateExpression o when o.Initializer == null && o.GetResolveResult()?.Type is { IsReferenceType: false } && o.Arguments.All(Constant) => true,
        MemberReferenceExpression m when m.GetResolveResult() is MemberResolveResult { Member: IField { IsConst: true } } => true,
        _ => false,
    };

    /// <summary>What an initializer can be: nothing in it names a parameter, a local or the object being made.</summary>
    private static bool Plain(Expression value)
    {
        foreach (AstNode node in value.DescendantsAndSelf)
        {
            if (node is ThisReferenceExpression or BaseReferenceExpression) return false;
            if (node is IdentifierExpression identifier)
            {
                ResolveResult? named = identifier.GetResolveResult();
                if (named is ILVariableResolveResult) return false;
                if (named is MemberResolveResult { Member.IsStatic: false }) return false;
                if (identifier.Annotation<ILVariable>() != null) return false;
            }
        }
        return true;
    }
}
