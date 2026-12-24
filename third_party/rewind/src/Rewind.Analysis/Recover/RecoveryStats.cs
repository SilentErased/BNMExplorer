using System.Diagnostics;

namespace Rewind.Analysis.Recover;

/// <summary>
/// Where the time of a recovery goes, for REWIND_RECOVERY_STATS: how long the methods asked for take, and how
/// much of that is spent on what they ask for in turn - the bodies of other methods to compare pasted code
/// with, the lists of those a class has, its accessors. Counted over all threads; a piece of work inside
/// another of the same or another kind is counted with the outer one only.
/// </summary>
public static class RecoveryStats
{
    public static readonly bool On = Environment.GetEnvironmentVariable("REWIND_RECOVERY_STATS") != null;

    public enum Kind { Method, Body, Constructor, Fresh, Templates, Accessor, Passing, Count }

    private static readonly long[] Ticks = new long[(int)Kind.Count], Calls = new long[(int)Kind.Count], Inner = new long[(int)Kind.Count];
    [ThreadStatic] private static int _depth;

    /// <summary>Starts a piece of work; hand what it returns to <see cref="End"/>.</summary>
    public static long Begin()
    {
        if (!On) return 0;
        _depth++;
        return Stopwatch.GetTimestamp();
    }

    public static void End(Kind kind, long started)
    {
        if (!On) return;
        _depth--;
        Interlocked.Increment(ref Calls[(int)kind]);
        // (The method asked for is the outermost; everything else is counted where it is not inside another.)
        if (_depth == (kind == Kind.Method ? 0 : 1)) Interlocked.Add(ref Ticks[(int)kind], Stopwatch.GetTimestamp() - started);
        else Interlocked.Increment(ref Inner[(int)kind]);
    }

    private static long _notKept;
    private static long _waits, _waitTicks, _impatient;

    /// <summary>A thread waited for another to make something (RecoveryCache.Begin); <paramref name="gaveUp"/>: it made it itself in the end.</summary>
    public static void Waited(long ticks, bool gaveUp)
    {
        Interlocked.Increment(ref _waits);
        Interlocked.Add(ref _waitTicks, ticks);
        if (gaveUp) Interlocked.Increment(ref _impatient);
    }

    /// <summary>Something was made where it could not be kept for others (see InlineFolding.Keep): counted, on or off.</summary>
    public static void NotKept() => Interlocked.Increment(ref _notKept);

    public static string Report()
    {
        var parts = new List<string>();
        for (int k = 0; k < (int)Kind.Count; k++)
            parts.Add($"{(Kind)k} {Calls[k]} ({Inner[k]} inside another) {Ticks[k] / (double)Stopwatch.Frequency:F1} s");
        parts.Add($"made but not kept {_notKept}");
        parts.Add($"waited for another thread {_waits} times, {_waitTicks / (double)Stopwatch.Frequency:F1} s, {_impatient} made anyway");
        return string.Join("; ", parts);
    }
}


public sealed class method_profile
{
    [ThreadStatic] private static method_profile? active;
    public enum profile_stage { other, lift, translate, inline, accessor, constructor, templates, count }
    private readonly long[] ticks = new long[(int)profile_stage.count];
    private readonly int[] calls = new int[(int)profile_stage.count];
    private profile_stage current;
    private long since;

    public static method_profile start()
    {
        var profile = new method_profile { since = Stopwatch.GetTimestamp() };
        return active = profile;
    }

    private profile_stage change(profile_stage next)
    {
        long now = Stopwatch.GetTimestamp();
        ticks[(int)current] += now - since;
        since = now;
        var previous = current;
        current = next;
        return previous;
    }

    public readonly struct profile_scope(method_profile? profile, profile_stage previous) : IDisposable
    {
        public void Dispose() => profile?.change(previous);
    }

    public static profile_scope enter(profile_stage next)
    {
        if (active == null) return default;
        active.calls[(int)next]++;
        return new profile_scope(active, active.change(next));
    }

    public static void finish()
    {
        active?.change(profile_stage.other);
        active = null;
    }

    public void add(method_profile sample)
    {
        for (int i = 0; i < ticks.Length; i++)
        {
            ticks[i] += sample.ticks[i];
            calls[i] += sample.calls[i];
        }
    }

    public Dictionary<string, double> details()
    {
        var data = new Dictionary<string, double>();
        for (int i = 0; i < ticks.Length; i++)
        {
            string key = ((profile_stage)i).ToString();
            data[key + "_ms"] = Math.Round(ticks[i] * 1000.0 / Stopwatch.Frequency, 2);
            if (i != 0) data[key + "_calls"] = calls[i];
        }
        return data;
    }
}
