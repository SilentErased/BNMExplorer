using Rewind.Analysis.Hir;
using Rewind.Model;
using Rewind.Runtime;

namespace Rewind.Analysis.Recover;

/// <summary>
/// The machine moves a float through general registers and stack slots as plain bits. Where a fold puts such a
/// move together after the values were typed - a struct filled field by field from locals, a constant local folded
/// into its use - an integer of the float's size can end up assigned to a float place (or the other way round)
/// with nothing in between. As C# that would convert the number (0x3F000000 would become 1.06e9, not 0.5f); what
/// the machine did is copy the bits. Such an assignment is written with BitConverter (a constant as the float it
/// stands for). Numeric conversions are explicit in the recovered code (HConv), so a bare integer here is a move.
/// </summary>
internal static class FloatBitMoves
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_FLOAT_BIT_MOVES") != null;

    public static int Run(HMethod method, Il2CppModel model)
    {
        if (Disabled) return 0;
        TypeDef? converter = model.FindType("System.BitConverter");
        if (converter == null) return 0;
        MethodDef? Named(string name) => converter.Methods.FirstOrDefault(m => m.Name == name && m.IsStatic && m.Parameters.Length == 1);
        int fixedUp = 0;
        // The value a place of one kind is given from the other kind, moved by its bits; null when there is nothing to do.
        HExpr? Moved(TypeSig? target, HExpr value)
        {
            if (Element(target) is not { } to || Element(TypeOf(value)) is not { } from) return null;
            HExpr? moved = (to, from) switch
            {
                (Il2CppTypeEnum.R4, Il2CppTypeEnum.I4 or Il2CppTypeEnum.U4) => value is HConst { Value: int or uint } c
                    ? new HConst(BitConverter.Int32BitsToSingle(unchecked((int)Convert.ToInt64(c.Value))), target)
                    : Undo(value, "SingleToInt32Bits") ?? Call(Named("Int32BitsToSingle"), value, target!),
                (Il2CppTypeEnum.R8, Il2CppTypeEnum.I8 or Il2CppTypeEnum.U8) => value is HConst { Value: long or ulong } d
                    ? new HConst(BitConverter.Int64BitsToDouble(d.Value is long l ? l : unchecked((long)(ulong)d.Value!)), target)
                    : Undo(value, "DoubleToInt64Bits") ?? Call(Named("Int64BitsToDouble"), value, target!),
                (Il2CppTypeEnum.I4, Il2CppTypeEnum.R4) => Undo(value, "Int32BitsToSingle") ?? Call(Named("SingleToInt32Bits"), value, target!),
                (Il2CppTypeEnum.I8, Il2CppTypeEnum.R8) => Undo(value, "Int64BitsToDouble") ?? Call(Named("DoubleToInt64Bits"), value, target!),
                _ => null,
            };
            if (moved != null) fixedUp++;
            return moved;
        }
        foreach (HBlock block in method.Blocks)
            foreach (HStmt s in block.Statements)
            {
                if (s is HAssign assign && Moved(TypeOf(assign.Target), assign.Value) is { } moved) assign.Value = moved;
                // (So too what a call or a constructor is handed for a parameter of the other kind.)
                EnumeratorLoops.Rewrite(s, x =>
                {
                    (MethodDef? callee, HExpr[]? arguments) = x switch
                    {
                        HCall call => (call.Method, call.Arguments),
                        HNewObject made => (made.Constructor, made.Arguments),
                        _ => (null, null),
                    };
                    // A float compared with an integer, neither converted: the machine compares the bits (a value of one
                    // kind kept where the other is). The float side is read as its bits.
                    if (x is HCompare compare && Element(TypeOf(compare.Left)) is { } left && Element(TypeOf(compare.Right)) is { } right)
                    {
                        if (left is Il2CppTypeEnum.R4 && right is Il2CppTypeEnum.I4 or Il2CppTypeEnum.U4 && Moved(TypeOf(compare.Right), compare.Left) is { } l)
                            compare.Left = l;
                        else if (right is Il2CppTypeEnum.R4 && left is Il2CppTypeEnum.I4 or Il2CppTypeEnum.U4 && Moved(TypeOf(compare.Left), compare.Right) is { } r)
                            compare.Right = r;
                        else if (left is Il2CppTypeEnum.R8 && right is Il2CppTypeEnum.I8 or Il2CppTypeEnum.U8 && Moved(TypeOf(compare.Right), compare.Left) is { } l8)
                            compare.Left = l8;
                        else if (right is Il2CppTypeEnum.R8 && left is Il2CppTypeEnum.I8 or Il2CppTypeEnum.U8 && Moved(TypeOf(compare.Left), compare.Right) is { } r8)
                            compare.Right = r8;
                        return null;
                    }
                    if (callee == null || arguments == null || arguments.Length != callee.Parameters.Length) return null;
                    for (int i = 0; i < arguments.Length; i++)
                        if (Moved(callee.Parameters[i].Type, arguments[i]) is { } passed) arguments[i] = passed;
                    return null;
                });
            }
        return fixedUp;
    }

    /// <summary>The value a BitConverter call of the given name moves the bits of (the move back undoes it).</summary>
    private static HExpr? Undo(HExpr e, string name) => e is HCall { Method: { Name: var n, DeclaringType.Name: "BitConverter" }, Arguments: [var inner] } && n == name ? inner : null;

    private static HExpr? Call(MethodDef? method, HExpr argument, TypeSig type) =>
        method == null ? null : new HCall { Method = method, Arguments = [argument], Type = type };

    private static Il2CppTypeEnum? Element(TypeSig? type) => type is PrimitiveSig { Element: var e } ? e : null;

    private static TypeSig? TypeOf(HExpr e) => e switch
    {
        HLocal { Variable: var v } local => v.Type ?? local.Type,
        _ => e.Type,
    };
}
