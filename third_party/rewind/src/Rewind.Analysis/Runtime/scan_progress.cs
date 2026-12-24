namespace Rewind.Analysis.Runtime;

public static class scan_progress
{
    public static IEnumerable<T> track<T>(IReadOnlyList<T> items, string phase, Action<string, int, int>? progress)
        => progress == null ? items : report(items, phase, progress);

    private static IEnumerable<T> report<T>(IReadOnlyList<T> items, string phase, Action<string, int, int> progress)
    {
        if (items.Count == 0) yield break;
        progress(phase, 0, items.Count);
        int done = 0;
        foreach (T item in items)
        {
            yield return item;
            done++;
            if (done == items.Count || (done & 63) == 0) progress(phase, done, items.Count);
        }
    }
}
