using System.Diagnostics;
using System.IO.Compression;
using System.Reflection;
using System.Runtime.InteropServices.JavaScript;
using System.Runtime.Versioning;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Rewind.Analysis;
using Rewind.Analysis.Runtime;
using Rewind.Binary;
using Rewind.Input;
using Rewind.Metadata;
using Rewind.Model;
using Rewind.Output;

namespace Rewind.Web;

[SupportedOSPlatform("browser")]
public static partial class BrowserRecovery
{
    private const string engine_id = "bnm-rewind-full-analysis-11";
    private static readonly JsonSerializerOptions snapshot_options = new() { IncludeFields = true };
    public static void Main() { }

    [JSImport("progress", "rewind_host")]
    internal static partial void Progress(string message);

    [JSImport("progress_detail", "rewind_host")]
    internal static partial void ProgressDetail(string phase, int done, int total);

    [JSImport("method_start", "rewind_host")]
    internal static partial void report_method(int method_id, int done, int total);

    [JSImport("identity", "rewind_host")]
    internal static partial void Identity(string key, string label);

    [JSImport("launch", "rewind_host")]
    internal static partial void launch(int count, string binary_hash, string metadata_hash, bool method_shards, string snapshot, string recovery_totals);

    [JSImport("collect", "rewind_host")]
    internal static partial void collect(string summary, string report);

    private static HashSet<AssemblyModel>[] partition(AssemblyModel[] assemblies, int count)
    {
        var groups = Enumerable.Range(0, count).Select(_ => new HashSet<AssemblyModel>()).ToArray();
        var loads = new long[count];
        var weighted = assemblies.Select(a => (assembly: a, weight: 1L + a.Types.Sum(t => 3L + t.Methods.Length)));
        foreach (var item in weighted.OrderByDescending(x => x.weight))
        {
            int target = Array.IndexOf(loads, loads.Min());
            groups[target].Add(item.assembly);
            loads[target] += item.weight;
        }
        return groups;
    }

    [JSExport]
    public static byte[] finish_reports(string summary, string report)
    {
        using var buffer = new MemoryStream();
        using (var zip = new ZipArchive(buffer, ZipArchiveMode.Create, true))
        {
            using (var writer = new StreamWriter(zip.CreateEntry("recovery-summary.json", CompressionLevel.Fastest).Open())) writer.Write(summary);
            using (var writer = new StreamWriter(zip.CreateEntry("recovery-report.tsv", CompressionLevel.Fastest).Open())) writer.Write(report);
        }
        return buffer.ToArray();
    }

    [JSExport]
    public static string list_assemblies(byte[] metadata)
    {
        if (metadata.Length > 64 << 20 || !MetadataFile.HasMagic(metadata)) throw new InvalidDataException("Invalid IL2CPP metadata");
        int major = MetadataFile.ReadMajorVersion(metadata);
        int[] layouts = major is >= 108 and <= 112 ? [major * 100] : MetaVersion.Candidates(major);
        foreach (int layout in layouts)
        {
            try
            {
                return JsonSerializer.Serialize(MetadataFile.assembly_names(metadata, layout).Order(StringComparer.OrdinalIgnoreCase));
            }
            catch (MetadataFormatException) { }
        }
        throw new InvalidDataException($"Unsupported or invalid metadata layout v{major}");
    }

    [JSImport("request_batch", "rewind_host")]
    internal static partial Task<string> request_batch();

    [JSImport("read_helpers", "rewind_host")]
    internal static partial Task<string> read_helpers(string key);

    [JSImport("save_helpers", "rewind_host")]
    internal static partial Task<string> save_helpers(string key, string value);

    private sealed record helper_cache(string key, Dictionary<ulong, HelperInfo> helpers, ulong[] no_return, string source, int kinds, bool exact);
    private static byte[]? pending_output;

    [JSExport]
    public static byte[] take_output()
    {
        var bytes = pending_output ?? throw new InvalidDataException("Missing analysis output");
        pending_output = null;
        return bytes;
    }

