using System.Reflection.Metadata;
using System.Reflection.Metadata.Ecma335;
using ICSharpCode.Decompiler.CSharp;
using ICSharpCode.Decompiler.CSharp.Syntax;
using ICSharpCode.Decompiler.Semantics;
using ICSharpCode.Decompiler.TypeSystem;

namespace Rewind.Output;

/// <summary>
/// Writes the field behind an automatic property as the property, where the C# decompiler left the field's name.
///
/// "public int Health { get; set; }" is a field the compiler names "&lt;Health&gt;k__BackingField" and two
/// accessors that read and write it. The C# decompiler writes the property that way again and leaves the field
/// out; wherever code names the field (the accessor pasted in where it was called), it writes the property there
/// too - but it finds the property by the name inside the field's name. Where the two names do not go together
/// (a program whose names were changed, each on its own), the field stays named in the code and is declared
/// nowhere. What pairs them without their names is the accessors' own code: the getter that returns the field
/// and nothing else. Such a field is written as its property here, as the decompiler does for the others.
///
/// (That is how the decompiler goes about it for C# before 14: it takes any such property for an automatic one
/// by its accessors' code and drops the field's declaration, then looks for uses by name. For C# 14, where an
/// accessor can say "field", it pairs both by name, keeps the declaration of a field it cannot pair, and there
/// is nothing to do here.)
/// </summary>
internal sealed class BackingFieldUses
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_BACKING_FIELD_USES") != null;
    private static readonly bool Debug = Environment.GetEnvironmentVariable("REWIND_BACKING_FIELD_DEBUG") != null;

    /// <summary>The property of each backing field looked at so far (by the field's definition); null: none found.</summary>
    private readonly Dictionary<IField, IProperty?> _owners = [];

    /// <summary>How many names were written as their property.</summary>
    public int Apply(AstNode tree)
    {
        if (Disabled) return 0;
        int written = 0;
        foreach (Identifier identifier in tree.Descendants.OfType<Identifier>().ToList())
        {
            if (!IsBackingFieldName(identifier.Name)) continue;
            if (identifier.Parent is not (MemberReferenceExpression or IdentifierExpression) || identifier.Parent is not { } use) continue;
            if (use.Annotation<MemberResolveResult>() is not { Member: IField field } resolved) continue;
            if (OwnerOf(field) is not { } property) continue;
            // (Inside the property's own accessors the field is the field: the property there would be the accessor calling itself.)
            if (identifier.Ancestors.Any(a => a is Accessor && a.Parent?.GetSymbol() is IProperty own && Same(own, property))) continue;
            use.RemoveAnnotations<MemberResolveResult>();
            use.AddAnnotation(new MemberResolveResult(resolved.TargetResult, property));
            identifier.ReplaceWith(Identifier.Create(property.Name));
            // "((Base)this).field": the cast was there to reach a private field of the base class. The property is
            // reached as "base.Property" - the base class's own accessor, which is what reading its field was (and
            // a protected one cannot be named through a cast).
            if (use is MemberReferenceExpression { Target: var target } access)
            {
                Expression inner = target;
                while (inner is ParenthesizedExpression parenthesized) inner = parenthesized.Expression;
                if (inner is CastExpression { Expression: ThisReferenceExpression } && !property.IsStatic)
                    access.Target = new BaseReferenceExpression();
            }
            written++;
        }
        return written;
    }

    /// <summary>"&lt;anything&gt;k__BackingField": what the C# compiler names the field of an automatic property.</summary>
    private static bool IsBackingFieldName(string name) =>
        name.Length > 17 && name[0] == '<' && name.EndsWith(">k__BackingField", StringComparison.Ordinal);

    private static bool Same(IProperty a, IProperty b) =>
        a.MemberDefinition.MetadataToken == b.MemberDefinition.MetadataToken && ReferenceEquals(a.MemberDefinition.ParentModule, b.MemberDefinition.ParentModule);

    private IProperty? OwnerOf(IField field)
    {
        if (field.MemberDefinition is not IField definition) return null;
        lock (_owners)
        {
            if (_owners.TryGetValue(definition, out IProperty? known)) return known;
            return _owners[definition] = Find(definition);
        }
    }

    /// <summary>
    /// The property of the field's own type whose getter returns the field and does nothing else, and whose
    /// setter - if it has one - stores into it and does nothing else: what the decompiler writes "{ get; set; }"
    /// for. Null when there is none, or more than one.
    /// </summary>
    private static IProperty? Find(IField field)
    {
        if (field.DeclaringTypeDefinition is not { } type || field.ParentModule is not MetadataModule module) return null;
        if (field.MetadataToken.IsNil || !field.GetAttributes().Any(a => a.AttributeType.FullName == "System.Runtime.CompilerServices.CompilerGeneratedAttribute")) return null;
        MetadataReader reader = module.MetadataFile.Metadata;
        IProperty? found = null;
        foreach (IProperty property in type.Properties)
        {
            if (property.IsIndexer || property.Getter is not { } getter) continue;
            if (!Touches(module, reader, getter, field, store: false))
            {
                if (Debug && property.Name.Length != 0 && field.Name.Contains(property.Name, StringComparison.Ordinal))
                    Console.Error.WriteLine($"backing field {type.FullName}.{field.Name}: getter of {property.Name} is {Convert.ToHexString(Code(module, reader, getter) ?? [])}");
                continue;
            }
            if (property.Setter is { } setter && !Touches(module, reader, setter, field, store: true)) continue;
            // (More than one property over the same field - a class's own and the one it has for an interface: the
            // decompiler writes each as automatic. The one that can also be written stands for the field; else
            // the first.)
            if (found == null || (found.Setter == null && property.Setter != null)) found = property;
        }
        return found;
    }

    private static byte[]? Code(MetadataModule module, MetadataReader reader, IMethod method)
    {
        if (method.MetadataToken.IsNil || method.MetadataToken.Kind != HandleKind.MethodDefinition) return null;
        MethodDefinition definition = reader.GetMethodDefinition((MethodDefinitionHandle)method.MetadataToken);
        if (definition.RelativeVirtualAddress == 0) return null;
        try
        {
            return module.MetadataFile.GetMethodBody(definition.RelativeVirtualAddress).GetILBytes();
        }
        catch (BadImageFormatException)
        {
            return null;
        }
    }

    /// <summary>
    /// Whether the accessor's code is exactly "return field" (store false: ldarg.0 ldfld ret, or ldsfld ret) or
    /// "field = value" (store true: ldarg.0 ldarg.1 stfld ret, or ldarg.0 stsfld ret).
    /// </summary>
    private static bool Touches(MetadataModule module, MetadataReader reader, IMethod accessor, IField field, bool store) =>
        Code(module, reader, accessor) is { } il && Matches(il, field, reader, store, accessor.IsStatic);

    private static bool Matches(byte[] code, IField field, MetadataReader reader, bool store, bool isStatic)
    {
        // (The nops a body may start with are no part of what it does.)
        int start = 0;
        while (start < code.Length && code[start] == 0x00) start++;
        byte[] il = code[start..];
        byte[] before = (store, isStatic) switch
        {
            (false, false) => [0x02, 0x7B],
            (false, true) => [0x7E],
            (true, false) => [0x02, 0x03, 0x7D],
            (true, true) => [0x02, 0x80],
        };
        // ... then "ret" - for a getter also by way of the method's first local ("stloc.0; ldloc.0; ret", as a
        // value that came back in a floating-point register is written).
        bool plain = il.Length == before.Length + 5 && il[^1] == 0x2A;
        bool kept = !store && il.Length == before.Length + 7 && il[^3] == 0x0A && il[^2] == 0x06 && il[^1] == 0x2A;
        if (!plain && !kept) return false;
        for (int i = 0; i < before.Length; i++)
            if (il[i] != before[i])
                return false;
        int token = BitConverter.ToInt32(il, before.Length);
        EntityHandle handle = MetadataTokens.EntityHandle(token);
        if (handle.Kind == HandleKind.FieldDefinition) return handle == field.MetadataToken;
        // The field of a generic class, named through the class's own instantiation.
        if (handle.Kind != HandleKind.MemberReference) return false;
        MemberReference reference = reader.GetMemberReference((MemberReferenceHandle)handle);
        if (reference.GetKind() != MemberReferenceKind.Field || reader.GetString(reference.Name) != field.Name) return false;
        if (reference.Parent.Kind != HandleKind.TypeSpecification) return false;
        BlobReader spec = reader.GetBlobReader(reader.GetTypeSpecification((TypeSpecificationHandle)reference.Parent).Signature);
        // genericinst (0x15), class or valuetype (0x12, 0x11), the type itself as a coded token
        if (spec.ReadByte() != 0x15) return false;
        byte kind = spec.ReadByte();
        if (kind is not (0x12 or 0x11)) return false;
        EntityHandle generic = spec.ReadTypeHandle();
        return field.DeclaringTypeDefinition is { } type && generic == type.MetadataToken;
    }
}
