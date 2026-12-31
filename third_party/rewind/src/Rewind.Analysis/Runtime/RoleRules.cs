using Rewind.Binary;
using Rewind.Model;

namespace Rewind.Analysis.Runtime;

/// <summary>
/// Names runtime functions without a signature library: by the names the binary exports, and by the part each
/// function plays in the game's compiled methods (RoleCensus).
///
/// A signature library knows a runtime function by its machine code, which is one Unity version's, one compiler's
/// and one build configuration's. Two things about a runtime function are the same in every build:
///
/// - The runtime's public API is exported by name, because the engine loads it by name. Where an exported function
///   is the very function the game's code calls (or only jumps to it), that function has the export's meaning:
///   il2cpp_value_box is what boxes, il2cpp_runtime_class_init is what runs a static constructor.
/// - The generated code uses each function one way. What raises an exception never comes back and is handed an
///   object made just before; the slow class initializer is called only behind a test of a flag read from the class
///   it is handed, and what it returns is used; a failed cast calls a function that never comes back with the
///   object and a class.
///
/// A rule names a function only when the function clearly plays that part (most of its calls show the traits, there
/// are enough of them) and no other function comes near. What no rule names stays without a name, and a method
/// that calls it keeps its marked gap: a wrong name would be code that is silently wrong.
/// </summary>
public static class RoleRules
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_ROLE_RULES") != null;
    private static readonly bool NoExports = Environment.GetEnvironmentVariable("REWIND_NO_EXPORT_ANCHORS") != null;
    private static readonly bool Debug = Environment.GetEnvironmentVariable("REWIND_ROLES_DEBUG") != null;

    /// <summary>An exported function that is (or jumps straight to) the function generated code calls for this.</summary>
    private static readonly (string Export, HelperKind Kind, int IntArgs, bool Returns, string Name)[] Exported =
    [
        ("il2cpp_runtime_class_init", HelperKind.ClassInit, 1, false, "il2cpp_codegen_runtime_class_init"),
        ("il2cpp_value_box", HelperKind.Box, 2, true, "Box"),
        ("il2cpp_object_unbox", HelperKind.Unbox, 1, true, "Unbox_internal"),
        ("il2cpp_class_is_assignable_from", HelperKind.IsAssignableFrom, 2, true, "class_is_assignable_from"),
        ("il2cpp_class_get_static_field_data", HelperKind.StaticFieldsFor, 1, true, "il2cpp_codegen_static_fields_for"),
        ("il2cpp_type_get_object", HelperKind.TypeGetObject, 1, true, "il2cpp_codegen_type_get_object"),
    ];

    /// <summary>The same, looked at only where the function's use named nothing (generated code mostly calls a function of its own that calls this one).</summary>
    private static readonly (string Export, HelperKind Kind, int IntArgs, bool Returns, string Name)[] ExportedLate =
    [
        ("il2cpp_array_new_specific", HelperKind.SzArrayNew, 2, true, "SZArrayNew"),
    ];

    /// <summary>What makes an exception of a class refers to the class's name; the name tells which of them a function is.</summary>
    private static readonly (string Text, HelperKind Kind, int IntArgs)[] ExceptionMakers =
    [
        ("ArrayTypeMismatchException", HelperKind.GetArrayTypeMismatchException, 0),
        ("OverflowException", HelperKind.GetOverflowException, 0),
        ("IndexOutOfRangeException", HelperKind.GetIndexOutOfRangeException, 0),
        ("InvalidCastException", HelperKind.GetInvalidCastException, 1),
        ("NotSupportedException", HelperKind.GetNotSupportedException, 1),
        ("InvalidOperationException", HelperKind.GetInvalidOperationException, 1),
        ("ArgumentException", HelperKind.GetArgumentException, 2),
        ("MissingMethodException", HelperKind.GetMissingMethodException, 1),
    ];

    internal static bool array_exception_factory(FunctionCode body) =>
        body.Instructions is > 0 and <= 16 && body.Names.Contains("System") && body.Names.Contains("ArrayTypeMismatchException") &&
        !body.Names.Any(name => name != "ArrayTypeMismatchException" && name.EndsWith("Exception", StringComparison.Ordinal));

    private const int MinimumSites = 40;
    /// <summary>A method's record ends before this offset; a class's flags stand after it (the class record's tables come first).</summary>
    private const int MethodRecordEnd = 0x60, ClassFlagsFrom = 0x80;
    private const int Margin = 4;

    public static string? Identify(Il2CppModel model, ModelCodeContext context, CodeIndex code, RuntimeHelpers helpers, Action<string, int, int>? progress = null)
    {
        if (Disabled || model.Image.Arch is not (CpuArch.X64 or CpuArch.Arm64) || model.Image.PointerSize != 8) return null;
        var found = new List<string>();

        // 1. Exported names.
        if (!NoExports)
        {
            var byExport = new List<string>();
            foreach (var (export, kind, args, returns, name) in Exported)
            {
                if (!model.Image.Exports.TryGetValue(export, out ulong exported)) continue;
                ulong address = code.ThunkTarget(exported);
                if (address == 0) address = exported;
                if (context.IsManaged(address) || helpers.At(address) != null) continue;
                if (helpers.ByAddress.Values.Any(i => i.Kind == kind)) continue;
                helpers.Add(address, new HelperInfo(kind, args, false, returns, name + " (exported as " + export + ")"));
                byExport.Add(kind.ToString());
            }
            if (byExport.Count != 0) found.Add("by exported names: " + string.Join(", ", byExport));
        }

        // (Nothing left to name: the methods need not be read.)
        HelperKind[] named = [HelperKind.ClassInitSlow, HelperKind.ClassInit, HelperKind.Throw, HelperKind.ThrowInvalidCast, HelperKind.RaiseProfileException, HelperKind.Box, HelperKind.Unbox, HelperKind.Rethrow, HelperKind.InterfaceInvokeDataSlow,
            HelperKind.IsInst, HelperKind.SzArrayNew, HelperKind.ObjectNew, HelperKind.WriteBarrier, HelperKind.RgctxInitSlow, HelperKind.ResolveICall,
            HelperKind.GetArrayTypeMismatchException, HelperKind.NullCheck];
        if (named.All(kind => helpers.ByAddress.Values.Any(i => i.Kind == kind)))
            return model.Image.Arch == CpuArch.Arm64 ? complete_calls(model, context, code, helpers, found) :
                found.Count == 0 ? null : "roles:    found without a library, " + string.Join("; ", found);

        // 2. The parts functions play. Twice: what the first look names (the slow class initializer hands the class
        // on, so what it returns is a class) shows more in the second.
        var byRole = new List<string>();
        var census = new RoleCensus.census_cache();
        for (int round = 0; round < 2; round++)
        {
            // (What is known not to come back ends the code behind its calls: the methods read true to that.)
            foreach (var (address, info) in helpers.ByAddress)
                if (info.NoReturn)
                    context.NoReturn.Add(address);
            Dictionary<ulong, FunctionRole> roles = RoleCensus.take_round(model, context, code, helpers, progress, $"role_census_{round + 1}", census, round);
            if (Debug)
                foreach (FunctionRole role in roles.Values.OrderByDescending(r => r.Sites).Take(25))
                    Console.Error.WriteLine($"[roles] round {round} 0x{role.Address:X} {role.Sites} calls: " + string.Join(", ",
                        Enum.GetValues<SiteTrait>().Where(t => t != SiteTrait.None && role.Share(t) >= 0.05).Select(t => $"{t} {role.Share(t) * 100:F0}%")));
            int before = byRole.Count;
            bool Known(HelperKind kind) => helpers.ByAddress.Values.Any(i => i.Kind == kind);
            void Name(HelperKind kind, int args, bool noReturn, bool returns, string name, Func<FunctionRole, bool> plays)
            {
                if (Known(kind)) return;
                var playing = roles.Values.Where(r => r.Sites >= MinimumSites && helpers.At(r.Address) == null && plays(r)).OrderByDescending(r => r.Sites).Take(2).ToList();
                if (playing.Count == 0 || (playing.Count > 1 && playing[0].Sites < Margin * playing[1].Sites)) return;
                helpers.Add(playing[0].Address, new HelperInfo(kind, args, noReturn, returns, name + " (by its use)"));
                byRole.Add($"{kind} at 0x{playing[0].Address:X} ({playing[0].Sites} calls looked at)");
            }

            // Does not come back: the compiler put a trap behind the call (x64), or - where it puts none (ARM64) - the
            // call is, often enough, the last instruction of its method, and what it would return is never used.
            static bool Leaves(FunctionRole r) =>
                r.Share(SiteTrait.NoReturn) >= 0.7 || r.Share(SiteTrait.EndsMethod) >= 0.2 || (r.Share(SiteTrait.EndsMethod) >= 0.05 && r.Share(SiteTrait.ResultUsed) < 0.03);
            static bool ComesBack(FunctionRole r) => r.Share(SiteTrait.NoReturn) < 0.02 && r.Share(SiteTrait.EndsMethod) < 0.01;

            // Called only behind a test of a flag read from the class it is handed (a class's flags stand far into its
            // record, a method's near the start): the class made ready on first use. What it returns is used; where
            // the function that runs the static constructor is known already, the other one behind such a test is
            // this one whether its result is used or not (Unity 2020 hands the class on some other way).
            Name(HelperKind.ClassInitSlow, 1, false, true, "InitFromCodegenSlow",
                r => r.TopFlagOffset >= ClassFlagsFrom && r.Share(SiteTrait.NoReturn) < 0.02 &&
                     (r.Share(SiteTrait.ResultUsed) >= 0.8 || Known(HelperKind.ClassInit)) &&
                     (r.Share(SiteTrait.BehindFlag0) >= 0.9 || HelperShapes.class_init_return(context, r)));
            // The same, the class read from its metadata slot, and nothing returned: the static constructor's run.
            Name(HelperKind.ClassInit, 1, false, false, "il2cpp_codegen_runtime_class_init",
                r => r.Share(SiteTrait.BehindFlag0) >= 0.9 && r.TopFlagOffset >= ClassFlagsFrom && r.Share(SiteTrait.ResultUsed) < 0.1 &&
                     r.Share(SiteTrait.Class0) >= 0.4 && r.Share(SiteTrait.NoReturn) < 0.02);
            // Never comes back, and is handed an object made just before: what raises an exception.
            Name(HelperKind.Throw, 2, true, false, "il2cpp_codegen_raise_exception",
                r => Leaves(r) && r.Share(SiteTrait.Made0) >= 0.5);
            // Never comes back, and is handed an object and a class: a cast that failed.
            Name(HelperKind.ThrowInvalidCast, 2, true, false, "RaiseInvalidCastException",
                r => Leaves(r) && r.Share(SiteTrait.Class1) >= 0.3 && r.Share(SiteTrait.Made0) < 0.05 && r.Share(SiteTrait.Class0) < 0.05);
            // Never comes back, and is handed a method: the stand-in body of a method the build stripped.
            Name(HelperKind.RaiseProfileException, 1, true, false, "il2cpp_codegen_raise_profile_exception",
                r => Leaves(r) && r.Share(SiteTrait.Method0) >= 0.9);
            // Handed an object and a class; what it returns is tested for null.
            Name(HelperKind.IsInst, 2, false, true, "IsInst",
                r => r.Share(SiteTrait.ResultUsed) >= 0.95 && r.Share(SiteTrait.ResultTested) >= 0.8 && r.Share(SiteTrait.Class1) >= 0.2 &&
                     r.Share(SiteTrait.Class0) < 0.05 && r.Share(SiteTrait.NoReturn) < 0.02);
            // Handed a class and a number; what it returns is used as an object but never constructed: a new array.
            Name(HelperKind.SzArrayNew, 2, false, true, "SZArrayNew",
                r => r.Share(SiteTrait.Class0) >= 0.6 && r.Share(SiteTrait.ResultUsed) >= 0.95 && r.Share(SiteTrait.Small1) >= 0.3 &&
                     r.Share(SiteTrait.ResultConstructed) < 0.02 && r.Share(SiteTrait.BehindFlag0) < 0.1 && r.Share(SiteTrait.NoReturn) < 0.02);
            // Handed a class; what it returns goes straight to a constructor: the object allocator.
            Name(HelperKind.ObjectNew, 1, false, true, "il2cpp_codegen_object_new",
                r => r.Share(SiteTrait.Class0) >= 0.5 && r.Share(SiteTrait.ResultConstructed) >= 0.5 && r.Share(SiteTrait.NoReturn) < 0.02);
            // Called right after a store, with the address stored to: the garbage collector's write barrier.
            Name(HelperKind.WriteBarrier, 2, false, false, "Il2CppCodeGenWriteBarrier",
                r => r.Sites >= 100 && r.Share(SiteTrait.StoredAt0) >= 0.6 && r.Share(SiteTrait.Stored01) >= 0.4 && r.Share(SiteTrait.NoReturn) < 0.02 &&
                     r.Share(SiteTrait.ResultUsed) < 0.35);
            // Called only behind a test of something read from what it is handed, which is no class: a generic
            // method's context, filled in on first use.
            Name(HelperKind.RgctxInitSlow, 1, false, true, "InitRgctxFromCodegenSlow",
                r => r.Share(SiteTrait.BehindNull0) >= 0.9 && r.TopFlagOffset is >= 0x20 and < MethodRecordEnd && r.Share(SiteTrait.ResultUsed) < 0.1 &&
                     r.Share(SiteTrait.Class0) < 0.1 && r.Share(SiteTrait.Small1) < 0.1 && r.Share(SiteTrait.NoReturn) < 0.02);
            // Handed the name of an internal call; what it returns is used (called).
            Name(HelperKind.ResolveICall, 1, false, true, "il2cpp_codegen_resolve_icall",
                r => r.Share(SiteTrait.Text0) >= 0.9 && r.Share(SiteTrait.ResultUsed) >= 0.9);

            // What a function made of a few instructions around one call of a named function is: the test of the
            // class's flag with the call of the class initializer behind it, the null test with its throw.
            foreach (FunctionRole role in roles.Values.Where(r => r.Sites >= MinimumSites && helpers.At(r.Address) == null).OrderByDescending(r => r.Sites))
            {
                if (code.Get(role.Address) is not { Instructions: <= 12 } body || body.Callees.Distinct().Count() != 1) continue;
                HelperKind inner = (helpers.At(body.Callees[0]) ?? helpers.At(code.ThunkTarget(body.Callees[0])))?.Kind ?? HelperKind.None;
                if (inner == HelperKind.ClassInit && role.Share(SiteTrait.ResultUsed) < 0.1 && role.Share(SiteTrait.NoReturn) < 0.02)
                {
                    helpers.Add(role.Address, new HelperInfo(HelperKind.ClassInit, 1, false, false, "il2cpp_codegen_runtime_class_init_inline (a test around the class initializer)"));
                    byRole.Add($"ClassInit at 0x{role.Address:X} (a test around the class initializer)");
                }
                else if (inner == HelperKind.ThrowNullReference && !Known(HelperKind.NullCheck) && role.Share(SiteTrait.ResultUsed) < 0.1 && role.Share(SiteTrait.NoReturn) < 0.02)
                {
                    helpers.Add(role.Address, new HelperInfo(HelperKind.NullCheck, 1, false, false, "NullCheck (a test around the null-reference throw)"));
                    byRole.Add($"NullCheck at 0x{role.Address:X} (a test around the null-reference throw)");
                }
            }

            if (!Known(HelperKind.GetArrayTypeMismatchException) && model.Image.Arch == CpuArch.Arm64)
            {
                var factories = roles.Values.Where(r => helpers.At(r.Address) == null && !context.IsManaged(r.Address) &&
                    r.Sites >= MinimumSites && r.Share(SiteTrait.ResultThrown) >= 0.5 && r.Share(SiteTrait.ResultUsed) >= 0.95 &&
                    r.Share(SiteTrait.BehindTest0) >= 0.5 && code.Get(r.Address) is { } body && array_exception_factory(body)).Take(2).ToList();
                if (factories.Count == 1)
                {
                    helpers.Add(factories[0].Address, new HelperInfo(HelperKind.GetArrayTypeMismatchException, 0, false, true, "ArrayTypeMismatchException"));
                    byRole.Add("array type mismatch factory");
                }
            }

            // What makes the exception that is then thrown, told apart by the exception class's name in its code.
            foreach (FunctionRole role in roles.Values.Where(r => r.Sites >= 10 && helpers.At(r.Address) == null && r.Share(SiteTrait.ResultThrown) >= 0.8))
            {
                var texts = new HashSet<string>(StringComparer.Ordinal);
                if (code.Get(role.Address) is { } maker)
                {
                    texts.UnionWith(maker.Names);
                    foreach (ulong callee in maker.Callees.Distinct().Take(4))
                        if (code.Get(code.ThunkTarget(callee) is var onward and not 0 ? onward : callee) is { } inner)
                            texts.UnionWith(inner.Names);
                }
                var fitting = ExceptionMakers.Where(m => texts.Contains(m.Text)).ToList();
                if (fitting.Count != 1 || Known(fitting[0].Kind)) continue;
                helpers.Add(role.Address, new HelperInfo(fitting[0].Kind, fitting[0].IntArgs, false, true, $"makes a {fitting[0].Text} (by its use and the name in its code)"));
                byRole.Add($"{fitting[0].Kind} at 0x{role.Address:X}");
            }
            // Handed a class and an address in the method's own frame; what it returns is used as an object: a
            // value boxed.
            // (The class is more often a generic method's than one read from its slot: not asked for.)
            Name(HelperKind.Box, 2, false, true, "Box",
                r => r.Sites >= 100 && r.Share(SiteTrait.Frame1) >= 0.8 && r.Share(SiteTrait.ResultUsed) >= 0.5 && r.Share(SiteTrait.ResultTested) < 0.5 &&
                     r.Share(SiteTrait.ResultConstructed) < 0.02 && r.Share(SiteTrait.Address0) < 0.1 && r.Share(SiteTrait.Small0) < 0.05 &&
                     r.Share(SiteTrait.BehindFlag0) < 0.1 && ComesBack(r));
            // Handed an object; what it returns is read through, nearly every time: the value inside a boxed one.
            Name(HelperKind.Unbox, 1, false, true, "Unbox_internal",
                r => r.Sites >= 100 && r.Share(SiteTrait.ResultDereferenced) >= 0.8 && r.Share(SiteTrait.ResultUsed) >= 0.95 && r.Share(SiteTrait.Class0) < 0.05 &&
                     r.Share(SiteTrait.Address0) < 0.05 && r.Share(SiteTrait.Small0) < 0.05 && r.Share(SiteTrait.Frame1) < 0.1 && r.Share(SiteTrait.Small1) < 0.1 &&
                     ComesBack(r));
            // Never comes back, and is called where the exception kept from a try was found to be there: thrown on.
            Name(HelperKind.Rethrow, 1, true, false, "il2cpp_codegen_rethrow_exception",
                r => Leaves(r) && r.Share(SiteTrait.BehindTest0) >= 0.5 && r.Share(SiteTrait.Made0) < 0.05 && r.Share(SiteTrait.Class1) < 0.05 &&
                     r.Share(SiteTrait.Method0) < 0.05 && r.Share(SiteTrait.Address0) < 0.05);
            // Handed an object, a class and a small number; what it returns is used: where an interface's method is
            // for that object, looked up the long way.
            Name(HelperKind.InterfaceInvokeDataSlow, 3, false, true, "GetInterfaceInvokeDataFromVTableSlowPath",
                r => r.Share(SiteTrait.Class1) >= 0.4 && r.Share(SiteTrait.Small2) >= 0.8 && r.Share(SiteTrait.ResultUsed) >= 0.9 && r.Share(SiteTrait.ResultTested) < 0.2 &&
                     r.Share(SiteTrait.Small0) < 0.05 && r.Share(SiteTrait.Class0) < 0.05 && ComesBack(r));
            if (byRole.Count == before) break;
        }

        // 3. Exported names for what the use of functions did not name.
        if (!NoExports)
            foreach (var (export, kind, args, returns, name) in ExportedLate)
            {
                if (helpers.ByAddress.Values.Any(i => i.Kind == kind) || !model.Image.Exports.TryGetValue(export, out ulong exported)) continue;
                ulong address = code.ThunkTarget(exported);
                if (address == 0) address = exported;
                if (context.IsManaged(address) || helpers.At(address) != null) continue;
                helpers.Add(address, new HelperInfo(kind, args, false, returns, name + " (exported as " + export + ")"));
                byRole.Add($"{kind} (exported as {export})");
            }
        if (byRole.Count != 0) found.Add("by their use in the compiled methods: " + string.Join("; ", byRole));
        return complete_calls(model, context, code, helpers, found);
    }

    private static string? complete_calls(Il2CppModel model, ModelCodeContext context, CodeIndex code, RuntimeHelpers helpers, List<string> found)
    {
        if (model.Image.Arch != CpuArch.Arm64 && found.Count == 0) return null;
        // What the methods call is often a jump to the function: the jump has the function's name too.
        int jumps = 0;
        foreach (ulong target in CallCensus.Count(model, context).Keys)
        {
            if (context.IsManaged(target) || helpers.At(target) != null) continue;
            if (model.Image is ElfImage elf && HelperShapes.managed_rethrow(context, target, elf.ImportStubs))
            {
                helpers.Add(target, new HelperInfo(HelperKind.Rethrow, 1, true, false, "managed exception rethrow"));
                context.NoReturn.Add(target);
                found.Add("managed exception rethrow");
                continue;
            }
            if (HelperShapes.reference_exchange(context, target))
            {
                helpers.Add(target, new HelperInfo(HelperKind.InterlockedCompareExchange, 3, false, true, "Interlocked.CompareExchange"));
                found.Add("atomic compare-exchange");
                continue;
            }
            if (HelperShapes.array_forwarder(context, code, helpers, target) is { } array)
            {
                helpers.Add(target, array);
                jumps++;
                continue;
            }
            ulong onward = code.ThunkTarget(target);
            if (onward == 0 || onward == target || helpers.At(onward) is not { } info) continue;
            helpers.Add(target, info);
            jumps++;
        }
        if (jumps != 0) found.Add($"{jumps} jumps to them");
        return found.Count == 0 ? null : "roles:    found without a library, " + string.Join("; ", found);
    }
}
