using Rewind.Binary;
using Rewind.Metadata;
using Rewind.Model;

namespace Rewind.Analysis.Runtime;

/// <summary>What is known about a game's runtime support functions, and how it was found out.</summary>
public sealed record DiscoveredHelpers(RuntimeHelpers Helpers, ModelCodeContext Context, string Source, int Kinds, bool ExactVersion);

/// <summary>
/// Finds the runtime support functions of a game that ships without symbols by trying the signature
/// libraries on hand: the one made for the game's Unity version first, any other of the same platform after.
/// </summary>
public static class HelperDiscovery
{
    public static IEnumerable<string> DefaultSignatureFiles()
    {
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (string root in new[] { AppContext.BaseDirectory, Directory.GetCurrentDirectory() })
        {
            string directory = Path.Combine(root, "signatures");
            if (!Directory.Exists(directory)) continue;
            foreach (string file in Directory.EnumerateFiles(directory, "*.sig"))
                if (seen.Add(Path.GetFileName(file)))
                    yield return file;
        }
    }

    /// <summary>
    /// How far apart two Unity versions are: by release line first (2023.2 and 6000.0 are neighbours, Unity 6 being
    /// what would have been 2023.3), then by patch number.
    /// </summary>
    internal static long Distance(UnityVersion a, UnityVersion b)
    {
        static long Line(UnityVersion v) => (v.Major >= 6000 ? 2024 + (v.Major - 6000) : v.Major) * 10L + Math.Min(v.Minor, 9);
        return Math.Abs(Line(a) - Line(b)) * 1000 + Math.Abs(a.Build - b.Build);
    }

    /// <summary>
    /// Functions called through stubs that name them (an ELF's PLT): imported C library functions (memcpy,
    /// sinf, ...) and the C++ runtime's (__cxa_throw). Returns how many were added.
    /// </summary>
    public static int AddImportStubs(NativeImage image, RuntimeHelpers helpers)
    {
        if (image is not ElfImage elf) return 0;
        int added = 0;
        foreach (var (stub, name) in elf.ImportStubs)
            if (helpers.At(stub) == null && RuntimeHelpers.Classify(name) is { } imported)
            {
                helpers.Add(stub, imported);
                added++;
            }
        return added;
    }

    private static readonly bool NoBorrowedMath = Environment.GetEnvironmentVariable("REWIND_NO_BORROWED_MATH") != null;

