using System.Collections.Concurrent;
using Rewind.Analysis.Hir;
using Rewind.Model;

namespace Rewind.Analysis.Recover;

/// <summary>
/// What recoveries ask each other for, kept for all of them and for every thread: the recovered statements of
/// other methods (to compare pasted code with, to read an accessor from, to put a constructor back), and what
/// was made of them. One for a program and all its forks (<see cref="ProgramAnalysis.Fork"/>).
///
/// Everything in here is what it would be whoever had asked for it first, and on whatever thread: that is
/// what lets several threads share it and still give the output of one. What is kept is never changed again;
/// whoever wants to change a method's statements gets its own (MethodPipeline.FreshCoreBody).
/// </summary>
internal sealed class RecoveryCache
{
    /// <summary>
    /// The statements a method was recovered as (null: not completely), how deep the recoveries went that it
    /// asked for in turn, and whether one of them was refused something because the depth was used up (see
    /// MethodPipeline.Ask).
    /// </summary>
    internal sealed class Body(HMethod? statements, int used, bool cut)
    {
        public readonly HMethod? Statements = statements;
        public readonly int Used = used;
        public readonly bool Cut = cut;
        /// <summary>With REWIND_CHECK_KEPT: the statements as they were when they were kept.</summary>
        public string? Text;
    }

    /// <summary>
    /// In place of the depth left, for a body that nothing was refused to: it is the same at every depth that
    /// is at least what it used. The others are kept for the depth they were recovered at.
    /// </summary>
    public const int Whole = -1;

    public readonly ConcurrentDictionary<(MethodDef Key, int Left), Body> Methods = new();
    public readonly ConcurrentDictionary<(MethodInst Key, int Left), Body> Instances = new();
    public readonly ConcurrentDictionary<((MethodDef Constructor, string Arguments) Key, int Left), Body> Constructors = new();

    /// <summary>
    /// What pasted code is compared with (InlineFolding): the methods of a class made ready for it - as they
    /// read, and with what they have pasted in themselves put back - of an instantiation of a generic class,
    /// and single constructors.
    /// </summary>
    public readonly ConcurrentDictionary<object, object?> Templates = new();

    /// <summary>The method of a field's class that does nothing but read it, or write it (AccessorIndex); null: none.</summary>
    public readonly ConcurrentDictionary<FieldDef, MethodDef?> Getters = new(), Setters = new();

    /// <summary>
    /// The candidates for an accessor as AccessorIndex reads them (in KeptForAccessors): a method recovered with no
    /// accessor to be asked for, if it was recovered completely as one block; null: not.
    /// </summary>
    public readonly ConcurrentDictionary<(MethodDef Method, MethodInst? Inst), HMethod?> AccessorBodies = new();

    /// <summary>REWIND_CHECK_KEPT: remember what is kept as text, to find out afterwards whether anything changed it.</summary>
    public static readonly bool Check = Environment.GetEnvironmentVariable("REWIND_CHECK_KEPT") != null;

    /// <summary>The kept bodies that no longer read as they did when they were kept (for REWIND_CHECK_KEPT).</summary>
    public List<string> Changed()
    {
        var changed = new List<string>();
        void Look(string name, Body body)
        {
            if (body.Statements != null && body.Text != null && HirPrinter.Print(body.Statements) != body.Text) changed.Add(name);
        }
        foreach (var (at, body) in Methods) Look(at.Key.FullName, body);
        foreach (var (at, body) in Instances) Look(at.Key.ToString() ?? at.Key.Method.FullName, body);
        foreach (var (at, body) in Constructors) Look(at.Key.Constructor.FullName + " <" + at.Key.Arguments + ">", body);
        changed.Sort(StringComparer.Ordinal);
        return changed;
    }

    public int Count => Methods.Count + Instances.Count + Constructors.Count;

    // ---- one maker at a time ------------------------------------------------------------------------------------
    //
    // The threads recover neighbouring methods, which ask for the same things at the same time (their class's
    // templates, its accessors' bodies). Each made its own and kept the first one done - the same as the others,
    // by the rule above - so all but one were made for nothing. Now a thread that finds something being made by
    // another waits for it and then looks again. What it finds is what it would have got: the one kept first.
    //
    // A thread waits only for something asked for further down than what it is making itself (a recovery for
    // another's use with less depth left, the templates of a lower level, or a body), so no two threads wait for
    // each other. Should one wait long all the same, it makes the thing itself, as before.

    internal sealed class Making
    {
        public readonly int Thread = Environment.CurrentManagedThreadId;
        public bool Done;
    }

    private readonly ConcurrentDictionary<object, Making> _making = new();

    private static readonly bool NoOneMaker = Environment.GetEnvironmentVariable("REWIND_NO_ONE_MAKER") != null;

    /// <summary>How long a thread waits for another to make something before it makes it itself.</summary>
    private const int Patience = 30_000;

    /// <summary>
    /// Before making what is to be kept under <paramref name="key"/>: true when this thread is to make it (with
    /// <paramref name="mine"/> to hand to <see cref="End"/> once it is kept), false when another thread made it
    /// in the meantime - look again.
    /// </summary>
    public bool Begin(object key, out Making? mine)
    {
        mine = null;
        if (OperatingSystem.IsBrowser() || NoOneMaker) return true;
        var making = new Making();
        Making current = _making.GetOrAdd(key, making);
        if (ReferenceEquals(current, making))
        {
            mine = making;
            return true;
        }
        // (Asked for again inside its own making: made again, as it always was.)
        if (current.Thread == making.Thread) return true;
        long until = Environment.TickCount64 + Patience;
        long began = RecoveryStats.On ? System.Diagnostics.Stopwatch.GetTimestamp() : 0;
        bool done = true;
        lock (current)
        {
            while (!current.Done)
            {
                long left = until - Environment.TickCount64;
                if (left <= 0)
                {
                    done = false;
                    break;
                }
                Monitor.Wait(current, (int)left);
            }
        }
        if (RecoveryStats.On) RecoveryStats.Waited(System.Diagnostics.Stopwatch.GetTimestamp() - began, !done);
        return !done;
    }

    /// <summary>What was begun with <see cref="Begin"/> is kept now (or nothing will be): whoever waits for it looks again.</summary>
    public void End(object key, Making? mine)
    {
        if (mine == null) return;
        _making.TryRemove(new KeyValuePair<object, Making>(key, mine));
        lock (mine)
        {
            mine.Done = true;
            Monitor.PulseAll(mine);
        }
    }
}
