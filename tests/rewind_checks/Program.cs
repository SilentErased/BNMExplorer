using System.Buffers.Binary;
using Rewind.Binary;
using Rewind.IO;
using Rewind.Model;
using Rewind.Output;

if (args is ["--compare", var old_zip, var new_zip])
{
    try { recovery_comparison.compare(old_zip, new_zip); }
    catch (Exception error) when (error is InvalidDataException or IOException or KeyNotFoundException or System.Text.Json.JsonException or BadImageFormatException)
    {
        Console.Error.WriteLine(error.Message);
        Environment.ExitCode = 1;
    }
    return;
}

static void check(bool passed, string name)
{
    if (!passed) throw new Exception(name);
}
check(NameSanitizer.IsLegal("Игрок_2") && NameSanitizer.IsLegal("東京") && NameSanitizer.IsLegal("Iİıi"), "Unicode identifiers");
check(!NameSanitizer.IsLegal("2Data") && !NameSanitizer.IsLegal("bad name"), "invalid identifiers");
check(CSharpFormat.Constant(0.125f) == "0.125f" && CSharpFormat.Constant(-12.5) == "-12.5", "culture independent literals");
check(CSharpFormat.Literal("a\nb").Contains("\\n"), "escaped newline");
static void rejected(Action action, string name)
{
    try { action(); } catch (InvalidDataException) { return; }
    throw new Exception(name);
}
foreach (int version in new[] { 3900, 10600, 10700 })
{
    var layout = Rewind.Analysis.Runtime.KlassLayout.For(version, 8);
    int interfaces = version == 3900 ? 176 : 152;
    check(layout.Fields == 128 && layout.InterfaceOffsets == interfaces, $"interface table layout {version}");
    check(layout.StaticFields == interfaces + 8 && layout.RgctxData == interfaces + 16, $"static and generic data {version}");
    check(layout.TypeHierarchy == interfaces + 24 && layout.CctorFinished == 228, $"class initialization layout {version}");
    check(layout.InstanceSize == 248 && layout.Rank == 306 && layout.VTable == 312, $"class tail {version}");
}
static byte[] metadata_fixture(int major)
{
    int sections = major >= 112 ? 45 : major >= 108 ? 41 : 32;
    int header = 8 + sections * 12;
    int image_slot = major >= 112 ? 23 : 21;
    int image_size = major >= 112 ? 61 : major >= 108 ? 48 : major >= 105 ? 31 : 34;
    int type_size = major >= 106 ? 60 : major == 105 ? 63 : 66;
    var buffer = new byte[header+512];
    int at = header;
    void put(int position, int value) => BinaryPrimitives.WriteInt32LittleEndian(buffer.AsSpan(position), value);
    put(0, unchecked((int)0xfab11baf));
    put(4, major);
    for (int i=0; i<sections; i++)
    {
        int size = i == 2 ? 10 : i == image_slot ? image_size : i == image_slot + 1 ? 68 :
            i == 19 && major < 108 ? type_size : i == 14 && major < 108 ? (major >= 106 ? 8 : 16) : 0;
        put(8 + i*12, at);
        put(12 + i*12, size);
        put(16 + i*12, size > 0 ? 1 : 0);
        if (i == 2) "Game.dll\0\0"u8.CopyTo(buffer.AsSpan(at));
        if (i == image_slot) put(at+9, 1);
        if (i == image_slot + 1) put(at+20, 9);
        if (i == 19 && major < 108)
        {
            buffer[at+20]=255;
            buffer[at+25]=255;
            put(at+size-4,0x02000001);
        }
        if (i == 14 && major is 106 or 107)
        {
            buffer[at+4]=3;
            buffer[at+6]=1;
            buffer[at+7]=6;
        }
        at += size;
    }
    return buffer[..at];
}
foreach (int major in Enumerable.Range(104,9))
{
    var data=metadata_fixture(major);
    var names=Rewind.Metadata.MetadataFile.assembly_names(data, major*100);
    check(names.Length==1 && names[0]=="Game", $"assembly picker v{major}");
    if (major < 108)
    {
        var parsed=Rewind.Metadata.MetadataFile.Parse(data, major*100);
        check(parsed.Types[0].GenericContainerIndex==-1 && parsed.Types[0].Token==0x02000001, $"compact type v{major}");
        if (major >= 106)
        {
            var generic=parsed.GenericContainers[0];
            check(generic.TypeArgc==3 && generic.IsMethod==1 && generic.GenericParameterStart==6 && parsed.Types[0].FieldStart==-1, "compact generic");
        }
    }
    else check(Rewind.Metadata.MetaVersion.Candidates(major).Length==0, "picker only");
    BinaryPrimitives.WriteInt32LittleEndian(data.AsSpan(8),0);
    try { Rewind.Metadata.MetadataFile.assembly_names(data, major*100); throw new Exception("Invalid header accepted"); }
    catch (Rewind.Metadata.MetadataFormatException) { }
}
const int recovery_total = 96777;
var recovery_items = Enumerable.Range(0, recovery_total).Select(i => (method: i, assembly: i < 81000 ? 0 : 1 + i / 500, weight: 64L + i % 743)).ToArray();
foreach (int workers in new[] { 1, 2, 4, 8, 16, 32, 64, 128 })
{
    var plan = recovery_partition.assign(recovery_items, workers);
    check(plan.Length == workers && plan.Sum(g => g.Length) == recovery_total, "fixed recovery total");
    check(plan.SelectMany(g => g).Order().SequenceEqual(Enumerable.Range(0, recovery_total)), "disjoint complete recovery assignment");
    check(plan.SelectMany(g => g).SequenceEqual(recovery_partition.assign(recovery_items, workers).SelectMany(g => g)), "deterministic recovery assignment");
}
rejected(() => recovery_partition.assign(new[] { (1, 0, 64L), (1, 1, 64L) }, 2), "duplicate method rejected");
var scan_items = Enumerable.Range(0, 130).ToArray();
var scan_updates = new List<(string phase, int done, int total)>();
int scanned = 0;
foreach (int item in Rewind.Analysis.Runtime.scan_progress.track(scan_items, "test_scan", (phase, done, total) =>
{
    check(done == scanned && total == scan_items.Length, "reported completed scan units");
    scan_updates.Add((phase, done, total));
}))
{
    check(item == scanned++, "scan order");
    if (item % 2 == 0) continue;
}
check(scan_updates.Select(p => p.done).SequenceEqual(new[] { 0, 64, 128, 130 }), "scan progress cadence and completion");
check(scan_updates.All(p => p.phase == "test_scan"), "scan phase identity");
check(Rewind.Analysis.Runtime.scan_progress.track(scan_items, "test_scan", null).SequenceEqual(scan_items), "scan without callback");
var block = new ByteBlock(new byte[8]);
check(block.InRange(0, 8), "full range");
check(block.InRange(8, 0), "empty end range");
check(!block.InRange(long.MaxValue, 1), "offset overflow");
check(!block.InRange(3, long.MaxValue), "length overflow");
check(!block.InRange(-1, 2), "negative offset");
check(!block.InRange(0, -1), "negative length");
check(!block.InRange(8, 1), "end overrun");
foreach (string name in new[] {"../outside", "a/b", "a\\b", "..", "CON", "COM1.dll", "X:", "dot.", "test "})
    check(!OutputNames.IsSafeComponent(name), "unsafe output component");
