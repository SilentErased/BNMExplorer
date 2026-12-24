namespace Rewind.Output;

public static class recovery_partition
{
    public static int[][] assign(IEnumerable<(int method, int assembly, long weight)> work, int count)
    {
        if (count < 1) throw new ArgumentOutOfRangeException(nameof(count));
        var ranked = work.ToArray();
        if (ranked.Select(w => w.method).Distinct().Count() != ranked.Length) throw new InvalidDataException("Duplicate recovery method");
        if (count == 1) return [ranked.Select(w => w.method).ToArray()];
        var loads = new long[count];
        var owned = Enumerable.Range(0, count).Select(_ => new List<int>()).ToArray();
        long target_weight = Math.Max(1L, ranked.Sum(w => w.weight) / count);
        var chunks = new List<(int first, int end, long weight)>();
        long limit = Math.Max(1L, target_weight / 8);
        for (int first = 0; first < ranked.Length;)
        {
            int end = first + 1;
            long weight = ranked[first].weight;
            while (end < ranked.Length && end - first < 64 && ranked[first].assembly == ranked[end].assembly &&
                   weight + ranked[end].weight <= limit)
                weight += ranked[end++].weight;
            chunks.Add((first, end, weight));
            first = end;
        }
        foreach (var chunk in chunks.OrderByDescending(c => c.weight))
        {
            int target = 0;
            for (int i = 1; i < count; i++)
                if (loads[i] < loads[target]) target = i;
            loads[target] += chunk.weight;
            for (int i = chunk.first; i < chunk.end; i++) owned[target].Add(ranked[i].method);
        }
        return owned.Select(g => g.Order().ToArray()).ToArray();
    }
}
