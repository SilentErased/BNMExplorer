using System.Collections.Concurrent;
using System.Diagnostics;
using System.Reflection.Metadata;
using System.Text;
using ICSharpCode.Decompiler;
using ICSharpCode.Decompiler.CSharp;
using ICSharpCode.Decompiler.CSharp.OutputVisitor;
using ICSharpCode.Decompiler.CSharp.Syntax;
using ICSharpCode.Decompiler.Metadata;
using ICSharpCode.Decompiler.TypeSystem;
using Rewind.Analysis;
using Rewind.Analysis.Hir;
using Rewind.Analysis.Recover;
using Rewind.Model;

namespace Rewind.Output;

public sealed class DecompileOptions
{
    public string OutputDirectory = "out";
    /// <summary>Assemblies whose method bodies are recovered; null means all of them.</summary>
    public Func<AssemblyModel, bool>? Assemblies;
    public Func<TypeDef, bool>? MethodTypes;
    public string? SourceTypeFilter;
    /// <summary>Also turn the rebuilt assemblies into C# source files.</summary>
    public bool WriteSource = true;
    /// <summary>
    /// The C# version the source is written in. A game's source compiled with the compiler of its Unity version
    /// (C# 9 for Unity 2021.2 and later), and source that is to go back into such a project must not use anything
    /// newer (the unsigned shift operator, file-scoped namespaces, ...).
    /// </summary>
    public LanguageVersion Language = LanguageVersion.Latest;
    /// <summary>
    /// Write iterators and async methods as the state machine classes the compiler made of them, instead of
    /// turning them back into "yield return" and "await". That turning back succeeds only where the recovered
    /// code has exactly the shape the C# compiler gives such a class; the class itself is always what ran.
    /// </summary>
    public bool StateMachines;
    /// <summary>
    /// Write every name that is no C# identifier (what the compiler makes up for generated members, what a
    /// renaming tool left) as a legal one in the source, and list them in name-map.tsv (see NameSanitizer). The
    /// rebuilt assemblies keep the metadata's names.
    /// </summary>
    public bool SanitizeNames;
    /// <summary>
    /// How many threads recover method bodies; zero for the default (REWIND_THREADS, else one per processor).
    /// What comes out is the same for any number.
    /// </summary>
    public int Threads;
    public Action<string> Log = _ => { };
    public Action<string, int, int>? Progress;
    public Action<int, int, int>? method_start;
    public Func<Task<int[]>>? request_batch;
    public int global_total;
    public bool profile_methods;
    public bool FastSource;
    public int shard_count = 1, shard_index;
    public int[]? recovery_methods, marker_assemblies;
    public Func<AssemblyModel, bool>? export_filter;
    public bool export_shard_only;
    public int source_count = 1, source_index;

}

public sealed class DecompileResult
{
    public int Methods, Recovered, Clean, WithGaps, NotEmitted, Crashed;
    public readonly List<int> assigned_ids = [];
    public sealed record method_sample(int method_id, string name, long recover_ms, long emit_ms, long elapsed_ms, Dictionary<string, double>? stages);
    public readonly PriorityQueue<method_sample, long> slowest = new();
    /// <summary>Methods of generic types and generic methods: with a body their reference-type instantiations share, and how many of those were recovered completely.</summary>
    public int GenericShared, GenericClean, GenericWithGaps;
    public readonly method_profile stage_totals = new();
    public int pointer_fallbacks;
    public int Types, TypesWithErrors, source_expected, source_unreadable;
    public Dictionary<string, int> EmitFailures = [];
    public List<string> AssembliesWritten = [];
    public Dictionary<string, List<int>> emitted_tokens = new(StringComparer.OrdinalIgnoreCase);
    public Dictionary<string, long> phase_timings = [];

}

/// <summary>Runs the whole pipeline: recover method bodies, rebuild the assemblies with them, write C# source.</summary>
public static class Decompiler
{
    private static List<(MethodDef Method, MethodInst? Shared)> recovery_work(Il2CppModel model, ProgramAnalysis program,
        Func<AssemblyModel, bool> selected, Func<TypeDef, bool>? matches, HashSet<int>? planned = null)
    {
        bool generic_bodies = Environment.GetEnvironmentVariable("REWIND_NO_GENERIC_BODIES") == null;
        var work = new List<(MethodDef Method, MethodInst? Shared)>();
        IEnumerable<MethodDef> methods = planned == null ? model.Methods : planned.Order().Select(id =>
            (uint)id < (uint)model.Methods.Length && model.Methods[id].Index == id ? model.Methods[id] : throw new InvalidDataException("Invalid planned method index"));
        foreach (MethodDef method in methods)
        {
            if (!selected(method.DeclaringType.Assembly) || matches?.Invoke(method.DeclaringType) == false || !AssemblyEmitter.HasIlBody(method)) continue;
            if (method.DeclaringType.GenericParameters.Length != 0 || method.GenericParameters.Length != 0)
            {
                if (generic_bodies && SharedBody(model, program, method) is { } open) work.Add((method, open));
            }
            else if (method.Address != 0) work.Add((method, null));
        }
        return work;
    }

    private static long recovery_weight(ProgramAnalysis program, (MethodDef Method, MethodInst? Shared) item)
    {
        ulong address = item.Shared?.Address ?? item.Method.Address;
        ulong end = program.RangeOf(address)?.End ?? program.Context.NextFunctionStart(address);
        long bytes = (long)Math.Clamp(end > address ? end - address : 64UL, 16UL, 1UL << 20);
        return 96 + bytes + Math.Max(0, bytes - 1024) / 2 + (item.Shared == null ? 0 : 128);
    }