check(OutputNames.IsSafeComponent("Assembly-CSharp.dll"), "normal assembly");
rejected(() => OutputNames.Validate(new[] {new AssemblyModel {Name="A",ImageName="Example.dll"}, new AssemblyModel {Name="B",ImageName="example.dll"}}), "case-insensitive collision");
var elf = new byte[52]; elf[4]=2; elf[5]=1;
rejected(() => new ElfImage(elf,"synthetic.so"), "truncated ELF64");
elf = new byte[64]; elf[4]=2; elf[5]=1;
BinaryPrimitives.WriteUInt16LittleEndian(elf.AsSpan(18),183);
BinaryPrimitives.WriteUInt64LittleEndian(elf.AsSpan(32),64);
BinaryPrimitives.WriteUInt16LittleEndian(elf.AsSpan(54),1);
BinaryPrimitives.WriteUInt16LittleEndian(elf.AsSpan(56),1);
rejected(() => new ElfImage(elf,"synthetic.so"), "invalid segment table");

var sketch = typeof(Rewind.Analysis.Runtime.CodeIndex).GetMethod("MakeSketch", System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Static)!;
static uint mix(uint h, uint value)
{
    h ^= value;
    h *= 0x9E3779B1;
    return h ^ (h >> 15);
}
static uint[] reference_sketch(List<uint> values)
{
    var smallest = new SortedSet<uint>();
    int width = Math.Min(3, values.Count);
    for (int i = 0; i + width <= values.Count; i++)
    {
        uint h = 0x1234567;
        for (int k = 0; k < width; k++) h = mix(h, values[i + k]);
        smallest.Add(h);
        if (smallest.Count > 64) smallest.Remove(smallest.Max);
    }
    return smallest.ToArray();
}
var random = new Random(5148);
foreach (int length in new[] { 0, 1, 2, 3, 10, 64, 65, 100, 1000, 10000 })
{
    var tokens = Enumerable.Range(0, length).Select(_ => (uint)random.Next(32)).ToList();
    check(((uint[])sketch.Invoke(null, new object[] { tokens })!).SequenceEqual(reference_sketch(tokens)), "fingerprint sketch equality");
}
var fixture = new fingerprint_fixture();
var cfg = Rewind.Analysis.Arm64.A64Cfg.Build(fixture, 0x1000);
check(cfg.Blocks.Count == 1 && cfg.Blocks[0].Instructions.Count == 5, "arm64 cfg");
var code_index = new Rewind.Analysis.Runtime.CodeIndex(fixture);
var function = code_index.Get(0x1000) ?? throw new Exception("ARM64 fingerprint fixture not decoded");
uint[] normalized = [0x90000000, 0x91000001, 0xf9400002, 0x94000000, 0xd65f03c0];
byte[] normalized_bytes = new byte[normalized.Length * 4];
for (int i = 0; i < normalized.Length; i++) BinaryPrimitives.WriteUInt32LittleEndian(normalized_bytes.AsSpan(i * 4, 4), normalized[i]);
check(function.Shallow.Hash == BitConverter.ToUInt64(System.Security.Cryptography.SHA256.HashData(normalized_bytes)), "ARM64 shallow fingerprint equivalence");
check(function.Names.SequenceEqual(new[] { "named_fixture", "import:test_import" }), "ARM64 ADRP names and import tracking");
check(function.Callees.SequenceEqual(new[] { 0x1100UL }), "ARM64 call target tracking");
Rewind.Analysis.Runtime.Fingerprint reference_deep(ulong address, int depth)
{
    var f = code_index.Get(address);
    if (f == null) return default;
    using var hash = System.Security.Cryptography.IncrementalHash.CreateHash(System.Security.Cryptography.HashAlgorithmName.SHA256);
    hash.AppendData(BitConverter.GetBytes(f.Shallow.Hash));
    hash.AppendData(BitConverter.GetBytes(f.Shallow.Length));
    foreach (string name in f.Names) { hash.AppendData(System.Text.Encoding.ASCII.GetBytes(name)); hash.AppendData(new byte[] { 0 }); }
    if (depth > 0) foreach (ulong callee in f.Callees)
    {
        var inner = reference_deep(callee, depth - 1);
        hash.AppendData(BitConverter.GetBytes(inner.Hash)); hash.AppendData(BitConverter.GetBytes(inner.Length));
    }
    return new(f.Shallow.Length, BitConverter.ToUInt64(hash.GetHashAndReset()));
}
for (int depth = 0; depth <= 4; depth++)
    check(code_index.Deep(0x1000, depth) == reference_deep(0x1000, depth), "deep fingerprint equivalence");
