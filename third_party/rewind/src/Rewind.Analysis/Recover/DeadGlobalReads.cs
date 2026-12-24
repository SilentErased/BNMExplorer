using Rewind.Analysis.Hir;

namespace Rewind.Analysis.Recover;

/// <summary>
/// A read of a fixed address in the game's own data whose value nothing uses: "__load8(0xCA02188);" left
/// standing as a statement. As a rule the address is a metadata slot that was not recognized, read for the
/// method record a call is handed - an argument IL does not have, dropped with the call - so the read stays
/// behind on its own, a gap that does nothing (and keeps other folds from seeing the code around it). Reading
/// memory the image maps does nothing the program could tell; the statement goes, and with it the gap marked
/// where it was (see HMethod.SiteProblems).
/// </summary>
internal static class DeadGlobalReads
{
    private static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_DEAD_GLOBAL_READS") != null;

    public static int Run(HMethod method, ProgramAnalysis program)
    {
        if (Disabled) return 0;
        int removed = 0;
        foreach (HBlock block in method.Blocks)
            removed += block.Statements.RemoveAll(s =>
                s is HEval { Expression: HOpaque { Text: var text, Operands: [HConst { Value: long or int } at] } } &&
                text.StartsWith("load", StringComparison.Ordinal) && int.TryParse(text.AsSpan(4), out int size) && size is 1 or 2 or 4 or 8 &&
                Convert.ToInt64(at.Value) is > 0 and var address && program.Model.Image.IsMapped((ulong)address, size));
        return removed;
    }
}