    public static int[][] plan_recovery(Il2CppModel model, ProgramAnalysis program, Func<AssemblyModel, bool> selected,
        Func<TypeDef, bool>? matches, int count, Func<AssemblyModel, int>? assembly_owner)
    {
        var work = recovery_work(model, program, selected, matches);
        if (assembly_owner != null)
        {
            var groups = Enumerable.Range(0, count).Select(_ => new List<int>()).ToArray();
            foreach (var item in work) groups[assembly_owner(item.Method.DeclaringType.Assembly)].Add(item.Method.Index);
            return groups.Select(g => g.ToArray()).ToArray();
        }
        return recovery_partition.assign(work.Select(w => (w.Method.Index, w.Method.DeclaringType.Index, count == 1 ? 1L : recovery_weight(program, w))), count);
    }

    public static DecompileResult Run(Il2CppModel model, ProgramAnalysis? program, DecompileOptions options) =>
        run_async(model, program, options).GetAwaiter().GetResult();

    public static async Task<DecompileResult> run_async(Il2CppModel model, ProgramAnalysis? program, DecompileOptions options)
    {
        OutputNames.Validate(model.Assemblies);
        var result = new DecompileResult();
        var sw = Stopwatch.StartNew();
        var emitter = new AssemblyEmitter(model);
        options.Progress?.Invoke("build_assemblies", 0, 1);
        emitter.Build(options.export_shard_only);
        options.Progress?.Invoke("build_assemblies", 1, 1);
        result.phase_timings["build_assemblies_ms"] = sw.ElapsedMilliseconds;
        var emitted = new List<MethodDef>();
        var shard_assemblies = new HashSet<AssemblyModel>();
        options.Log($"rebuilt {model.Assemblies.Length} assemblies ({sw.ElapsedMilliseconds} ms)");

        var selected = new HashSet<AssemblyModel>(model.Assemblies.Where(a => options.Assemblies?.Invoke(a) ?? true));
        var report = new StringBuilder();

        if (program != null)
        {
            sw.Restart();
            foreach (Rewind.Analysis.Runtime.PInvokeImport import in program.PInvokeDeclarations) emitter.SetImport(import);
            foreach (var (declaration, symbol) in program.LinkedImports) emitter.SetEntryPoint(declaration, symbol);
            var bodies = new BodyEmitter(emitter, model) { RawAllocator = program.RawAllocator, TypeFromHandle = program.TypeFromHandle };
            var planned = options.recovery_methods == null ? null : new HashSet<int>(options.recovery_methods);
            if (planned != null && planned.Count != options.recovery_methods!.Length)
                throw new InvalidDataException("Duplicate planned method");
            var work = recovery_work(model, program, selected.Contains, options.MethodTypes, planned);
            if (planned != null && work.Count != planned.Count)
                throw new InvalidDataException("Recovery plan does not match local methods");
            bool genericGaps = Environment.GetEnvironmentVariable("REWIND_NO_GENERIC_GAPS") == null;
            if (options.shard_count > 1)
            {
                if (options.shard_index == 0)
                    foreach (var assembly in options.marker_assemblies == null ? work.Select(w => w.Method.DeclaringType.Assembly).Distinct() : selected.Where(a => options.marker_assemblies.Contains(a.Index))) bodies.prepare_markers(assembly);
                if (planned == null)
                {
                    var assigned = recovery_partition.assign(work.Select(w => (w.Method.Index, w.Method.DeclaringType.Index, recovery_weight(program, w))), options.shard_count);
                    var owned = new HashSet<int>(assigned[options.shard_index]);
                    work.RemoveAll(w => !owned.Contains(w.Method.Index));
                }

            }
            bool queued = options.request_batch != null;
            int total = queued ? options.global_total : work.Count;
            options.Progress?.Invoke("recover_methods", 0, total);
            var progress_clock = Stopwatch.StartNew();
            int completed = 0;
            (HMethod? Recovered, Exception? Failure, long started, long lifted, method_profile? profile) recover(MethodPipeline pipeline, int i)
            {
                options.method_start?.Invoke(work[i].Method.Index, queued ? completed : i, total);
                long started = Stopwatch.GetTimestamp();
                var profile = options.profile_methods ? method_profile.start() : null;
                try
                {
                    var body = work[i].Shared is { } open ? pipeline.Recover(open) : pipeline.Recover(work[i].Method);
                    return (body, null, started, Stopwatch.GetTimestamp(), profile);
                }
                catch (Exception e)
                {
                    return (null, e, started, Stopwatch.GetTimestamp(), profile);
                }
                finally { if (profile != null) method_profile.finish(); }
            }
            void consume(int i, (HMethod? Recovered, Exception? Failure, long started, long lifted, method_profile? profile) recovered)
            {
                    try
                    {
                    MethodDef method = work[i].Method;
                    if (work[i].Shared != null)
                    {
                        result.GenericShared++;
                        try
                        {
                            if (recovered.Failure != null) throw recovered.Failure;
                            HMethod generic = recovered.Recovered!;
                            if (generic.Problems.Count != 0)
                            {
                                report.AppendLine($"generic, gaps\t{method.FullName}\t{string.Join(" | ", generic.Problems.Distinct().Take(6))}");
                                if (!genericGaps) return;
                            }
                            string? refused = bodies.Emit(method, generic);
                            if (refused != null) report.AppendLine($"generic, not emitted\t{method.FullName}\t{refused}");
                            else
                            {
                                emitted.Add(method);
                                if (generic.Problems.Count == 0) result.GenericClean++;
                                else result.GenericWithGaps++;
                            }
                        }
                        catch (Exception e)
                        {
                            report.AppendLine($"generic, failed\t{method.FullName}\t{e.GetType().Name}: {e.Message}");
                        }
                        return;
                    }
                    result.Methods++;
                    try
                    {
                        if (recovered.Failure != null) throw recovered.Failure;
                        HMethod h = recovered.Recovered!;
                        result.Recovered++;
                        string? why = bodies.Emit(method, h);
                        if (why != null)
                        {
                            result.NotEmitted++;
                            result.EmitFailures[why] = result.EmitFailures.GetValueOrDefault(why) + 1;
                            report.AppendLine($"not emitted\t{method.FullName}\t{why}");
                        }
                        else
                        {
                            emitted.Add(method);
                            if (h.Problems.Count == 0) result.Clean++;
                            else
                            {
                                result.WithGaps++;
                                report.AppendLine($"gaps\t{method.FullName}\t{string.Join(" | ", h.Problems.Distinct().Take(6))}");
                            }
                        }
                    }
                    catch (Exception e)
                    {
                        result.Crashed++;
                        report.AppendLine($"failed\t{method.FullName}\t{e.GetType().Name}: {e.Message}");
                    }
                    }
                    finally
                    {
                        if (options.profile_methods)
                        {
                            long ended = Stopwatch.GetTimestamp();
                            if (recovered.profile != null) result.stage_totals.add(recovered.profile);
                            long elapsed = (long)Stopwatch.GetElapsedTime(recovered.started, ended).TotalMilliseconds;
                            if (result.slowest.Count < 100 || result.slowest.Peek().elapsed_ms < elapsed)
                            {
                                long recovery = (long)Stopwatch.GetElapsedTime(recovered.started, recovered.lifted).TotalMilliseconds;
                                var method = work[i].Method;
                                result.slowest.Enqueue(new(method.Index, method.FullName, recovery, elapsed - recovery, elapsed, recovered.profile?.details()), elapsed);
                                if (result.slowest.Count > 100) result.slowest.Dequeue();
                            }
                        }
                        if (queued) completed++;
                        else if (i + 1 == work.Count || (options.method_start == null && progress_clock.ElapsedMilliseconds >= 120))
                        {
                            options.Progress?.Invoke("recover_methods", i + 1, work.Count);
                            progress_clock.Restart();
                        }
                    }
            }
            if (!queued) RecoveryThreads.Run(program, work.Count, options.Threads, recover, consume);
            else
            {
                var pipeline = new MethodPipeline(program);
                var accepted = new HashSet<int>();
                while (true)
                {
                    int[] batch = await options.request_batch!();
                    if (batch.Length == 0) break;
                    foreach (int id in batch)
                        if (!accepted.Add(id)) throw new InvalidDataException("Repeated batch member");
                    work = recovery_work(model, program, selected.Contains, options.MethodTypes, batch.ToHashSet());
                    if (work.Count != batch.Length) throw new InvalidDataException("Invalid batch membership");
                    for (int i = 0; i < work.Count; i++) consume(i, recover(pipeline, i));
                    result.assigned_ids.AddRange(batch);
                }
            }
            options.Log($"method bodies: {result.Methods} with native code, {result.Clean} recovered completely, {result.WithGaps} with gaps marked in the output, " +
                        $"{result.NotEmitted + result.Crashed} left as stubs ({sw.ElapsedMilliseconds} ms)");
            if (result.GenericShared != 0)
                options.Log($"generic definitions: {result.GenericShared} with a body shared by their reference-type instantiations, {result.GenericClean} of them recovered completely, " +
                            $"{result.GenericWithGaps} with gaps marked in the output");
        }

        result.phase_timings["recover_methods_ms"] = sw.ElapsedMilliseconds;
        sw.Restart();
        string assemblyDirectory = Path.Combine(options.OutputDirectory, "assemblies");
        if (options.export_shard_only) shard_assemblies.UnionWith(emitted.Select(m => m.DeclaringType.Assembly));
        result.AssembliesWritten = emitter.Write(assemblyDirectory, (done, total) => options.Progress?.Invoke("export_assemblies", done, total), options.export_shard_only ? shard_assemblies.Contains : options.export_filter);
        result.phase_timings["export_assemblies_ms"] = sw.ElapsedMilliseconds;
        if (options.export_shard_only && result.AssembliesWritten.Count != shard_assemblies.Count)
            throw new InvalidDataException("Failed to export method shard");
        if (options.shard_count > 1)
        {
            foreach (MethodDef method in emitted)
            {
                string name = emitter[method].Module.Name;
                if (!name.EndsWith(".dll", StringComparison.OrdinalIgnoreCase)) name += ".dll";
                if (!result.emitted_tokens.TryGetValue(name, out var tokens)) result.emitted_tokens[name] = tokens = [];
                tokens.Add(emitter[method].MetadataToken.ToInt32());
            }
        }
        foreach (string warning in emitter.Warnings.Take(20)) options.Log("warning: " + warning);
        options.Log($"wrote {result.AssembliesWritten.Count} assemblies to {assemblyDirectory} ({sw.ElapsedMilliseconds} ms)");

        Directory.CreateDirectory(options.OutputDirectory);
        File.WriteAllText(Path.Combine(options.OutputDirectory, "recovery-report.tsv"), report.ToString());

        if (options.WriteSource)
        {
            sw.Restart();
            string sourceDirectory = Path.Combine(options.OutputDirectory, "src");
            NameSanitizer? sanitizer = options.SanitizeNames ? new NameSanitizer(model) : null;
            int source_assembly_done = 0;
            options.Progress?.Invoke("source_assemblies", 0, selected.Count);
            foreach (AssemblyModel asm in model.Assemblies)
            {
                if (!selected.Contains(asm)) continue;
                string path = result.AssembliesWritten.FirstOrDefault(p =>
                    string.Equals(Path.GetFileNameWithoutExtension(p), Path.GetFileNameWithoutExtension(asm.ImageName), StringComparison.OrdinalIgnoreCase)) ?? "";
                if (path.Length != 0)
                    WriteSource(path, assemblyDirectory, Path.Combine(sourceDirectory, asm.Name), result, options, sanitizer);
                else result.source_unreadable++;
                options.Progress?.Invoke("source_assemblies", ++source_assembly_done, selected.Count);
            }
            if (sanitizer != null)
            {
                string map = Path.Combine(options.OutputDirectory, "name-map.tsv");
                sanitizer.WriteMap(map);
                options.Log($"names:    {sanitizer.Written} names that are no C# identifiers written as legal ones in the source; the list is {map}");
            }
            options.Log($"C# source: {result.Types} types written to {sourceDirectory}, {result.TypesWithErrors} with parts the C# decompiler rejected ({sw.ElapsedMilliseconds} ms)");
        }
        if (options.WriteSource) result.phase_timings["source_ms"] = sw.ElapsedMilliseconds;
        return result;
    }