check(code_index.WithCallees(0x1000, new[] { reference_deep(0x1100, 0) }) == reference_deep(0x1000, 1), "changed callee fingerprint equivalence");
static T fixture_object<T>(params object[] args) => (T)Activator.CreateInstance(typeof(T), System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Instance, null, args, null)!;
var game_image = new fingerprint_image();
var game_metadata = fixture_object<Rewind.Metadata.MetadataFile>(new byte[256], 29, 2900);
var game_binary = fixture_object<Rewind.Runtime.Il2CppBinary>(game_image, 2900);
var game = new Il2CppModel(game_image, game_metadata, game_binary);
var shape_image = new fingerprint_image();
arm64_helpers.verify(new Il2CppModel(shape_image, game_metadata, fixture_object<Rewind.Runtime.Il2CppBinary>(shape_image, 2900)), shape_image.bytes);
var game_assembly = new AssemblyModel { Name = "Game", ImageName = "Game.dll" };
var game_type = new TypeDef { Name = "Sample", Assembly = game_assembly };
game_assembly.Types.Add(game_type);
game.Assemblies = [game_assembly];
game.Types = [game_type];
game.Methods = game_type.Methods = Enumerable.Range(0, 64).Select(id => new MethodDef
{
    Index = id, Name = "run_" + id, DeclaringType = game_type, Flags = 0x16,
    ReturnType = game.Sigs.Primitive(Rewind.Runtime.Il2CppTypeEnum.I4), Address = 0x1100
}).ToArray();
game.MethodsByAddress[0x1100] = game.Methods.ToList();
game_image.FunctionTable.Add(new FunctionRange(0x1100, 0x1108, 0));
game_image.FunctionTable.Add(new FunctionRange(0x1110, 0x1118, 0));
var helpers = new Rewind.Analysis.Runtime.RuntimeHelpers();
var original = new Rewind.Analysis.ProgramAnalysis(game, helpers, full_copies: true);
check(original.ExactCopies.Copies[0x1110].SequenceEqual(new ulong[] { 0x1100 }), "arm64 exact copy");
original.Defaults.Slots.Add(0x2020, game_type);
var options = new System.Text.Json.JsonSerializerOptions { IncludeFields = true };
var shared = System.Text.Json.JsonSerializer.Serialize(original.export_snapshot(), options);
var snapshot = System.Text.Json.JsonSerializer.Deserialize<Rewind.Analysis.ProgramAnalysis.analysis_snapshot>(shared, options)!;
var restored = new Rewind.Analysis.ProgramAnalysis(game, helpers, snapshot: snapshot);
check(restored.Klass.VTable > 0 && restored.Klass.VTable == original.Klass.VTable && restored.Defaults.Slots[0x2020] == game_type, "shared runtime layout");
check(restored.Resolve(0x1110).Methods.Count == 64, "shared exact copy");
foreach (int workers in new[] { 1, 2, 4, 8, 16 })
{
    var plan = Decompiler.plan_recovery(game, restored, a => a == game_assembly, null, workers, null);
    check(plan.SelectMany(x => x).Order().SequenceEqual(Enumerable.Range(0,64)), "same address distinct method ids");
}
var census_image = new fingerprint_image();
var census_game = new Il2CppModel(census_image, game_metadata, fixture_object<Rewind.Runtime.Il2CppBinary>(census_image, 2900));
census_game.MethodsByAddress[0x1000] = game.Methods.ToList();
census_game.MethodsByAddress[0x1110] = game.Methods.ToList();
census_image.FunctionTable.Add(new FunctionRange(0x1000, 0x1018, 0));
census_image.FunctionTable.Add(new FunctionRange(0x1100, 0x1108, 0));
census_image.FunctionTable.Add(new FunctionRange(0x1110, 0x1118, 0));
census_image.FunctionTable.Add(new FunctionRange(0x1120, 0x1128, 0));
BinaryPrimitives.WriteUInt32LittleEndian(census_image.bytes.AsSpan(16, 4), 0x94000044);
BinaryPrimitives.WriteUInt32LittleEndian(census_image.bytes.AsSpan(20, 4), 0xd65f03c0);
Array.Copy(census_image.bytes, 0x100, census_image.bytes, 0x120, 8);
var census_type = typeof(Rewind.Analysis.Runtime.RoleCensus);
var hidden = System.Reflection.BindingFlags.NonPublic | System.Reflection.BindingFlags.Static;
var take_round = census_type.GetMethod("take_round", hidden)!;
foreach (int scenario in new[] { 0, 1, 2, 3 })
{
    var census_context = new Rewind.Analysis.ModelCodeContext(census_game);
    var census_code = new Rewind.Analysis.Runtime.CodeIndex(census_context);
    var known = new Rewind.Analysis.Runtime.RuntimeHelpers();
    var saved = Activator.CreateInstance(census_type.GetNestedType("census_cache", System.Reflection.BindingFlags.NonPublic)!)!;
    for (int round = 0; round < 2; round++)
    {
        if (round == 1 && scenario != 0)
        {
            var kind = scenario == 1 ? Rewind.Analysis.Runtime.HelperKind.Throw : Rewind.Analysis.Runtime.HelperKind.ObjectNew;
            known.Add(scenario == 3 ? 0x1120UL : 0x1100UL, new(kind, 1, scenario == 1, true, "fixture"));
            if (scenario == 1) census_context.NoReturn.Add(0x1100);
        }
        var slow = Rewind.Analysis.Runtime.RoleCensus.Take(census_game, census_context, census_code, known);
        if (round == 0) check(slow.ContainsKey(0x1100) && slow.ContainsKey(0x1120), "two census targets");
        var fast = take_round.Invoke(null, new object[] { census_game, census_context, census_code, known, null, "roles", saved, round });
        check(System.Text.Json.JsonSerializer.Serialize(slow, options) == System.Text.Json.JsonSerializer.Serialize(fast, options), "census replay equals fresh lift");
    }
}
var probe_program = new Rewind.Analysis.ProgramAnalysis(census_game, new Rewind.Analysis.Runtime.RuntimeHelpers(), full_copies: false);
foreach (ulong target in new ulong[] { 0x1000, 0x1100, 0x1110, 0x1120 })
{
    var fn = probe_program.NewLifter().Lift(target);
    Rewind.Analysis.Passes.DeadCode.Run(fn);
    var uses = Rewind.Analysis.Passes.DeadCode.Uses(fn);
    var demand = Rewind.Analysis.Passes.DemandedBits.Compute(fn);
    foreach (int variable in Enumerable.Range(0, 162).Reverse())
    {
        bool reads = false;
        ulong? mask = fn.Problems.Count > 0 ? null : 0UL;
        if (fn.Params.TryGetValue(variable, out var param))
        {
            if (fn.Problems.Count == 0) mask = demand?.GetValueOrDefault(param);
            var pending = new Stack<Rewind.Analysis.Ir.Node>();
            var seen = new HashSet<Rewind.Analysis.Ir.Node>();
            pending.Push(param);
            while (pending.TryPop(out var at))
            {
                if (!seen.Add(at) || !uses.TryGetValue(at, out var consumers)) continue;
                foreach (var user in consumers)
                {
                    if (user.Op == Rewind.Analysis.Ir.Op.Phi) pending.Push(user);
                    else if (user.Op != Rewind.Analysis.Ir.Op.Return) reads = true;
                }
            }
        }
        check(probe_program.ReadsRegister(target, variable) == reads, "register summary matches forward walk");
        check(probe_program.ParameterBits(target, variable) == mask, "argument mask matches fresh lift");
    }
}
var ir = new Rewind.Analysis.Ir.Function();
var types = Enumerable.Repeat(Rewind.Analysis.Ir.VT.I32, 162).ToArray();
var ssa = new Rewind.Analysis.Ir.SsaBuilder(ir, types);
var entry_block = new Rewind.Analysis.Ir.Block();
ssa.Seal(entry_block);
var values = Enumerable.Range(0, 162).Select(i => ssa.Read(i, entry_block)).ToArray();
typeof(Rewind.Analysis.Ir.SsaBuilder).GetMethod("invalidate_call", System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic)!.Invoke(ssa, new object[] { entry_block, 34, 32 });
check(ir.NextId == 162, "no eager undefined nodes");
var unique = new HashSet<Rewind.Analysis.Ir.Node>();
for (int i = 0; i < 162; i++)
{
    var value = ssa.Read(i, entry_block);
    bool preserved = i is >= 19 and <= 29 or 31 or 33 || (i >= 66 && i < 98 && (i - 66) % 4 < 2);
    check(preserved ? value == values[i] : value.Op == Rewind.Analysis.Ir.Op.Undef, "ARM64 register preserved or clobbered");
    check(unique.Add(value) && value == ssa.Read(i, entry_block), "independent stable definitions");
}
foreach (bool turbo in new[] { false, true })
{
    var profile_program = new Rewind.Analysis.ProgramAnalysis(game, helpers, snapshot: snapshot) { direct_bodies = turbo };
    var queued_directory = Directory.CreateTempSubdirectory("rewind-queue-").FullName;
    try
    {
        var batches = new Queue<int[]>(new int[][] { [2, 4], [6], [1, 3, 5], [] });
        var started_ids = new List<int>();
        var batch_result = await Decompiler.run_async(game, profile_program, new DecompileOptions
        {
            OutputDirectory = queued_directory, Threads = 1, WriteSource = false, shard_count = 2,
            shard_index = 1, recovery_methods = [], export_shard_only = true, global_total = 6,
            method_start = (id, done, total) => { check(total == 6 && done == started_ids.Count, "batch progress"); started_ids.Add(id); },
            request_batch = async () => { await Task.Yield(); return batches.Dequeue(); },
            profile_methods = true
        });
        check(batch_result.assigned_ids.SequenceEqual(new int[] { 2,4,6,1,3,5 }) && started_ids.SequenceEqual(batch_result.assigned_ids), "batch ownership");
        check(batch_result.Methods == 6 && batch_result.slowest.Count == 6 && batch_result.Crashed == 0, "batch profile");
        var stats = batch_result.stage_totals.details();
        check(stats["lift_calls"] >= 6 && stats["translate_calls"] >= 6 && (turbo ? stats["inline_calls"] == 0 : stats["inline_calls"] >= 6), "stage accounting");
        check(batch_result.slowest.UnorderedItems.All(t => t.Element.stages!["lift_calls"] >= 1), "per method profile");
    }
    finally { Directory.Delete(queued_directory, true); }
}
var recovered_method = new Rewind.Analysis.Recover.MethodPipeline(restored).Recover(game.Methods[0]);
check(recovered_method.Blocks.Count == 1 && recovered_method.Problems.Count == 0, "recovered ARM64 method");
string directory = Path.Combine(Path.GetTempPath(), "rewind-merge-" + Guid.NewGuid());
Directory.CreateDirectory(directory);
try
{
    var (base_path, _) = make_assembly(directory, false);
    var (shard_path, tokens) = make_assembly(directory, true);
    int token = tokens[0];
    using (var stream = File.OpenRead(shard_path)) BodyShardMerge.merge(base_path, new[] { (assembly: (Stream)stream, tokens) });
    using var merged = Mono.Cecil.AssemblyDefinition.ReadAssembly(base_path);
    var method = (Mono.Cecil.MethodDefinition)merged.MainModule.LookupToken(token);
    check(method.Body.Instructions.Count == 5, "shard instructions");
    check(method.Body.Instructions[1].Operand is Mono.Cecil.GenericInstanceMethod generic &&
          generic.ElementMethod.Name == "echo" && generic.GenericArguments[0].FullName == "System.Int32", "shard generic call");
    check(method.Body.Instructions[2].Operand == method.Body.Instructions[4], "shard branch relocation");
    var executed = System.Reflection.Assembly.LoadFile(base_path);
    var test_type = executed.GetType("test")!;
    check((int)test_type.GetMethod("compute")!.Invoke(null, null)! == 42, "executed merged generic call");
    var complex = test_type.GetMethod("complex")!;
    check((int)complex.Invoke(null, new object[] { 0 })! == 10, "executed merged switch");
    check((int)complex.Invoke(null, new object[] { 1 })! == 99, "executed merged catch");
    check((int)complex.Invoke(null, new object[] { 2 })! == -1, "executed merged local and branch");
    var holder = executed.GetType("holder`"+"1")!.MakeGenericType(typeof(string));
    check((string)holder.GetMethod("identity")!.Invoke(null, new object[] { "generic" })! == "generic", "executed merged generic type local");
    Dictionary<string, string>? expected_source = null;
    foreach (int source_workers in new[] { 1, 2, 4, 8, 16 })
    {
        var actual_source = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        int expected_types = 0, actual_types = 0;
        for (int source_index = 0; source_index < source_workers; source_index++)
        {
            string target = Path.Combine(directory, $"source-{source_workers}-{source_index}");
            var result = Decompiler.WriteSourceAgain(base_path, target, new DecompileOptions { Threads = 1, source_count = source_workers, source_index = source_index });
            check(result.source_unreadable == 0 && result.Types == result.source_expected, "complete C# source shard");
            expected_types += result.source_expected; actual_types += result.Types;
            if (Directory.Exists(target)) foreach (string file in Directory.GetFiles(target, "*.cs", SearchOption.AllDirectories))
                check(actual_source.TryAdd(Path.GetRelativePath(target, file), File.ReadAllText(file)), "no duplicate C# source file");
        }
        check(expected_types == 2 && actual_types == 2 && actual_source.Count == 2, "fixed C# source count");
        if (expected_source == null) expected_source = actual_source;
        else check(expected_source.Count == actual_source.Count && expected_source.All(pair => actual_source.TryGetValue(pair.Key, out string? text) && pair.Value == text), "C# output identical across source shards");
    }
    using var one = File.OpenRead(shard_path);
    using var two = File.OpenRead(shard_path);
    rejected(() => BodyShardMerge.merge(base_path, new[] { (assembly: (Stream)one, tokens: new[] { token }), (assembly: (Stream)two, tokens: new[] { token }) }), "duplicate shard rejection");
}
finally { Directory.Delete(directory, true); }
Console.WriteLine("Rewind regression checks passed");

