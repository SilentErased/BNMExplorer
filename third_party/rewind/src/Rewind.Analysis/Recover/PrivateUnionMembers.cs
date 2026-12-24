using Rewind.Analysis.Hir;
using Rewind.Model;

namespace Rewind.Analysis.Recover;

/// <summary>
/// A member of a struct that lies over other members of it, which code outside the struct cannot name, read or
/// written as the number it is. Color32 keeps "int rgba" (private) over its bytes r, g, b and a (public); the
/// compiler reads and writes a Color32 as that one number, and what it reads back is "c.rgba" - which reads
/// right and does not compile anywhere but in Color32. Where the member's bytes are exactly members the code can
/// name, side by side, the read is those put together ("r | g &lt;&lt; 8 | b &lt;&lt; 16 | a &lt;&lt; 24") and the
/// write sets each of them from its bytes of the value.
/// </summary>
internal static class PrivateUnionMembers
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_PRIVATE_UNION_MEMBERS") != null;

    public static void Run(HMethod method, ProgramAnalysis program)
    {
        if (Disabled) return;
        var parts = new Dictionary<FieldDef, List<FieldSlot>?>();
        List<FieldSlot>? PartsOf(FieldDef field) =>
            parts.TryGetValue(field, out List<FieldSlot>? known) ? known : parts[field] = Find(field, method.Method, program);

        foreach (HBlock block in method.Blocks)
        {
            List<HStmt> s = block.Statements;
            for (int i = 0; i < s.Count; i++)
            {
                // A write: each part set from its bytes of the value (the value once, in a variable, where it is
                // more than a name or a constant).
                if (s[i] is HAssign { Target: HField { Object: { } owner, Field: var written } target, Value: var value } assign &&
                    PartsOf(written) is { } writtenParts && Simple(owner))
                {
                    var replacement = new List<HStmt>();
                    HExpr whole = value;
                    if (value is not (HLocal or HConst or HArg))
                    {
                        HVar held = method.NewLocal(target.Type ?? written.Type, "u");
                        replacement.Add(new HAssign(new HLocal(held) { Type = held.Type }, value) { Address = assign.Address });
                        whole = new HLocal(held) { Type = held.Type };
                    }
                    int start = Slot(program, owner.Type!, written)!.Value.Offset;
                    foreach (FieldSlot part in writtenParts)
                    {
                        int shift = (part.Offset - start) * 8;
                        HExpr bits = shift == 0 ? whole : new HBinary(HBinaryOp.ShrUn, whole, new HConst(shift, Int(program))) { Type = whole.Type };
                        replacement.Add(new HAssign(new HField { Object = owner, Field = part.Field, DeclaringType = target.DeclaringType, Type = part.Type },
                            new HConv(Narrow(part.Size), bits) { Type = part.Type }) { Address = assign.Address });
                    }
                    s.RemoveAt(i);
                    s.InsertRange(i, replacement);
                    i += replacement.Count - 1;
                    continue;
                }
                // Reads: the parts put together. (Not where the member's address is taken: that stays.)
                EnumeratorLoops.Rewrite(s[i], e =>
                {
                    if (e is HAddressOf { Target: HField { Field: var taken } } && PartsOf(taken) != null) return e;
                    if (e is not HField { Object: { } owner2, Field: var read } field || PartsOf(read) is not { } readParts || !Simple(owner2)) return null;
                    int start2 = Slot(program, owner2.Type!, read)!.Value.Offset;
                    HExpr? combined = null;
                    bool wide64 = Size(read.Type) == 8;
                    TypeSig wide = UnsignedType(program, wide64 ? 8 : 4);
                    foreach (FieldSlot part in readParts)
                    {
                        HExpr partValue = new HField { Object = owner2, Field = part.Field, DeclaringType = field.DeclaringType, Type = part.Type };
                        // (Its bytes as they are: unsigned, then widened.)
                        HExpr bits = new HConv(wide64 ? HConvKind.U8 : HConvKind.U4,
                            new HConv(Unsigned(part.Size), partValue) { Type = UnsignedType(program, part.Size) }) { Type = wide };
                        int shift = (part.Offset - start2) * 8;
                        if (shift != 0) bits = new HBinary(HBinaryOp.Shl, bits, new HConst(shift, Int(program))) { Type = wide };
                        combined = combined == null ? bits : new HBinary(HBinaryOp.Or, combined, bits) { Type = wide };
                    }
                    return new HConv(Narrow(Size(read.Type)), combined!) { Type = read.Type };
                });
            }
        }
    }

    /// <summary>A place that can be named twice for the same value: a variable, an argument, a field of one.</summary>
    private static bool Simple(HExpr e) => e switch
    {
        HLocal or HArg => true,
        HField { Object: { } o } => Simple(o),
        HField { Object: null } => true,
        _ => false,
    };

    /// <summary>
    /// The members the bytes of a member lie in, where it is a number the method cannot name, laid exactly over
    /// numbers side by side that it can. Null otherwise.
    /// </summary>
    private static List<FieldSlot>? Find(FieldDef field, MethodDef from, ProgramAnalysis program)
    {
        TypeDef owner = field.DeclaringType;
        if (field.IsStatic || !owner.IsValueType || owner.GenericParameters.Length != 0 || Accessible(field, from)) return null;
        if (Size(field.Type) is not (2 or 4 or 8)) return null;
        TypeLayout layout = program.Layouts.Of(owner.Sig);
        if (!layout.Known || Slot(program, owner.Sig, field) is not { } member) return null;
        var parts = layout.Fields
            .Where(f => !ReferenceEquals(f.Field, field) && f.Offset >= member.Offset && f.Offset + f.Size <= member.Offset + member.Size)
            .OrderBy(f => f.Offset).ToList();
        int at = member.Offset;
        foreach (FieldSlot part in parts)
        {
            if (part.Offset != at || Size(part.Type) is not (1 or 2 or 4) || part.Size != Size(part.Type) || !Accessible(part.Field, from)) return null;
            at += part.Size;
        }
        return at == member.Offset + member.Size && parts.Count > 1 ? parts : null;
    }

    private static bool Accessible(FieldDef field, MethodDef from)
    {
        TypeDef owner = field.DeclaringType;
        for (TypeDef? t = from.DeclaringType; t != null; t = t.DeclaringType)
            if (ReferenceEquals(t, owner))
                return true;
        bool sameAssembly = ReferenceEquals(owner.Assembly, from.DeclaringType.Assembly);
        return (field.Attrs & FieldDef.AccessMask) switch
        {
            6 => true,                 // public
            3 or 5 => sameAssembly,    // internal, protected internal
            _ => false,                // private, protected (a struct has no subclasses), private protected
        };
    }

    private static FieldSlot? Slot(ProgramAnalysis program, TypeSig type, FieldDef field)
    {
        foreach (FieldSlot slot in program.Layouts.Of(type).Fields)
            if (ReferenceEquals(slot.Field, field))
                return slot;
        return null;
    }

    /// <summary>The size of a whole-number type (bool counted as a byte); 0 for anything else.</summary>
    private static int Size(TypeSig type) => type is PrimitiveSig p
        ? p.Element switch
        {
            Rewind.Runtime.Il2CppTypeEnum.I1 or Rewind.Runtime.Il2CppTypeEnum.U1 => 1,
            Rewind.Runtime.Il2CppTypeEnum.I2 or Rewind.Runtime.Il2CppTypeEnum.U2 or Rewind.Runtime.Il2CppTypeEnum.Char => 2,
            Rewind.Runtime.Il2CppTypeEnum.I4 or Rewind.Runtime.Il2CppTypeEnum.U4 => 4,
            Rewind.Runtime.Il2CppTypeEnum.I8 or Rewind.Runtime.Il2CppTypeEnum.U8 => 8,
            _ => 0,
        }
        : 0;

    private static HConvKind Narrow(int size) => size switch { 1 => HConvKind.U1, 2 => HConvKind.U2, 4 => HConvKind.I4, _ => HConvKind.I8 };
    private static HConvKind Unsigned(int size) => size switch { 1 => HConvKind.U1, 2 => HConvKind.U2, 4 => HConvKind.U4, _ => HConvKind.U8 };

    private static TypeSig UnsignedType(ProgramAnalysis program, int size) => program.Model.Sigs.Primitive(size switch
    {
        1 => Rewind.Runtime.Il2CppTypeEnum.U1,
        2 => Rewind.Runtime.Il2CppTypeEnum.U2,
        4 => Rewind.Runtime.Il2CppTypeEnum.U4,
        _ => Rewind.Runtime.Il2CppTypeEnum.U8,
    });

    private static TypeSig Int(ProgramAnalysis program) => program.Model.Sigs.Primitive(Rewind.Runtime.Il2CppTypeEnum.I4);
}