    /// <summary>
    /// The compiled body that a generic definition's instantiations share, as an instantiation over the
    /// definition's own type parameters; null when there is none (the definition is not used at all).
    /// Instantiations over reference types share one body. With full generic sharing (Unity 2022 and later)
    /// those over value types share another, compiled for IL2CPP's placeholder types
    /// (Unity.IL2CPP.Metadata.__Il2CppFullySharedGenericType / __Il2CppFullySharedGenericStructType): a
    /// definition only ever used with value types still has that one, and what it does with its type
    /// parameters (typeof(T) and the like) reads back the same way. The reference-type body comes first.
    /// </summary>
    private static readonly bool fully_shared_enabled = Environment.GetEnvironmentVariable("REWIND_NO_FULLY_SHARED_BODIES") == null;

    public static MethodInst? SharedBody(Il2CppModel model, ProgramAnalysis program, MethodDef method)
    {
        static bool IsObject(TypeSig t) => t is PrimitiveSig { Element: Rewind.Runtime.Il2CppTypeEnum.Object };
        static bool IsFullyShared(TypeSig t) => t is TypeDefSig { Definition: { Namespace: "Unity.IL2CPP.Metadata" } d }
            && d.Name.StartsWith("__Il2CppFullyShared", StringComparison.Ordinal);
        ulong fullyShared = 0;
        foreach (MethodInst inst in program.InstsOf(method))
        {
            if (inst.Address == 0) continue;
            if (inst.ClassArguments.All(IsObject) && inst.MethodArguments.All(IsObject)) return Open(inst.Address);
            if (fullyShared == 0 && fully_shared_enabled
                && inst.ClassArguments.Concat(inst.MethodArguments).All(a => IsObject(a) || IsFullyShared(a)))
                fullyShared = inst.Address;
        }
        return fullyShared == 0 ? null : Open(fullyShared);

        MethodInst Open(ulong address) => new MethodInst
        {
            Method = method,
            ClassArguments = method.DeclaringType.GenericParameters.Select(p => (TypeSig)model.Sigs.GenericParam(p)).ToArray(),
            MethodArguments = method.GenericParameters.Select(p => (TypeSig)model.Sigs.GenericParam(p)).ToArray(),
            Address = address,
        };
    }