static (string path, int[] tokens) make_assembly(string directory, bool recovered)
{
    using var assembly = Mono.Cecil.AssemblyDefinition.CreateAssembly(new Mono.Cecil.AssemblyNameDefinition("test", new Version(1, 0)), "test.dll", Mono.Cecil.ModuleKind.Dll);
    var module = assembly.MainModule;
    var type = new Mono.Cecil.TypeDefinition("", "test", Mono.Cecil.TypeAttributes.Public | Mono.Cecil.TypeAttributes.Class, module.TypeSystem.Object);
    module.Types.Add(type);
    var echo = new Mono.Cecil.MethodDefinition("echo", Mono.Cecil.MethodAttributes.Public | Mono.Cecil.MethodAttributes.Static, module.TypeSystem.Void);
    var generic = new Mono.Cecil.GenericParameter("T", echo);
    echo.GenericParameters.Add(generic);
    echo.ReturnType = generic;
    echo.Parameters.Add(new Mono.Cecil.ParameterDefinition(generic));
    type.Methods.Add(echo);
    var echo_il = echo.Body.GetILProcessor();
    echo_il.Emit(Mono.Cecil.Cil.OpCodes.Ldarg_0);
    echo_il.Emit(Mono.Cecil.Cil.OpCodes.Ret);
    var method = new Mono.Cecil.MethodDefinition("compute", Mono.Cecil.MethodAttributes.Public | Mono.Cecil.MethodAttributes.Static, module.TypeSystem.Int32);
    type.Methods.Add(method);
    var il = method.Body.GetILProcessor();
    if (recovered)
    {
        var call = new Mono.Cecil.GenericInstanceMethod(echo);
        call.GenericArguments.Add(module.TypeSystem.Int32);
        var ret = il.Create(Mono.Cecil.Cil.OpCodes.Ret);
        il.Emit(Mono.Cecil.Cil.OpCodes.Ldc_I4, 42);
        il.Emit(Mono.Cecil.Cil.OpCodes.Call, call);
        il.Emit(Mono.Cecil.Cil.OpCodes.Br, ret);
        il.Emit(Mono.Cecil.Cil.OpCodes.Nop);
        il.Append(ret);
    }
    else
    {
        il.Emit(Mono.Cecil.Cil.OpCodes.Ldnull);
        il.Emit(Mono.Cecil.Cil.OpCodes.Throw);
    }
    var complex = new Mono.Cecil.MethodDefinition("complex", Mono.Cecil.MethodAttributes.Public | Mono.Cecil.MethodAttributes.Static, module.TypeSystem.Int32);
    complex.Parameters.Add(new Mono.Cecil.ParameterDefinition(module.TypeSystem.Int32));
    type.Methods.Add(complex);
    var complex_il = complex.Body.GetILProcessor();
    if (recovered)
    {
        complex.Body.InitLocals = true;
        complex.Body.Variables.Add(new Mono.Cecil.Cil.VariableDefinition(module.TypeSystem.Int32));
        var zero = complex_il.Create(Mono.Cecil.Cil.OpCodes.Ldc_I4, 10);
        var one = complex_il.Create(Mono.Cecil.Cil.OpCodes.Newobj, module.ImportReference(typeof(InvalidOperationException).GetConstructor(Type.EmptyTypes)!));
        var handler = complex_il.Create(Mono.Cecil.Cil.OpCodes.Pop);
        var load_ret = complex_il.Create(Mono.Cecil.Cil.OpCodes.Ldloc_0);
        var start = complex_il.Create(Mono.Cecil.Cil.OpCodes.Ldarg_0);
        complex_il.Append(start);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Switch, new[] { zero, one });
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Ldc_I4_M1);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Stloc_0);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Leave, load_ret);
        complex_il.Append(zero);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Stloc_0);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Leave, load_ret);
        complex_il.Append(one);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Throw);
        complex_il.Append(handler);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Ldc_I4, 99);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Stloc_0);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Leave, load_ret);
        complex_il.Append(load_ret);
        complex_il.Emit(Mono.Cecil.Cil.OpCodes.Ret);
        complex.Body.ExceptionHandlers.Add(new Mono.Cecil.Cil.ExceptionHandler(Mono.Cecil.Cil.ExceptionHandlerType.Catch)
        {
            TryStart = start, TryEnd = handler, HandlerStart = handler, HandlerEnd = load_ret,
            CatchType = module.ImportReference(typeof(Exception))
        });
    }
    else { complex_il.Emit(Mono.Cecil.Cil.OpCodes.Ldnull); complex_il.Emit(Mono.Cecil.Cil.OpCodes.Throw); }
    var holder = new Mono.Cecil.TypeDefinition("", "holder`"+"1", Mono.Cecil.TypeAttributes.Public | Mono.Cecil.TypeAttributes.Class, module.TypeSystem.Object);
    var type_param = new Mono.Cecil.GenericParameter("T", holder);
    holder.GenericParameters.Add(type_param);
    module.Types.Add(holder);
    var identity = new Mono.Cecil.MethodDefinition("identity", Mono.Cecil.MethodAttributes.Public | Mono.Cecil.MethodAttributes.Static, type_param);
    identity.Parameters.Add(new Mono.Cecil.ParameterDefinition(type_param));
    holder.Methods.Add(identity);
    var identity_il = identity.Body.GetILProcessor();
    if (recovered)
    {
        identity.Body.InitLocals = true;
        identity.Body.Variables.Add(new Mono.Cecil.Cil.VariableDefinition(type_param));
        identity_il.Emit(Mono.Cecil.Cil.OpCodes.Ldarg_0);
        identity_il.Emit(Mono.Cecil.Cil.OpCodes.Stloc_0);
        identity_il.Emit(Mono.Cecil.Cil.OpCodes.Ldloc_0);
        identity_il.Emit(Mono.Cecil.Cil.OpCodes.Ret);
    }
    else { identity_il.Emit(Mono.Cecil.Cil.OpCodes.Ldnull); identity_il.Emit(Mono.Cecil.Cil.OpCodes.Throw); }
    string path = Path.Combine(directory, recovered ? "shard.dll" : "base.dll");
    assembly.Write(path);
    return (path, new[] { method.MetadataToken.ToInt32(), complex.MetadataToken.ToInt32(), identity.MetadataToken.ToInt32() });
}