    [JSExport]
    public static async Task<int> Recover(byte[] binary, byte[] metadata, byte[] version_head, string unity_text, string assembly_name, string type_filter, string mode, string known_key, int count, int index, string binary_hash, string metadata_hash, string shared_snapshot)
    {
        if (binary.Length < 64 || binary.Length > 256 << 20 || metadata.Length < 64 || metadata.Length > 64 << 20)
            throw new InvalidDataException("Binary or metadata exceeds browser recovery limits");
        if (binary[0] != 0x7f || binary[1] != 'E' || binary[2] != 'L' || binary[3] != 'F' || binary[4] != 2 || binary[5] != 1 || binary[18] != 183 || binary[19] != 0)
            throw new InvalidDataException("Expected standard little-endian ARM64 ELF");
        if (metadata[0] != 0xaf || metadata[1] != 0x1b || metadata[2] != 0xb1 || metadata[3] != 0xfa)
            throw new InvalidDataException("Expected standard unmodified IL2CPP metadata");
        if (version_head.Length > 4096) throw new InvalidDataException("Invalid version carrier");
        UnityVersion unity;
        if (string.IsNullOrWhiteSpace(unity_text))
        {
            if (InputResolver.ScanForUnityVersion(version_head) is not { } detected)
                throw new InvalidDataException("Unity version could not be detected from the APK. Enter the version from the matching build.");
            unity = detected;
        }
        else if (!UnityVersion.TryParse(unity_text.Trim(), out unity)) throw new InvalidDataException("Expected Unity version like 2021.3.21f1");
        unity_text = unity.ToString();
        type_filter = type_filter.Trim();
        if (assembly_name.Length > 65536 || type_filter.Length > 512 || mode is not ("fast" or "full" or "turbo" or "dump")) throw new InvalidDataException("Invalid recovery scope or mode");
        var names_requested = assembly_name.Split(',', StringSplitOptions.TrimEntries)
            .Select(name => name.EndsWith(".dll", StringComparison.OrdinalIgnoreCase) ? name[..^4] : name)
            .ToHashSet(StringComparer.OrdinalIgnoreCase);
        if (names_requested.Any(name => name.Length is 0 or > 256) || names_requested.Count > 1 && names_requested.Contains("*"))
            throw new InvalidDataException("Select named assemblies or * for all");
        assembly_name = string.Join(",", names_requested.Order(StringComparer.OrdinalIgnoreCase));
        bool fast = mode != "full";
        bool all = assembly_name == "*";
        Progress($"Input Unity: {unity_text}; {mode} recovery");
        ProgressDetail("fingerprint", 0, 2);
        if (binary_hash.Length == 0) binary_hash = Convert.ToHexString(SHA256.HashData(binary));
        ProgressDetail("fingerprint", 1, 2);
        if (metadata_hash.Length == 0) metadata_hash = Convert.ToHexString(SHA256.HashData(metadata));
        ProgressDetail("fingerprint", 2, 2);
        string scope = JsonSerializer.Serialize(new[]{engine_id, binary_hash, metadata_hash, unity_text, assembly_name.ToUpperInvariant(), type_filter.ToUpperInvariant(), mode});
        string key = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(scope)));
        string label = $"Unity {unity_text} · {assembly_name} · {mode} · {binary_hash[..12]}";
        Identity(key, label);
        pending_output = null;
        if (key == known_key) return 0;
        var timings = new Dictionary<string, long>();
        var clock = Stopwatch.StartNew();
        string working = "/tmp/rewind-work";
        Directory.CreateDirectory(working);
        string signatures = Path.Combine(working, "signatures");
        Directory.CreateDirectory(signatures);
        try
        {
            var resources = Assembly.GetExecutingAssembly();
            string helper_key = string.Join("/", engine_id, binary_hash, metadata_hash, unity_text);
            helper_cache? cached = null;
            if (mode != "dump" && shared_snapshot.Length == 0)
            {
                string raw = await read_helpers(helper_key);
                if (raw.Length is > 0 and <= 4194304)
                {
                    try
                    {
                        var entry = JsonSerializer.Deserialize<helper_cache>(raw, snapshot_options);
                        if (entry?.key == helper_key && entry.helpers is { Count: > 0 } && entry.no_return != null &&
                            entry.helpers.All(pair => pair.Value != null && Enum.IsDefined(pair.Value.Kind)) &&
                            entry.kinds == entry.helpers.Values.Select(v => v.Kind).Distinct().Count()) cached = entry;
                    }
                    catch (JsonException) { }
                }
            }
            if (mode != "dump" && shared_snapshot.Length == 0 && cached == null) foreach (string name in resources.GetManifestResourceNames())
            {
                if (!name.EndsWith(".sig")) continue;
                using Stream input = resources.GetManifestResourceStream(name)!;
                using Stream output = File.Create(Path.Combine(signatures, name));
                input.CopyTo(output);
            }
            Progress("Reading standard IL2CPP files");
            NativeImage image = NativeImage.Load(binary, "libil2cpp.so");
            if (image.Arch != CpuArch.Arm64 || image.Format != ImageFormat.Elf) throw new InvalidDataException("Expected Android ARM64 ELF");
            Il2CppModel model = Il2CppModel.Load(image, metadata, unity, Progress);
            preanalysis_snapshot? snapshot = shared_snapshot.Length == 0 ? null : JsonSerializer.Deserialize<preanalysis_snapshot>(shared_snapshot, snapshot_options);
            if (snapshot != null && snapshot.key != key) throw new InvalidDataException("Worker analysis snapshot mismatch");
            int requested = Math.Clamp(count, 1, 128);
            var scope_assemblies = model.Assemblies.Where(a => all || names_requested.Contains(a.Name)).ToArray();
            if (scope_assemblies.Length == 0) throw new InvalidDataException("Assembly not found in metadata");
            var scope_set = scope_assemblies.ToHashSet();
            if (!all)
            {
                names_requested.ExceptWith(scope_assemblies.Select(a => a.Name));
                if (names_requested.Count != 0) throw new InvalidDataException("Unknown assemblies: " + string.Join(", ", names_requested));
            }
            string output_dir = Path.Combine(working, "output");
            if (mode == "dump")
            {
                if (type_filter.Length != 0) throw new InvalidDataException("Clear the type filter to export complete assemblies.");
                Directory.CreateDirectory(output_dir);
                Progress("Writing dump.cs");
                new DumpWriter(model).Write(Path.Combine(output_dir, "dump.cs"), scope_set.Contains);
                Progress("Building dummy DLLs");
                var emitter = new AssemblyEmitter(model);
                emitter.Build();
                var written = emitter.Write(Path.Combine(output_dir, "DummyDll"), (done, total) => ProgressDetail("dummy_dlls", done, total), scope_set.Contains);
                if (written.Count != scope_assemblies.Length) throw new InvalidDataException("Incomplete dummy DLL export. " + string.Join(" ", emitter.Warnings.TakeLast(3)));
                var types = scope_assemblies.SelectMany(a => a.Types).ToArray();
                var dump_summary = new
                {
                    engine_id, key, label, binary_hash, metadata_hash, unity = unity_text, assembly = assembly_name,
                    type_filter, mode, metadata_version = model.Version / 100, assemblies_written = written.Count,
                    type_count = types.Length, method_count = types.Sum(t => t.Methods.Length), warnings = emitter.Warnings,
                    note = "Metadata declarations and placeholder DLLs only. No method bodies were recovered."
                };
                File.WriteAllText(Path.Combine(output_dir, "recovery-summary.json"), JsonSerializer.Serialize(dump_summary, snapshot_options));
                return package_output(output_dir, 1);
            }
            bool matches(TypeDef type) => type.FullName.Contains(type_filter, StringComparison.OrdinalIgnoreCase);
            var filtered = type_filter.Length == 0 ? null : scope_assemblies.SelectMany(a => a.Types).Where(matches).ToHashSet();
            if (filtered?.Count == 0) throw new InvalidDataException("Type filter matched no types in the selected assemblies");
            var assembly_weights = scope_assemblies.Select(a => a.Types.Sum(t => filtered == null || filtered.Contains(t) ? 3L + t.Methods.Length : 0L)).ToArray();
            bool method_shards = snapshot?.method_shards ?? (!all || scope_assemblies.Length == 1 ||
                (requested > 1 && assembly_weights.Max() > Math.Max(32L, assembly_weights.Sum() * 2 / requested)));
            int method_count = scope_assemblies.Sum(a => a.Types.Where(t => filtered == null || filtered.Contains(t)).Sum(t => t.Methods.Length));
            count = method_shards ? Math.Min(requested, Math.Max(1, (method_count + 31) / 32)) : Math.Min(requested, scope_assemblies.Length);
            if (index < 0 || index >= count) throw new InvalidDataException("Invalid worker index");
            var assembly_groups = count > 1 && !method_shards ? partition(scope_assemblies, count) : null;
            var owned = assembly_groups?[index];
            bool selected(AssemblyModel a) => owned?.Contains(a) ?? scope_set.Contains(a);
            if (!model.Assemblies.Any(selected)) throw new InvalidDataException("Assembly not found in metadata");
            timings["model_ms"] = clock.ElapsedMilliseconds; clock.Restart();
            ProgressDetail("signatures", 0, 1);
            DiscoveredHelpers found;
            if (snapshot == null && cached == null)
            {
                long first = 0, second = 0;
                void detail(string phase, int done, int total)
                {
                    if (phase == "role_census_1" || phase == "role_census_2")
                    {
                        if (done == 0)
                        {
                            if (phase == "role_census_1") first = clock.ElapsedMilliseconds;
                            else second = clock.ElapsedMilliseconds;
                        }
                        if (done == total) timings[phase + "_ms"] = clock.ElapsedMilliseconds - (phase == "role_census_1" ? first : second);
                    }
                    ProgressDetail(phase, done, total);
                }
                found = HelperDiscovery.Discover(model, Directory.EnumerateFiles(signatures, "*.sig"), Progress, detail);
                var entry = new helper_cache(helper_key, found.Helpers.ByAddress.ToDictionary(k => k.Key, k => k.Value),
                    found.Context.NoReturn.ToArray(), found.Source, found.Kinds, found.ExactVersion);
                await save_helpers(helper_key, JsonSerializer.Serialize(entry, snapshot_options));
            }
            else
            {
                var helpers = new RuntimeHelpers();
                foreach (var (address, info) in cached?.helpers ?? snapshot!.helpers) helpers.Add(address, info);
                var context = new ModelCodeContext(model);
                context.NoReturn.UnionWith(cached?.no_return ?? snapshot!.no_return);
                found = new DiscoveredHelpers(helpers, context, cached?.source ?? snapshot!.source, cached?.kinds ?? snapshot!.kinds, cached?.exact ?? snapshot!.exact);
                Progress(cached != null ? "Loaded saved runtime helpers" : "Reusing shared runtime signatures");
            }
            ProgressDetail("signatures", 1, 1);
            timings["helpers_ms"] = clock.ElapsedMilliseconds; clock.Restart();
            Progress($"Input Unity: {unity_text}; runtime helpers: {found.Kinds}; exact signature: {found.ExactVersion}");
            ProgressDetail("program_analysis", 0, 1);
            var program = new ProgramAnalysis(model, found.Helpers, found.Context, Progress, full_copies: !fast, snapshot: snapshot?.program, detail: ProgressDetail) { direct_bodies = mode == "turbo" };
            ProgressDetail("program_analysis", 1, 1);
            timings["program_ms"] = clock.ElapsedMilliseconds; clock.Restart();
            int[][] recovery_plan;
            if (snapshot != null)
            {
                recovery_plan = snapshot.recovery_plan;
                if (recovery_plan == null || recovery_plan.Length != count || recovery_plan.Any(g => g == null))
                    throw new InvalidDataException("Invalid recovery plan");
            }
            else
            {
                var assembly_owners = new Dictionary<AssemblyModel, int>();
                if (assembly_groups != null)
                    for (int worker = 0; worker < count; worker++)
                        foreach (var assembly in assembly_groups[worker]) assembly_owners.Add(assembly, worker);
                recovery_plan = Decompiler.plan_recovery(model, program, scope_set.Contains,
                    filtered == null ? null : filtered.Contains, count, assembly_owners.Count == 0 ? null : a => assembly_owners[a]);
            }
            var seen_methods = new byte[model.Methods.Length];
            foreach (var group in recovery_plan)
                foreach (int id in group)
                {
                    if ((uint)id >= (uint)seen_methods.Length || seen_methods[id] != 0) throw new InvalidDataException("Invalid or overlapping recovery plan");
                    seen_methods[id] = 1;
                }
            if (index == 0 && count > 1 && snapshot == null)
            {
                string shared = JsonSerializer.Serialize(new preanalysis_snapshot(key, method_shards, found.Helpers.ByAddress.ToDictionary(p => p.Key, p => p.Value),
                    found.Context.NoReturn.ToArray(), found.Source, found.Kinds, found.ExactVersion, program.export_snapshot(), recovery_plan), snapshot_options);
                launch(count, binary_hash, metadata_hash, method_shards, shared, JsonSerializer.Serialize(recovery_plan.Select(g => g.Length).ToArray()));
                timings["share_program_ms"] = clock.ElapsedMilliseconds; clock.Restart();
            }
            bool queued = method_shards && count > 1;
            async Task<int[]> next_batch()
            {
                var ids = JsonSerializer.Deserialize<int[]>(await request_batch()) ?? throw new InvalidDataException("Missing batch");
                if (ids.Any(id => (uint)id >= seen_methods.Length || seen_methods[id] == 0)) throw new InvalidDataException("Unknown method ID");
                return ids;
            }
            DecompileResult result = await Decompiler.run_async(model, program, new DecompileOptions
            {
                OutputDirectory = output_dir,
                Assemblies = selected,
                MethodTypes = filtered == null ? null : filtered.Contains,
                SourceTypeFilter = type_filter.Length == 0 ? null : type_filter,
                Threads = 1,
                WriteSource = count == 1,
                shard_count = method_shards ? count : 1,
                shard_index = method_shards ? index : 0,
                recovery_methods = queued ? [] : recovery_plan[index],
                request_batch = queued ? next_batch : null,
                global_total = recovery_plan.Sum(g => g.Length),
                profile_methods = true,
                marker_assemblies = method_shards && count > 1 && index == 0 ? recovery_plan.SelectMany(g => g).Select(m => model.Methods[m].DeclaringType.Assembly.Index).Distinct().ToArray() : null,
                export_filter = count == 1 || method_shards ? null : selected,
                export_shard_only = count > 1 && method_shards && index != 0,
                StateMachines = fast,
                FastSource = fast,
                Log = Progress,
                method_start = report_method,
                Progress = ProgressDetail
            });
            timings["recover_and_export_ms"] = clock.ElapsedMilliseconds;
            foreach (var (phase, elapsed) in result.phase_timings) timings[phase] = elapsed;
            if (count > 1 && (!method_shards || index == 0))
            {
                var wanted = model.Assemblies.Where(selected).Select(a => a.ImageName.EndsWith(".dll", StringComparison.OrdinalIgnoreCase) ? a.ImageName : a.ImageName + ".dll").ToArray();
                var written = result.AssembliesWritten.Select(Path.GetFileName).ToHashSet(StringComparer.OrdinalIgnoreCase);
                if (!wanted.All(written.Contains)) throw new InvalidDataException("Incomplete worker output");
            }
            if ((!method_shards || index == 0) && result.AssembliesWritten.Count == 0 || (count == 1 && result.Types == 0)) throw new InvalidDataException("Recovery produced no source or assemblies");
            if (count == 1 && (result.source_unreadable != 0 || result.Types != result.source_expected))
                throw new InvalidDataException("Incomplete C# source output");
            string dll_name(AssemblyModel a) => a.ImageName.EndsWith(".dll", StringComparison.OrdinalIgnoreCase) ? a.ImageName : a.ImageName + ".dll";
            var names = owned?.Select(dll_name).ToHashSet(StringComparer.OrdinalIgnoreCase);
            if (names != null && !names.IsSubsetOf(result.AssembliesWritten.Select(f => Path.GetFileName(f)!)))
                throw new InvalidDataException("Incomplete worker output");
            var source_scope = method_shards && index != 0 ? Array.Empty<AssemblyModel>() : model.Assemblies.Where(selected).ToArray();
            string summary = JsonSerializer.Serialize(new
            {
                engine_id,
                key,
                label,
                binary_hash,
                metadata_hash,
                unity = unity_text,
                assembly = assembly_name,
                type_filter,
                mode,
                runtime_helpers = found.Kinds,
                helper_cache_hit = cached != null,
                dynamic_batches = queued,
                assigned_ids = queued ? result.assigned_ids : null,
                stage_totals = result.stage_totals.details(),
                slow_methods = result.slowest.UnorderedItems.Select(x => x.Element).OrderByDescending(x => x.elapsed_ms).ToArray(),
                exact_runtime_signature = found.ExactVersion,
                planned_methods = recovery_plan.Sum(group => group.Length),
                method_set = Convert.ToHexString(SHA256.HashData(seen_methods)),
                ordinary_methods = result.Methods,
                ordinary_gap_free = result.Clean,
                ordinary_with_gaps = result.WithGaps,
                ordinary_stubs = result.NotEmitted + result.Crashed,
                generic_shared = result.GenericShared,
                generic_gap_free = result.GenericClean,
                generic_with_gaps = result.GenericWithGaps,
                assemblies_written = result.AssembliesWritten.Count,
                source_assemblies = source_scope.ToDictionary(dll_name, a => a.Name),
                source_weights = source_scope.ToDictionary(dll_name, a => Math.Max(1L, a.Types.Sum(t => filtered == null || filtered.Contains(t) ? 3L + t.Methods.Length : 0L))),
                source_counts = source_scope.ToDictionary(dll_name, a => 1 + a.Types.Count(t => t.DeclaringType == null)),
                emitted_tokens = result.emitted_tokens,
                source_types = result.Types,
                source_expected = result.source_expected,
                source_types_with_errors = result.TypesWithErrors,
                source_pointer_fallbacks = result.pointer_fallbacks,
                timings,
                note = mode == "turbo" ? "Turbo uses Fast mode without cross-method inline reconstruction. More low-level expressions and gaps are possible. Gap-free does not imply semantic equivalence." : fast ? "Fast mode omits optional native copy matching and high-level state-machine/closure reconstruction; more gaps or lower-level code are possible. Gap-free is not a semantic-equivalence guarantee." : "Gap-free is not a semantic-equivalence guarantee."
            }, new JsonSerializerOptions { WriteIndented = count == 1 });
            if (count > 1) collect(summary, File.ReadAllText(Path.Combine(output_dir, "recovery-report.tsv")));
            else File.WriteAllText(Path.Combine(output_dir, "recovery-summary.json"), summary);
            return package_output(output_dir, count);
        }
        finally
        {
            if (Directory.Exists(working)) Directory.Delete(working, true);
        }
    }
    private static int package_output(string output_dir, int count)
    {
        Progress("Packaging output files");
        var files = Directory.EnumerateFiles(output_dir, "*", SearchOption.AllDirectories)
            .Where(f => count == 1 || Path.GetDirectoryName(f) != output_dir).Order().ToArray();
        using var buffer = new MemoryStream();
        ProgressDetail("zip_files", 0, files.Length);
        using (var zip = new ZipArchive(buffer, ZipArchiveMode.Create, true))
        {
            for (int i = 0; i < files.Length; i++)
            {
                string file = files[i];
                var entry = zip.CreateEntry(Path.GetRelativePath(output_dir, file).Replace('\\', '/'), CompressionLevel.Fastest);
                using (Stream src = File.OpenRead(file)) using (Stream dest = entry.Open()) src.CopyTo(dest);
                if (i % 256 == 0 || i + 1 == files.Length) ProgressDetail("zip_files", i + 1, files.Length);
            }
        }
        pending_output = buffer.ToArray();
        return pending_output.Length;
    }

    private const string merge_directory = "/tmp/rewind-merge";
    private const string source_directory = "/tmp/rewind-source";

    private static void unpack_assemblies(byte[] bytes, string directory)
    {
        Directory.CreateDirectory(directory);
        using var buffer = new MemoryStream(bytes, false);
        using var zip = new ZipArchive(buffer, ZipArchiveMode.Read);
        foreach (var entry in zip.Entries)
        {
            if (!entry.FullName.StartsWith("assemblies/", StringComparison.Ordinal)) continue;
            string name = entry.FullName["assemblies/".Length..];
            if (!OutputNames.IsSafeComponent(name) || !name.EndsWith(".dll", StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("Invalid recovered assembly filename");
            using var input = entry.Open();
            using var output = File.Create(Path.Combine(directory, name));
            input.CopyTo(output);
        }
    }

    private static byte[] package_directory(string directory, string prefix, string phase)
    {
        using var buffer = new MemoryStream();
        var files = Directory.EnumerateFiles(directory, "*", SearchOption.AllDirectories).Order().ToArray();
        ProgressDetail(phase, 0, files.Length);
        using (var zip = new ZipArchive(buffer, ZipArchiveMode.Create, true))
        {
            for (int i = 0; i < files.Length; i++)
            {
                var entry = zip.CreateEntry(prefix + Path.GetRelativePath(directory, files[i]).Replace('\\', '/'), CompressionLevel.Fastest);
                using (var input = File.OpenRead(files[i])) using (var output = entry.Open()) input.CopyTo(output);
                if (i % 128 == 0 || i + 1 == files.Length) ProgressDetail(phase, i + 1, files.Length);
            }
        }
        return buffer.ToArray();
    }

    [JSExport]
    public static void start_merge(byte[] base_zip)
    {
        if (Directory.Exists(merge_directory)) Directory.Delete(merge_directory, true);
        Directory.CreateDirectory(merge_directory);
        unpack_assemblies(base_zip, Path.Combine(merge_directory, "base"));
    }

    [JSExport]
    public static void add_shard(int index, byte[] bytes, string tokens)
    {
        if (index <= 0 || index >= 128) throw new InvalidDataException("Invalid shard index");
        string path = Path.Combine(merge_directory, index.ToString());
        Directory.CreateDirectory(path);
        unpack_assemblies(bytes, path);
        File.WriteAllText(Path.Combine(path, "tokens.json"), tokens);
    }

    [JSExport]
    public static byte[] finish_merge(int count, string base_tokens)
    {
        string base_directory = Path.Combine(merge_directory, "base");
        try
        {
            var base_map = JsonSerializer.Deserialize<Dictionary<string, int[]>>(base_tokens) ?? throw new InvalidDataException("Invalid merge manifest");
            var peers = Enumerable.Range(1, count - 1).Select(i =>
            {
                string directory = Path.Combine(merge_directory, i.ToString());
                return (directory, tokens: JsonSerializer.Deserialize<Dictionary<string, int[]>>(File.ReadAllText(Path.Combine(directory, "tokens.json")))
                    ?? throw new InvalidDataException("Invalid shard manifest"));
            }).ToArray();
            var names = peers.SelectMany(p => p.tokens.Keys).Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
            int total_methods = peers.Sum(p => p.tokens.Values.Sum(tokens => tokens.Length));
            ProgressDetail("merge_methods", 0, total_methods);
            int done = 0;
            foreach (string name in names)
            {
                if (!OutputNames.IsSafeComponent(name)) throw new InvalidDataException("Invalid shard name");
                var seen = new HashSet<int>(base_map.GetValueOrDefault(name) ?? []);
                var streams = new List<(Stream assembly, int[] tokens)>();
                try
                {
                    foreach (var peer in peers)
                    {
                        if (!peer.tokens.TryGetValue(name, out var tokens)) continue;
                        if (tokens.Any(t => !seen.Add(t))) throw new InvalidDataException("Duplicate shard method");
                        streams.Add((File.OpenRead(Path.Combine(peer.directory, name)), tokens));
                    }
                    BodyShardMerge.merge(Path.Combine(base_directory, name), streams, () => { if (++done % 64 == 0 || done == total_methods) ProgressDetail("merge_methods", done, total_methods); });
                }
                finally { foreach (var stream in streams) stream.assembly.Dispose(); }

            }
            return package_directory(base_directory, "assemblies/", "zip_assemblies");
        }
        finally { if (Directory.Exists(merge_directory)) Directory.Delete(merge_directory, true); }
    }

    [JSExport]
    public static byte[] source_shard(byte[] assemblies_zip, string assignments, string type_filter, string mode)
    {
        if (Directory.Exists(source_directory)) Directory.Delete(source_directory, true);
        Directory.CreateDirectory(source_directory);
        var clock = Stopwatch.StartNew();
        try
        {
            string assemblies = Path.Combine(source_directory, "assemblies"), output = Path.Combine(source_directory, "src");
            Directory.CreateDirectory(output);
            unpack_assemblies(assemblies_zip, assemblies);
            var tasks = JsonSerializer.Deserialize<source_assignment[]>(assignments) ?? throw new InvalidDataException("Invalid source assignments");
            int types = 0, errors = 0, expected = 0, done = 0, fallbacks = 0;
            ProgressDetail("source_assemblies", 0, tasks.Length);
            foreach (var task in tasks)
            {
                if (!OutputNames.IsSafeComponent(task.file) || !OutputNames.IsSafeComponent(task.name))
                    throw new InvalidDataException("Invalid source scope");
                var res = Decompiler.WriteSourceAgain(Path.Combine(assemblies, task.file), Path.Combine(output, task.name), new DecompileOptions
                {
                    Threads = 1, SourceTypeFilter = type_filter.Length == 0 ? null : type_filter,
                    source_count = task.count, source_index = task.index,
                    StateMachines = mode != "full", FastSource = mode != "full", Progress = ProgressDetail, Log = Progress
                });
                if (res.source_unreadable != 0 || res.Types != res.source_expected) throw new InvalidDataException("Incomplete C# source shard: " + task.file);
                fallbacks += res.pointer_fallbacks; types += res.Types; errors += res.TypesWithErrors; expected += res.source_expected;
                ProgressDetail("source_assemblies", ++done, tasks.Length);
            }
            collect(JsonSerializer.Serialize(new { source_types = types, source_expected = expected, source_types_with_errors = errors, source_pointer_fallbacks = fallbacks, source_ms = clock.ElapsedMilliseconds }), "");
            return package_directory(output, "src/", "zip_source");
        }
        finally { if (Directory.Exists(source_directory)) Directory.Delete(source_directory, true); }
    }

    public sealed record preanalysis_snapshot(string key, bool method_shards, Dictionary<ulong, HelperInfo> helpers, ulong[] no_return, string source, int kinds, bool exact, ProgramAnalysis.analysis_snapshot program, int[][] recovery_plan);

    public sealed record source_assignment(string file, string name, int count, int index);
}