    private static string SafeName(string name)
    {
        var sb = new StringBuilder(name.Length);
        foreach (char c in name)
            sb.Append(char.IsLetterOrDigit(c) || c is '_' or '.' or '-' ? c : '_');
        string s = sb.ToString();
        s = (s.Length > 120 ? s[..120] : s).TrimEnd('.', ' ');
        return OutputNames.IsSafeComponent(s) ? s : "_" + s;
    }

    /// <param name="keptIterators">
    /// Iterators are turned back into "yield return" but for the methods with these metadata tokens, which stay
    /// the statements that create their state machine, with that class written (see IteratorCheck).
    /// </param>
    private static CSharpDecompiler NewDecompiler(string assemblyPath, string assemblyDirectory, LanguageVersion language, bool stateMachines, bool iteratorsOnly = false,
        bool closures = false, HashSet<int>? keptIterators = null, bool usings = true)
    {
        var module = new PEFile(assemblyPath);
        UniversalAssemblyResolver resolver = OperatingSystem.IsBrowser()
            ? new BrowserAssemblyResolver(assemblyPath, module.Metadata.DetectTargetFrameworkId())
            : new UniversalAssemblyResolver(assemblyPath, false, module.Metadata.DetectTargetFrameworkId());
        resolver.AddSearchDirectory(assemblyDirectory);
        var settings = new DecompilerSettings(language)
        {
            ThrowOnAssemblyResolveErrors = false,
            // Compiler-generated members are part of what was compiled; keep the names as they are.
            ShowXmlDocumentation = false,
        };
        if (stateMachines)
        {
            settings.YieldReturn = false;
            if (!iteratorsOnly) settings.AsyncAwait = false;
        }
        // Every name written out in full: for a type that is put into another type's file (see HiddenTypes), where
        // the file's own "using" lines are not the ones it was written for.
        if (!usings) settings.UsingDeclarations = false;
        // Lambdas and local functions as the closure classes the compiler made (see ClosureCheck).
        if (closures)
        {
            settings.AnonymousMethods = false;
            settings.LocalFunctions = false;
            settings.ExpressionTrees = false;
        }
        var decompiler = new CSharpDecompiler(module, resolver, settings);
        if (keptIterators != null)
        {
            for (int i = 0; i < decompiler.ILTransforms.Count; i++)
                if (decompiler.ILTransforms[i] is ICSharpCode.Decompiler.IL.ControlFlow.YieldReturnDecompiler yields)
                    decompiler.ILTransforms[i] = new SelectiveYield(yields, keptIterators);
        }
        return decompiler;
    }

