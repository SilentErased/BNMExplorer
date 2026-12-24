using Rewind.Model;

namespace Rewind.Output;

public static class OutputNames
{
    public static bool IsSafeComponent(string name)
    {
        if (string.IsNullOrWhiteSpace(name) || name is "." or ".." || name.EndsWith('.') || name.EndsWith(' ')) return false;
        if (name.Any(c => char.IsControl(c) || "<>:\"/\\|?*".Contains(c))) return false;
        string stem = name.Split('.')[0].ToUpperInvariant();
        if (stem is "CON" or "PRN" or "AUX" or "NUL" or "CONIN$" or "CONOUT$") return false;
        return !(stem.Length == 4 && (stem.StartsWith("COM") || stem.StartsWith("LPT")) && stem[3] is >= '1' and <= '9');
    }

    public static void Validate(IEnumerable<AssemblyModel> assemblies)
    {
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var images = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var assembly in assemblies)
        {
            string image = assembly.ImageName.EndsWith(".dll", StringComparison.OrdinalIgnoreCase) ? assembly.ImageName : assembly.ImageName + ".dll";
            if (!IsSafeComponent(assembly.Name) || !IsSafeComponent(image) || !names.Add(assembly.Name) || !images.Add(image))
                throw new InvalidDataException("Invalid or conflicting assembly output filename");
        }
    }
}