sealed class fingerprint_image : NativeImage
{
    public override ImageFormat Format => ImageFormat.Elf;
    public byte[] bytes => Memory;
    public fingerprint_image()
    {
        Arch = CpuArch.Arm64; Os = TargetOs.Android; PointerSize = 8; MemoryBase = ImageBase = 0x1000;
        Memory = new byte[0x2000];
        Sections.Add(new(".text", 0x1000, 0x200, SectionFlags.Read | SectionFlags.Execute));
        Sections.Add(new(".rodata", 0x2000, 0x1000, SectionFlags.Read));
        uint[] caller = [0xb0000000, 0x91008001, 0xf9402002, 0x9400003d, 0xd65f03c0];
        uint[] callee = [0x52800540, 0xd65f03c0];
        for (int i = 0; i < caller.Length; i++) BinaryPrimitives.WriteUInt32LittleEndian(Memory.AsSpan(i * 4, 4), caller[i]);
        for (int i = 0; i < callee.Length; i++) BinaryPrimitives.WriteUInt32LittleEndian(Memory.AsSpan(0x100 + i * 4, 4), callee[i]);
        System.Text.Encoding.ASCII.GetBytes("named_fixture").CopyTo(Memory, 0x1020);
        Array.Copy(Memory, 0x100, Memory, 0x110, 8);
        ImportSlots[0x2040] = "test_import";
    }
}

sealed class fingerprint_fixture : Rewind.Analysis.X64.ICodeContext
{
    public NativeImage Image { get; } = new fingerprint_image();
    public bool IsFunctionStart(ulong address) => address is 0x1000 or 0x1100;
    public ulong NextFunctionStart(ulong address) => address < 0x1100 ? 0x1100UL : 0;
    public bool IsNoReturn(ulong target) => false;
}