    /// <summary>
    /// The C# source of one assembly that was rebuilt before (a "decompile" output's assemblies folder), written
    /// again: what the source step alone makes of it, without recovering anything. Names stay as they are.
    /// </summary>
    public static DecompileResult WriteSourceAgain(string assemblyPath, string targetDirectory, DecompileOptions options)
    {
        var result = new DecompileResult();
        WriteSource(assemblyPath, Path.GetDirectoryName(Path.GetFullPath(assemblyPath))!, targetDirectory, result, options, null);
        return result;
    }

    /// <summary>Decompiles one rebuilt assembly into one C# file per top-level type.</summary>
    private static void WriteSource(string assemblyPath, string assemblyDirectory, string targetDirectory, DecompileResult result, DecompileOptions options,
        NameSanitizer? sanitizer)
    {
        Action<string> log = options.Log;
        List<(string File, FullTypeName Name)> types = [];
        // Whether the assembly has the markers' class with "Unset<T>" in it (see RefLocals).
        bool hasMarkers = false;
        try
        {
            using var probe = new PEFile(assemblyPath);
            MetadataReader reader = probe.Metadata;
            var used = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (TypeDefinitionHandle handle in reader.TypeDefinitions)
            {
                TypeDefinition definition = reader.GetTypeDefinition(handle);
                if (!definition.GetDeclaringType().IsNil) continue; // nested types come with their parent
                string name = reader.GetString(definition.Name), ns = reader.GetString(definition.Namespace);
                if (!string.IsNullOrEmpty(options.SourceTypeFilter) && name != "__Rewind")
                {
                    var pending = new Stack<TypeDefinitionHandle>();
                    var visited = new HashSet<TypeDefinitionHandle>();
                    pending.Push(handle);
                    bool matched = false;
                    while (pending.TryPop(out var current) && !matched)
                    {
                        if (!visited.Add(current)) continue;
                        var candidate = reader.GetTypeDefinition(current);
                        string candidate_name = ns + "." + reader.GetString(candidate.Name);
                        matched = candidate_name.Contains(options.SourceTypeFilter, StringComparison.OrdinalIgnoreCase);
                        foreach (var nested in candidate.GetNestedTypes()) pending.Push(nested);
                    }
                    if (!matched) continue;
                }
                // (The markers' own class is written too: source that names "__Rewind.Opaque" compiles with it.)
                if (name == "<Module>") continue;
                if (name == "__Rewind" && ns.Length == 0)
                    hasMarkers = definition.GetNestedTypes().Any(n => reader.GetString(reader.GetTypeDefinition(n).Name) == "Unset`1");
                // (Files are named as the source names the type: with legal names where those are asked for.)
                string Written(string part)
                {
                    if (sanitizer == null) return part;
                    int arity = part.IndexOf('`');
                    return arity > 0 ? sanitizer.Map(part[..arity]) + part[arity..] : sanitizer.Map(part);
                }
                string relative = Path.Combine(ns.Length == 0 ? "" : Path.Combine(ns.Split('.').Select(part => SafeName(Written(part))).ToArray()), SafeName(Written(name)));
                string unique = relative;
                for (int n = 2; !used.Add(unique); n++) unique = relative + "_" + n;
                types.Add((unique + ".cs", handle.GetFullTypeName(reader)));
            }
        }
        catch (Exception e)
        {
            log($"warning: {Path.GetFileName(assemblyPath)} could not be opened for source output: {e.Message}");
            result.source_unreadable++;
            return;
        }

        int processed = 0, errors = 0, iteratorsKept = 0, iteratorMethodsKept = 0, lambdaIteratorsKept = 0, closuresKept = 0, storageNamed = 0, hiddenDeclared = 0, hiddenNamed = 0,
            refLocalsGiven = 0, initializersMoved = 0;
        if (options.source_count > 1)
            types = types.Where((_, i) => i % options.source_count == options.source_index).ToList();
        if (types.Count == 0) return;
        var work = new ConcurrentQueue<(string File, FullTypeName Name)>(types);
        string source_phase = "source_types:" + Path.GetFileNameWithoutExtension(assemblyPath);
        options.Progress?.Invoke(source_phase, 0, types.Count);
        var source_progress_clock = Stopwatch.StartNew();
        int requested = options.Threads > 0 ? options.Threads : RecoveryThreads.Default;
        int workers = Math.Max(1, Math.Min(requested, 1 + types.Count / 64));
        var threads = new List<Thread>();
        for (int w = 0; w < workers; w++)
        {
            Action write_types = () =>
            {
                CSharpDecompiler decompiler;
                CSharpDecompiler? machines = null, closures = null, selective = null, qualified = null;
                var keptIterators = new HashSet<int>();
                var backingFields = new BackingFieldUses();
                bool machinesUsed = false, selectiveUsed = false;
                // (What DecompileTypeAsString writes with: the formatting of these settings, which NewDecompiler keeps.)
                var languageSettings = new DecompilerSettings(options.Language);
                CSharpFormattingOptions format = languageSettings.CSharpFormattingOptions;
                // (C# 14's "field": see BackingFieldUses.)
                bool fieldKeyword = languageSettings.FieldKeyword;
                try
                {
                    decompiler = NewDecompiler(assemblyPath, assemblyDirectory, options.Language, options.StateMachines);
                }
                catch (Exception e)
                {
                    log($"warning: C# decompiler could not load {Path.GetFileName(assemblyPath)}: {e.Message}");
                    return;
                }
                while (work.TryDequeue(out var item))
                {
                    machinesUsed = false;
                    selectiveUsed = false;
                    string text;
                    bool failed = false;
                    try
                    {
                        SyntaxTree tree = decompiler.DecompileType(item.Name);
                        // The class the C# compiler makes for its own helpers (ComputeStringHash for a switch on a
                        // string, the data of array initializers) is left out by the C# decompiler as compiler-made:
                        // the file came out empty, and code that calls into it did not compile. Written by its handle.
                        if (!NoPrivateDetails && item.Name.TopLevelTypeName.Name.StartsWith("<PrivateImplementationDetails>", StringComparison.Ordinal) &&
                            !tree.Descendants.OfType<TypeDeclaration>().Any() &&
                            decompiler.TypeSystem.MainModule.GetTypeDefinition(item.Name) is { } details)
                        {
                            tree = decompiler.Decompile(new[] { details.MetadataToken });
                            // (Its fields are internal and of its private nested structs: allowed in IL, not in C#.)
                            foreach (TypeDeclaration nested in tree.Descendants.OfType<TypeDeclaration>().Where(t => t.Parent is TypeDeclaration))
                                if ((nested.Modifiers & Modifiers.Private) != 0)
                                    nested.Modifiers = (nested.Modifiers & ~Modifiers.Private) | Modifiers.Internal;
                        }
                        // An iterator whose rebuilt "yield return"s could never advance: the type is written with its
                        // state machines as classes instead (see IteratorCheck).
                        if (!options.StateMachines && !NoIteratorCheck)
                        {
                            List<int>? unfit = IteratorCheck.Unfit(tree);
                            bool inLambda = IteratorCheck.YieldsInAnonymousFunction(tree);
                            // Those methods alone as state machines, every other iterator as "yield return" still.
                            if (!NoSelectiveIterators && unfit != null && (unfit.Count != 0 || inLambda))
                            {
                                keptIterators.Clear();
                                keptIterators.UnionWith(unfit);
                                selective ??= NewDecompiler(assemblyPath, assemblyDirectory, options.Language, stateMachines: true, iteratorsOnly: true, keptIterators: keptIterators);
                                SyntaxTree chosen = selective.DecompileType(item.Name);
                                IteratorCheck.RemoveUnusedMachines(chosen);
                                if (IteratorCheck.Unfit(chosen) is { Count: 0 } && !IteratorCheck.YieldsInAnonymousFunction(chosen))
                                {
                                    tree = chosen;
                                    selectiveUsed = true;
                                    Interlocked.Add(ref iteratorMethodsKept, unfit.Count);
                                    if (inLambda) Interlocked.Increment(ref lambdaIteratorsKept);
                                }
                            }
                            // (Not settled that way: the whole type with its state machines as classes.)
                            if (!selectiveUsed && (unfit == null || unfit.Count != 0 || inLambda))
                            {
                                machines ??= NewDecompiler(assemblyPath, assemblyDirectory, options.Language, stateMachines: true, iteratorsOnly: true);
                                tree = machines.DecompileType(item.Name);
                                machinesUsed = true;
                                Interlocked.Increment(ref iteratorsKept);
                            }
                        }
                        // A closure class named and not written: the type with its closures as classes.
                        if (!options.FastSource && !NoClosureCheck && ClosureCheck.NamesMissingClosure(tree))
                        {
                            CSharpDecompiler with = selectiveUsed
                                ? NewDecompiler(assemblyPath, assemblyDirectory, options.Language, stateMachines: true, iteratorsOnly: true, closures: true, keptIterators: keptIterators)
                                : machinesUsed
                                ? NewDecompiler(assemblyPath, assemblyDirectory, options.Language, stateMachines: true, iteratorsOnly: true, closures: true)
                                : closures ??= NewDecompiler(assemblyPath, assemblyDirectory, options.Language, options.StateMachines, closures: true);
                            tree = with.DecompileType(item.Name);
                            if (selectiveUsed) IteratorCheck.RemoveUnusedMachines(tree);
                            Interlocked.Increment(ref closuresKept);
                        }
                        machinesUsed = false;
                        selectiveUsed = false;
                        var (typesDeclared, typesNamed) = HiddenTypes.Apply(tree,
                            () => qualified ??= NewDecompiler(assemblyPath, assemblyDirectory, options.Language, options.StateMachines, usings: false));
                        Interlocked.Add(ref hiddenDeclared, typesDeclared);
                        Interlocked.Add(ref hiddenNamed, typesNamed);
                        if (!fieldKeyword) Interlocked.Add(ref storageNamed, backingFields.Apply(tree));
                        Interlocked.Add(ref initializersMoved, ConstructorInitializers.Apply(tree));
                        if (hasMarkers) Interlocked.Add(ref refLocalsGiven, RefLocals.Apply(tree));
                        sanitizer?.Apply(tree);
                        var writer = new StringWriter();
                        tree.AcceptVisitor(new CSharpOutputVisitor(writer, format));
                        text = writer.ToString();
                    }
                    catch (Exception e)
                    {
                        failed = true;
                        text = DecompileMemberwise(decompiler, item.Name, e, sanitizer, format);
                    }
                    if (!failed && text.Contains(FailedMember, StringComparison.Ordinal))
                    {
                        var retry = retry_pointers(text, assemblyPath, assemblyDirectory, options, item.Name, sanitizer, format);
                        if (!ReferenceEquals(retry, text))
                        {
                            Interlocked.Increment(ref result.pointer_fallbacks);
                            text = retry;
                        }
                    }
                    if (MarkFailedMembers(ref text)) failed = true;
                    if (failed) Interlocked.Increment(ref errors);
                    string file = Path.Combine(targetDirectory, item.File);
                    Directory.CreateDirectory(Path.GetDirectoryName(file)!);
                    File.WriteAllText(file, text);
                    int done = Interlocked.Increment(ref processed);
                    if (options.Threads == 1 && (done == types.Count || source_progress_clock.ElapsedMilliseconds >= 200))
                    {
                        options.Progress?.Invoke(source_phase, done, types.Count);
                        source_progress_clock.Restart();
                    }
                }
            };
            if (OperatingSystem.IsBrowser()) write_types();
            else
            {
                var thread = new Thread(() => write_types(), 256 << 20);
                thread.Start();
                threads.Add(thread);
            }
        }
        foreach (Thread t in threads) t.Join();
        if (iteratorsKept != 0)
            log($"note:     {iteratorsKept} types written with their iterators as state machine classes: the C# decompiler's \"yield return\" for them could not advance");
        if (iteratorMethodsKept != 0)
            log($"note:     {iteratorMethodsKept} iterators written as the state machine class the compiler made of them: the C# decompiler's 'yield return' for them could not advance, or needed pointers");
        if (lambdaIteratorsKept != 0)
            log($"note:     {lambdaIteratorsKept} types have a lambda that creates an iterator's state machine itself (a pasted-in copy of the iterator's first statements); that class is written as well");
        if (closuresKept != 0)
            log($"note:     {closuresKept} types written with their lambdas and local functions as closure classes: a body named a closure class the C# decompiler left out");
        if (hiddenDeclared != 0)
            log($"note:     {hiddenDeclared} compiler-made types (state machines, closures) written out: the code names them and the C# decompiler had left them out");
        if (hiddenNamed != 0)
            log($"note:     {hiddenNamed} types in attributes named by the type itself: the C# decompiler had not found them by the name kept there");
        if (initializersMoved != 0)
            log($"note:     {initializersMoved} initializers that stood in constructors before the base class's constructor call written on their declarations");
        if (refLocalsGiven != 0)
            log($"note:     {refLocalsGiven} \"ref\" variables that are set on more than one way declared as referring to __Rewind.Unset<T>.Value first: C# has no declaration of one without a place");
        if (storageNamed != 0)
            log($"note:     {storageNamed} uses of an automatic property's storage written as the property (found by its accessor's code: its name does not say which property it belongs to)");
        lock (result)
        {
            result.Types += processed;
            result.source_expected += types.Count;
            result.TypesWithErrors += errors + (types.Count - processed);
        }
    }