    public static DiscoveredHelpers Discover(Il2CppModel model, IEnumerable<string> signatureFiles, Action<string> log, Action<string, int, int>? progress = null)
    {
        var context = new ModelCodeContext(model);
        NativeImage image = model.Image;
        if (image.Arch is not (CpuArch.X64 or CpuArch.Arm64))
            return new DiscoveredHelpers(new RuntimeHelpers(), context, "none (machine code analysis supports x64 and ARM64 only so far)", 0, false);

        context.DiscoverCallTargets();
        var index = new CodeIndex(context);
        ulong[] candidates = context.FunctionStarts.Where(a => !context.IsManaged(a)).ToArray();
        var match_cache = new HelperLibrary.match_cache(index, candidates);
        string unity = model.UnityVersion?.ToString() ?? "";

        var libraries = new List<(string File, HelperLibrary Library, bool Exact)>();
        foreach (string file in signatureFiles)
        {
            HelperLibrary library;
            try
            {
                library = HelperLibrary.Load(file);
            }
            catch (Exception e) when (e is IOException or FormatException)
            {
                log($"warning: signature file {Path.GetFileName(file)} could not be read: {e.Message}");
                continue;
            }
            if (!string.Equals(library.Arch, image.Arch.ToString(), StringComparison.OrdinalIgnoreCase)) continue;
            if (!string.Equals(library.Platform, image.Os.ToString(), StringComparison.OrdinalIgnoreCase)) continue;
            libraries.Add((file, library, unity.Length != 0 && library.Unity == unity));
        }

        // The library of the game's own version first, then the others from the nearest version to the farthest:
        // of two libraries that recognize equally much, the one made from the closer runtime is taken.
        long DistanceTo(HelperLibrary library) =>
            model.UnityVersion is { } game && UnityVersion.TryParse(library.Unity, out UnityVersion made) ? Distance(game, made) : long.MaxValue;
        DiscoveredHelpers? best = null;
        var matched = new Dictionary<HelperLibrary, (RuntimeHelpers Helpers, HelperMatchReport Report)>();
        ulong[] managed = context.FunctionStarts.Where(context.IsManaged).ToArray();
        int library_index = 0;
        foreach (var (file, library, exact) in libraries.OrderByDescending(l => l.Exact).ThenBy(l => DistanceTo(l.Library)))
        {
            int current = ++library_index;
            Action<string, int, int>? detail = progress == null ? null : (phase, done, total) => progress($"signatures {current}/{libraries.Count} · {phase}", done, total);
            RuntimeHelpers helpers = library.Match(index, image, candidates, out HelperMatchReport report, managed, match_cache, detail);
            matched[library] = (helpers, report);
            int kinds = helpers.ByAddress.Values.Select(i => i.Kind).Distinct().Count();
            log($"signatures {Path.GetFileName(file)} (Unity {library.Unity}): {kinds} kinds of support function identified at {helpers.ByAddress.Count} addresses");
            if (best == null || kinds > best.Kinds)
                best = new DiscoveredHelpers(helpers, context, Path.GetFileName(file), kinds, exact);
            // The library made for this very version settles it when it recognizes the runtime at all.
            if (exact && kinds >= 20) break;
        }
        // The C runtime's math functions (logf, powf, ...) are linked into a build only where its code calls them, so
        // the library taken may lack ones the game uses while a library made from another project, with the same
        // compiler's runtime, has them. Those are taken from the other libraries where their code is identical
        // (exact matches only), at addresses nothing else was named for.
        if (best != null)
        {
            int borrowed = BorrowMath(best.Helpers, libraries.Where(l => Path.GetFileName(l.File) != best.Source).OrderBy(l => DistanceTo(l.Library)).Select(l => l.Library),
                index, image, candidates, managed, matched, match_cache, progress);
            if (borrowed != 0) log($"signatures: {borrowed} math functions of the C runtime found by other libraries");
        }
        // No library for this platform (or none at all): what can be found without one still is.
        best ??= new DiscoveredHelpers(new RuntimeHelpers(), context, "no signature library (found by their use alone)", 0, false);
        if (AddImportStubs(image, best.Helpers) > 0)
            best = best with { Kinds = best.Helpers.ByAddress.Values.Select(i => i.Kind).Distinct().Count() };
        foreach (string found in Complete(model, context, index, best.Helpers, progress)) log(found);
        return best with { Kinds = best.Helpers.ByAddress.Values.Select(i => i.Kind).Distinct().Count() };
    }

    /// <summary>
    /// The C runtime's math functions found by other libraries of the same platform, where their code is identical to
    /// the library's (exact matches only), at addresses <paramref name="helpers"/> names nothing for; added to it.
    /// </summary>
    public static int BorrowMath(RuntimeHelpers helpers, IEnumerable<HelperLibrary> others, CodeIndex index, NativeImage image, ulong[] candidates,
        IEnumerable<ulong> managed, IReadOnlyDictionary<HelperLibrary, (RuntimeHelpers Helpers, HelperMatchReport Report)>? matched = null, HelperLibrary.match_cache? match_cache = null, Action<string, int, int>? progress = null)
    {
        if (NoBorrowedMath) return 0;
        int borrowed = 0;
        foreach (HelperLibrary library in others)
        {
            RuntimeHelpers other; HelperMatchReport report;
            if (matched != null && matched.TryGetValue(library, out var saved)) (other, report) = saved;
            else other = library.Match(index, image, candidates, out report, managed, match_cache, progress == null ? null : (phase, done, total) => progress($"signatures_math {library.Unity} · {phase}", done, total));
            foreach (var (address, info) in other.ByAddress)
                if (info.Kind == HelperKind.MathFunction && helpers.At(address) == null &&
                    report.Stage.TryGetValue(address, out MatchStage stage) && stage == MatchStage.Exact)
                {
                    helpers.Add(address, info);
                    borrowed++;
                }
        }
        return borrowed;
    }

    /// <summary>
    /// What the signature library did not recognize, found another way: by the code of the function itself, and by
    /// the way the compiled methods call it. Returns lines for the log.
    /// </summary>
    public static List<string> Complete(Il2CppModel model, ModelCodeContext context, CodeIndex index, RuntimeHelpers helpers, Action<string, int, int>? progress = null)
    {
        var lines = new List<string>();
        if (HelperShapes.Identify(model, context, index, helpers) is { } shapes) lines.Add(shapes);
        if (HelperRoles.Identify(model, context, index, helpers, progress) is { } roles) lines.Add(roles);
        if (ThrowRoles.Identify(model, context, index, helpers, progress) is { } throwers) lines.Add(throwers);
        if (RoleRules.Identify(model, context, index, helpers, progress) is { } named) lines.Add(named);
        return lines;
    }
}
