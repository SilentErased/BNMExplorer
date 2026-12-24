using Rewind.Binary;
using Rewind.Model;

namespace Rewind.Analysis.Runtime;

/// <summary>
/// How often the compiled methods call each function directly: what tells which runtime functions matter (a
/// function called from ten thousand places that has no name leaves ten thousand methods open) and which do not.
/// </summary>
public static class CallCensus
{
    /// <summary>Direct calls from the game's compiled methods, by the address called.</summary>
    public static Dictionary<ulong, int> Count(Il2CppModel model, ModelCodeContext context)
    {
        var calls = new Dictionary<ulong, int>();
        void Call(ulong target) => calls[target] = calls.GetValueOrDefault(target) + 1;
        static void Nothing(ulong target) { }
        foreach (ulong start in context.FunctionStarts)
        {
            if (!context.IsManaged(start)) continue;
            if (model.Image.Arch == CpuArch.Arm64) ThrowRoles.ScanArm64(model, context, start, Call, Nothing, Nothing);
            else if (model.Image.Arch == CpuArch.X64) ThrowRoles.ScanX64(model, context, start, Call, Nothing, Nothing);
        }
        return calls;
    }
}