    private static readonly bool NoClosureCheck = Environment.GetEnvironmentVariable("REWIND_NO_CLOSURE_CHECK") != null;
    private static readonly bool NoIteratorCheck = Environment.GetEnvironmentVariable("REWIND_NO_ITERATOR_CHECK") != null;
    private static readonly bool NoPrivateDetails = Environment.GetEnvironmentVariable("REWIND_NO_PRIVATE_DETAILS") != null;
    /// <summary>The whole type as state machines where one iterator is not fit, as it was before single methods could be kept.</summary>
    private static readonly bool NoSelectiveIterators = Environment.GetEnvironmentVariable("REWIND_NO_SELECTIVE_ITERATORS") != null;

    private sealed class pointer_fallback(IMethod marker, HashSet<int> failed_tokens) : ICSharpCode.Decompiler.IL.Transforms.IILTransform
    {
        public void Run(ICSharpCode.Decompiler.IL.ILFunction function, ICSharpCode.Decompiler.IL.Transforms.ILTransformContext context)
        {
            if (function.Method == null || !failed_tokens.Contains(System.Reflection.Metadata.Ecma335.MetadataTokens.GetToken(function.Method.MetadataToken))) return;
            foreach (var pointer in function.Descendants.OfType<ICSharpCode.Decompiler.IL.LdFtn>().ToArray())
            {
                if (pointer.Parent is ICSharpCode.Decompiler.IL.NewObj) continue;
                var call = new ICSharpCode.Decompiler.IL.Call(marker);
                call.Arguments.Add(new ICSharpCode.Decompiler.IL.LdStr("ldftn " + pointer.Method.FullName));
                pointer.ReplaceWith(call);
            }
        }
    }

