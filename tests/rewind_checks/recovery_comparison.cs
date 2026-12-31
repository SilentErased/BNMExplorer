using System.IO.Compression;
using System.Text.Json;
using Mono.Cecil;
using Mono.Cecil.Cil;

static class recovery_comparison
{
    static JsonElement summary(ZipArchive zip)
    {
        using var stream = (zip.GetEntry("recovery-summary.json") ?? throw new InvalidDataException("Missing recovery summary")).Open();
        using var document = JsonDocument.Parse(stream);
        return document.RootElement.Clone();
    }

    static Dictionary<string, Dictionary<string, int>> count(ZipArchive zip, string assembly)
    {
        var entry = zip.GetEntry($"assemblies/{assembly}.dll") ?? throw new InvalidDataException("Select one exported assembly");
        using var stream = entry.Open();
        using var buffer = new MemoryStream();
        stream.CopyTo(buffer);
        buffer.Position = 0;
        using var image = AssemblyDefinition.ReadAssembly(buffer);
        var counts = new Dictionary<string, Dictionary<string, int>>();
        foreach (var type in image.MainModule.GetTypes())
        {
            if (type.Name == "__Rewind") continue;
            foreach (var method in type.Methods)
            {
                if (!method.HasBody) continue;
                void record(string key)
                {
                    if (!counts.TryGetValue(key, out var calls)) counts[key] = calls = new();
                    calls[method.FullName] = calls.GetValueOrDefault(method.FullName) + 1;
                }
                record("bodies");
                foreach (var instruction in method.Body.Instructions)
                {
                    if (instruction.OpCode.Code is Code.Newarr or Code.Rethrow) record(instruction.OpCode.Name);
                    if (instruction.OpCode.Code is not (Code.Call or Code.Callvirt) || instruction.Operand is not MethodReference target) continue;
                    if (target.DeclaringType.FullName == "System.Threading.Interlocked" && target.Name == "CompareExchange")
                        record("CompareExchange");
                    if (target.DeclaringType.Name != "__Rewind") continue;
                    record("__Rewind." + target.Name);
                    record("any_marker");
                }
            }
        }
        return counts;
    }

    public static void compare(string before, string after)
    {
        using var first = ZipFile.OpenRead(before);
        using var second = ZipFile.OpenRead(after);
        var left = summary(first);
        var right = summary(second);
        foreach (var key in new[] { "binary_hash", "metadata_hash", "unity", "assembly", "type_filter", "mode", "planned_methods", "method_set" })
            if (!JsonElement.DeepEquals(left.GetProperty(key), right.GetProperty(key)))
                throw new InvalidDataException("Recovery scope differs at " + key);
        var assembly = left.GetProperty("assembly").GetString();
        var a = count(first, assembly);
        var b = count(second, assembly);
        if (!a["bodies"].Keys.ToHashSet().SetEquals(b["bodies"].Keys)) throw new InvalidDataException("Method bodies differ in scope");
        Console.WriteLine("operation\told_count\tnew_count\told_methods\tnew_methods\tadded_methods\tremoved_methods");
        foreach (var key in a.Keys.Union(b.Keys).Order(StringComparer.Ordinal))
        {
            var x = a.GetValueOrDefault(key) ?? new();
            var y = b.GetValueOrDefault(key) ?? new();
            Console.WriteLine($"{key}\t{x.Values.Sum()}\t{y.Values.Sum()}\t{x.Count}\t{y.Count}\t{y.Keys.Except(x.Keys).Count()}\t{x.Keys.Except(y.Keys).Count()}");
        }
    }
}