    private static string retry_pointers(string text, string path, string directory, DecompileOptions options,
        FullTypeName type, NameSanitizer? sanitizer, CSharpFormattingOptions format)
    {
        if (!text.Contains(FailedMember, StringComparison.Ordinal) || !text.Contains("VisitLdFtn", StringComparison.Ordinal)) return text;
        try
        {
            var tokens = new HashSet<int>();
            foreach (var line in text.Split('\n'))
            {
                if (!line.TrimStart().StartsWith(FailedMember, StringComparison.Ordinal)) continue;
                int at = line.IndexOf("@06", StringComparison.Ordinal);
                if (at >= 0 && at + 9 <= line.Length && int.TryParse(line.AsSpan(at + 1, 8), System.Globalization.NumberStyles.HexNumber, null, out int token)) tokens.Add(token);
            }
            if (tokens.Count == 0) return text;
            var retry = NewDecompiler(path, directory, options.Language, options.StateMachines);
            var marker = retry.TypeSystem.MainModule.GetTypeDefinition(new FullTypeName("__Rewind"))?.Methods.FirstOrDefault(m => m.Name == "Opaque" && m.TypeParameters.Count == 1 && m.Parameters.Count == 1);
            if (marker == null) return text;
            var pointer = retry.TypeSystem.FindType(KnownTypeCode.IntPtr);
            retry.ILTransforms.Add(new pointer_fallback(marker.Specialize(new TypeParameterSubstitution(null, [pointer])), tokens));
            var tree = retry.DecompileType(type);
            sanitizer?.Apply(tree);
            var writer = new StringWriter();
            tree.AcceptVisitor(new CSharpOutputVisitor(writer, format));
            string alternative = writer.ToString();
            if (!alternative.Contains("ldftn ", StringComparison.Ordinal) || alternative.Contains(FailedMember, StringComparison.Ordinal)) return text;
            return alternative;
        }
        catch (Exception ex) when (ex is not OutOfMemoryException) { return text; }
    }

    private const string FailedMember = "// ILSpy could not decompile this member";

    /// <summary>
    /// A member the C# decompiler gave up on comes out as a body of comments: an empty method, which compiles and
    /// does nothing. That must not pass for recovered code, so the body is given the marker a gap has. True when
    /// there was such a member.
    /// </summary>
    private static bool MarkFailedMembers(ref string text)
    {
        if (!text.Contains(FailedMember, StringComparison.Ordinal)) return false;
        var sb = new StringBuilder(text.Length + 256);
        int at = 0;
        while (at < text.Length)
        {
            int end = text.IndexOf('\n', at);
            end = end < 0 ? text.Length : end + 1;
            ReadOnlySpan<char> line = text.AsSpan(at, end - at);
            ReadOnlySpan<char> trimmed = line.TrimStart();
            if (trimmed.StartsWith(FailedMember, StringComparison.Ordinal))
            {
                sb.Append(line[..(line.Length - trimmed.Length)]);
                sb.Append("__Rewind.Note(\"the C# decompiler could not write this member: its code is in the rebuilt assembly only\");");
                sb.Append(line.EndsWith("\r\n", StringComparison.Ordinal) ? "\r\n" : "\n");
            }
            sb.Append(line);
            at = end;
        }
        text = sb.ToString();
        return true;
    }

    /// <summary>
    /// When a whole type cannot be decompiled because one member trips the C# decompiler, decompile the members
    /// one by one so that a single bad method costs only itself.
    /// </summary>
    private static string DecompileMemberwise(CSharpDecompiler decompiler, FullTypeName name, Exception whole, NameSanitizer? sanitizer,
        CSharpFormattingOptions format)
    {
        var sb = new StringBuilder();
        sb.AppendLine($"// The C# decompiler could not process this type as a whole ({whole.GetType().Name}); members follow one by one.");
        try
        {
            ITypeDefinition? type = decompiler.TypeSystem.MainModule.GetTypeDefinition(name);
            if (type == null) return sb.AppendLine("// type not found").ToString();
            sb.AppendLine($"// {type.FullName}");
            foreach (IMember member in type.Members)
            {
                if (member.MetadataToken.IsNil) continue;
                try
                {
                    if (sanitizer == null) sb.AppendLine(decompiler.DecompileAsString(member.MetadataToken));
                    else
                    {
                        SyntaxTree tree = decompiler.Decompile(member.MetadataToken);
                        sanitizer.Apply(tree);
                        var writer = new StringWriter();
                        tree.AcceptVisitor(new CSharpOutputVisitor(writer, format));
                        sb.AppendLine(writer.ToString());
                    }
                }
                catch (Exception e)
                {
                    string reason = (e.InnerException ?? e).Message.Split('\n')[0];
                    sb.AppendLine($"// {member.Name}: not decompiled ({reason})");
                }
            }
        }
        catch (Exception e)
        {
            sb.AppendLine("// " + e.Message.Split('\n')[0]);
        }
        return sb.ToString();
    }
}
