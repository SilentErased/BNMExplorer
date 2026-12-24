using Rewind.Analysis.Ir;
using Rewind.Analysis.X64;
using Rewind.Binary;

namespace Rewind.Analysis.Arm64;

/// <summary>
/// C++ exception handling as clang compiles it for AArch64 (the Itanium ABI), turned into the try regions the
/// rest of the pipeline knows from x64.
///
/// IL2CPP writes every managed try as "try { ... } catch (Il2CppExceptionWrapper&amp; e) { ... }". The calls in
/// the try block are listed in the function's exception table with a landing pad: code in the function itself
/// that the unwinder jumps to with the exception in x0 and the matched clause in x1. It calls
/// __cxa_begin_catch, which hands back the wrapper (whose first field is the managed exception), tests the
/// exception's class for each managed catch clause and leaves the C++ handler through __cxa_end_catch, after
/// which the code of the managed catch block runs as ordinary code of the function; or it throws the wrapper on
/// (__cxa_allocate_exception, __cxa_throw). A finally is the same with a handler that only keeps the exception.
///
/// So a landing pad is the handler of a try region, from the pad to the calls of __cxa_end_catch, and the code
/// after each of those is where the handler continues: what a catch funclet's continuation is on x64. The
/// region is the code that leads to the calls the pad protects. Try regions inside one another are not taken
/// apart yet; such a function says so.
/// </summary>
public sealed partial class A64Lifter
{
    private static readonly bool NoWidenedTries = Environment.GetEnvironmentVariable("REWIND_NO_WIDENED_TRIES") != null;
    private static readonly bool NoNestedHandlerEntries = Environment.GetEnvironmentVariable("REWIND_NO_NESTED_HANDLER_ENTRIES") != null;
    private static readonly bool NoLateTryStarts = Environment.GetEnvironmentVariable("REWIND_NO_LATE_TRY_STARTS") != null;
    private static readonly bool NoPadCopies = Environment.GetEnvironmentVariable("REWIND_NO_PAD_COPIES") != null;
    private static readonly bool NoEnclosingRegions = Environment.GetEnvironmentVariable("REWIND_NO_ENCLOSING_REGIONS") != null;
    private static readonly bool NoSharedEntryGates = Environment.GetEnvironmentVariable("REWIND_NO_SHARED_ENTRY_GATES") != null;
    private static readonly bool EhDebug = Environment.GetEnvironmentVariable("REWIND_EH_DEBUG") != null;
    /// <summary>Addresses where a try statement begins inside what would be one block: blocks are cut there (see Lift).</summary>
    private readonly HashSet<ulong> _lateStarts = [], _newStarts = [];
    private string? _ehFailure;
    /// <summary>Copies of registers kept for handlers (see ThrowTimeRegisters): what to copy before each call, and what the landings read.</summary>
    private readonly Dictionary<ulong, List<(int Region, int Variable)>> _throwTimeStores = [];
    private readonly HashSet<(int Region, int Variable)> _throwTimeLoads = [];
    private readonly Dictionary<int, List<int>> _throwTimeEntries = [];
    private readonly Dictionary<Block, int> _gates = [];
    private readonly Dictionary<Block, (int Region, long Selector, List<int> Lost)> _landings = [];
    private ulong _beginCatch, _endCatch, _allocateException;
    private bool _importsKnown;

    private bool Fail(string why)
    {
        _ehFailure = why;
        return false;
    }

    private void FindUnwindImports()
    {
        if (_importsKnown) return;
        _importsKnown = true;
        if (_image is not ElfImage elf) return;
        foreach (var (stub, name) in elf.ImportStubs)
            switch (name)
            {
                case "__cxa_begin_catch": _beginCatch = stub; break;
                case "__cxa_end_catch": _endCatch = stub; break;
                case "__cxa_allocate_exception": _allocateException = stub; break;
            }
    }

    /// <summary>Branches whose way is known before lifting (a landing pad's test of the clause it was entered for).</summary>
    private readonly HashSet<Block> _decided = [];

    /// <summary>The code a landing pad leads to: clang gives calls separate pads that only jump to one shared handler.</summary>
    internal ulong CanonicalPad(ulong pad)
    {
        for (int hop = 0; hop < 4 && _image.IsMapped(pad, 4); hop++)
        {
            A64Instruction first = A64Decoder.DecodeAt(_image, pad);
            if (first.Op != A64Op.B) break;
            pad = first.Target;
        }
        return pad;
    }

    /// <summary>
    /// Whether a call site holds a call of the program, and not only the runtime's own calls of a handler: the
    /// landing pad of an __cxa_end_catch (where clang has the catch's destructors run when ending the catch
    /// throws) is no try region of the program.
    /// </summary>
    private bool ProtectsProgramCalls(CallSite site)
    {
        for (ulong at = site.Start; at < site.End && _image.IsMapped(at, 4); at += 4)
        {
            A64Instruction i = A64Decoder.DecodeAt(_image, at);
            if (i.IsCall && !IsUnwindCall(i)) return true;
        }
        return false;
    }

    private bool IsUnwindCall(in A64Instruction i) =>
        i.Op == A64Op.Bl && i.Target != 0 && (i.Target == _beginCatch || i.Target == _endCatch || i.Target == _allocateException);

    /// <summary>The first instruction after the prologue (stack allocation, register saves, frame pointer).</summary>
    private ulong PrologueEnd(ulong start)
    {
        ulong at = start;
        for (int k = 0; k < 24 && _image.IsMapped(at, 4); k++, at += 4)
        {
            A64Instruction i = A64Decoder.DecodeAt(_image, at);
            bool part = (i.Op == A64Op.SubImm && !i.SetFlags && i.Rd == A64Instruction.Sp && i.Rn == A64Instruction.Sp) ||
                        (i.Op is A64Op.Stp or A64Op.Str && i.Rn == A64Instruction.Sp) ||
                        (i.Op == A64Op.AddImm && !i.SetFlags && i.Rd == 29 && i.Rn == A64Instruction.Sp) ||
                        i.Op == A64Op.Nop;
            if (!part) break;
        }
        return at;
    }

    /// <summary>
    /// Builds the try regions of a function whose exception table has landing pads that catch: tags each block
    /// with its region, puts a gate before each region's entry and a landing block before its handler. False
    /// when the shape is not one this handles.
    /// </summary>
    private bool PlanRegions(ItaniumExceptionTable table, List<ulong> pads, Dictionary<Block, A64Block> rawOf, Dictionary<ulong, Block> blockAt)
    {
        foreach (ulong pad in pads)
            if (!blockAt.ContainsKey(pad)) return Fail("landing pad not decoded");
        // A pad that ends a catch before beginning one passes the exception out of a handler it was raised in: it
        // leaves that catch and goes on to the handler around it. That end of a catch ends no handler.
        var passing = new HashSet<Block>();
        foreach (ulong address in pads)
        {
            Block b = blockAt[address];
            for (int hop = 0; hop < 4 && rawOf.TryGetValue(b, out A64Block? raw); hop++)
            {
                if (raw.Instructions.Any(i => i.Op == A64Op.Bl && i.Target == _beginCatch && _beginCatch != 0)) break;
                if (raw.Instructions.Count != 0 && raw.Instructions[^1].Op == A64Op.Bl && raw.Instructions[^1].Target == _endCatch && _endCatch != 0)
                {
                    passing.Add(b);
                    break;
                }
                if (b.Succs.Count != 1) break;
                b = b.Succs[0];
            }
        }
        bool EndsCatch(Block b) => !passing.Contains(b) && rawOf.TryGetValue(b, out A64Block? raw) && raw.Instructions.Count != 0 &&
                                   raw.Instructions[^1].Op == A64Op.Bl && raw.Instructions[^1].Target == _endCatch;
        HashSet<Block> Reach(Block from)
        {
            var seen = new HashSet<Block>();
            var work = new Stack<Block>();
            work.Push(from);
            while (work.Count > 0)
            {
                Block b = work.Pop();
                if (!seen.Add(b) || EndsCatch(b)) continue;
                foreach (Block s in b.Succs) work.Push(s);
            }
            return seen;
        }

        var sites = table.CallSites.Where(c => c.Catches && ProtectsProgramCalls(c)).ToList();
        var padSelector = new long[pads.Count];
        for (int i = 0; i < pads.Count; i++)
        {
            var filters = sites.Where(c => CanonicalPad(c.LandingPad) == pads[i]).Select(c => c.Filter).Distinct().ToList();
            if (filters.Count != 1) return Fail("a landing pad entered for different catch clauses");
            padSelector[i] = filters[0];
        }
        // A landing pad first tests the clause it was entered for: known here, so only one way is taken. (The pad
        // may copy the clause number elsewhere first, "mov x21, x1; ...; cmp w21, #1", and the test may come a
        // block or two later.)
        _decided.Clear();
        for (int t = 0; t < pads.Count; t++)
        {
            Block b = blockAt[pads[t]];
            var copies = new HashSet<byte> { 1 };
            for (int hop = 0; hop < 8 && rawOf.TryGetValue(b, out A64Block? raw); hop++)
            {
                int test = -1;
                for (int k = 0; k < raw.Instructions.Count - 1; k++)
                {
                    A64Instruction ins = raw.Instructions[k];
                    if (ins.Op == A64Op.SubImm && ins.SetFlags && ins.Rd == A64Instruction.Zr && copies.Contains(ins.Rn))
                    {
                        test = k;
                        continue;
                    }
                    if (ins.SetFlags || ins.Op is A64Op.FCmp or A64Op.FCmpe or A64Op.CcmpImm or A64Op.CcmpReg or A64Op.CcmnImm or A64Op.CcmnReg
                            or A64Op.FCcmp or A64Op.FCcmpe)
                        test = -1;
                    bool copy = (ins.Op == A64Op.Orr && ins.Rn == A64Instruction.Zr && ins.Amount == 0 && copies.Contains(ins.Rm)) ||
                                (ins.Op == A64Op.AddImm && !ins.SetFlags && ins.Imm == 0 && copies.Contains(ins.Rn));
                    foreach (byte r in copies.ToList())
                        if (A64Cfg.Writes(ins, r)) copies.Remove(r);
                    if (copy) copies.Add(ins.Rd);
                    if (ins.IsCall) copies.Clear();
                }
                if (raw.End == BlockEnd.Branch && b.Succs.Count == 2 && raw.Instructions[^1].Op == A64Op.BCond)
                {
                    A64Instruction branch = raw.Instructions[^1];
                    if (test >= 0 && branch.Cond is 0 or 1)
                    {
                        bool equal = padSelector[t] == raw.Instructions[test].Imm;
                        bool taken = branch.Cond == 0 ? equal : !equal;
                        Block dead = b.Succs[taken ? 1 : 0];
                        b.Succs.Remove(dead);
                        dead.Preds.Remove(b);
                        _decided.Add(b);
                    }
                    break;
                }
                // (A copy of the clause made in the last instruction of a block.)
                A64Instruction last = raw.Instructions[^1];
                if ((last.Op == A64Op.Orr && last.Rn == A64Instruction.Zr && last.Amount == 0 && copies.Contains(last.Rm)) ||
                    (last.Op == A64Op.AddImm && !last.SetFlags && last.Imm == 0 && copies.Contains(last.Rn)))
                    copies.Add(last.Rd);
                if (b.Succs.Count != 1 || raw.End is not (BlockEnd.FallThrough or BlockEnd.Jump)) break;
                b = b.Succs[0];
            }
        }

        // Pads whose code meets belong to one try region: clang gives calls pads of their own where the registers
        // need different fixing up before the shared handler.
        var reach = pads.Select(p => Reach(blockAt[p])).ToList();
        int[] parent = Enumerable.Range(0, pads.Count).ToArray();
        int Find(int x) => parent[x] == x ? x : parent[x] = Find(parent[x]);
        for (int i = 0; i < pads.Count; i++)
            for (int j = i + 1; j < pads.Count; j++)
                if (reach[i].Overlaps(reach[j])) parent[Find(i)] = Find(j);
        var roots = Enumerable.Range(0, pads.Count).Select(Find).Distinct().OrderBy(r => pads[r]).ToList();
        int count = roots.Count;
        int[] regionOfPad = Enumerable.Range(0, pads.Count).Select(i => roots.IndexOf(Find(i))).ToArray();
        int SitesOf(int pad) => sites.Count(c => CanonicalPad(c.LandingPad) == pads[pad]);
        var primary = new int[count];
        for (int t = 0; t < count; t++)
            primary[t] = Enumerable.Range(0, pads.Count).Where(i => regionOfPad[i] == t).OrderByDescending(SitesOf).ThenBy(i => pads[i]).First();
        for (int t = 0; t < count; t++) _fn.TryRegions.Add(new TryRegionInfo { Index = t, Funclet = pads[primary[t]] });
        int RegionOfCall(ulong address)
        {
            foreach (CallSite site in table.CallSites)
                if (address >= site.Start && address < site.End)
                    return site.Catches && ProtectsProgramCalls(site) && pads.IndexOf(CanonicalPad(site.LandingPad)) is int pad and >= 0 ? regionOfPad[pad] : -1;
            return -1;
        }
        var selector = new long[count];
        for (int t = 0; t < count; t++)
        {
            var filters = Enumerable.Range(0, pads.Count).Where(i => regionOfPad[i] == t).Select(i => padSelector[i]).Distinct().ToList();
            if (filters.Count != 1) return Fail("the landing pads of one try region enter different catch clauses");
            selector[t] = filters[0];
        }

        // The other pads of a region: their own code is dropped (the region is entered through its main pad), and
        // what they set before joining it is lost - unless the main pad sets it alike.
        var dropped = new HashSet<Block>();
        var padLost = new SortedSet<int>[count];
        // Per region, the pads entered on their own (the main pad first), where some leave values of their own.
        var keptPads = new Dictionary<int, List<int>>();
        Dictionary<Block, ulong>? functionLive = null;
        for (int t = 0; t < count; t++)
        {
            padLost[t] = [];
            HashSet<Block> main = reach[primary[t]];
            var others = Enumerable.Range(0, pads.Count).Where(i => regionOfPad[i] == t && i != primary[t]).ToList();
            var mainOwn = new HashSet<Block>(main);
            foreach (int other in others) mainOwn.ExceptWith(reach[other]);
            var mainWrites = new Dictionary<int, uint>();
            var mainWriter = new Dictionary<int, A64Instruction>();
            foreach (Block b in mainOwn)
                foreach (A64Instruction ins in rawOf[b].Instructions)
                    foreach (int v in WrittenVariables(ins))
                    {
                        mainWrites[v] = ins.Word;
                        mainWriter[v] = ins;
                    }
            foreach (int other in others)
            {
                // A copy of the main pad's own code sets up every register as the main pad does.
                bool copy = !NoPadCopies && CopyOfPad(blockAt[pads[other]], blockAt[pads[primary[t]]], main, rawOf, EndsCatch);
                // Where the other pad's own code sets a register the main pad's own code sets with another instruction,
                // what matters is what the two leave in the registers the code they share reads. (Elsewhere the
                // other pad's code is dropped as it always was.)
                bool setsDifferently = !copy && reach[other].Where(b => !main.Contains(b)).Any(b => rawOf[b].Instructions.Any(ins =>
                    !ins.IsCall && WrittenVariables(ins).Any(v => mainWrites.TryGetValue(v, out uint word) && word != ins.Word)));
                if (setsDifferently && !NoJoinLiveness)
                {
                    var lostHere = new SortedSet<int>();
                    functionLive ??= FunctionLiveIn(rawOf, address =>
                    {
                        foreach (CallSite site in table.CallSites)
                            if (address >= site.Start && address < site.End)
                                return site.LandingPad != 0 && blockAt.TryGetValue(CanonicalPad(site.LandingPad), out Block? landsAt) ? landsAt : null;
                        return null;
                    });
                    if (PadsDiffer(main, reach[other], blockAt[pads[primary[t]]], blockAt[pads[other]], rawOf, functionLive, lostHere) is { } differ)
                    {
                        // A pad that leaves its own values: kept, its code run where the exception came through it -
                        // which the region's way in learns from a number stored before each of its calls (see LiftLanding).
                        if (NoPadStates) return Fail("the landing pads of one try region set up registers differently" + (EhDebug ? $" ({differ})" : ""));
                        if (!keptPads.TryGetValue(t, out List<int>? kept)) keptPads[t] = kept = [primary[t]];
                        kept.Add(other);
                        continue;
                    }
                    padLost[t].UnionWith(lostHere);
                    foreach (Block b in reach[other])
                        if (!main.Contains(b))
                            dropped.Add(b);
                    continue;
                }
                foreach (Block b in reach[other])
                {
                    if (main.Contains(b)) continue;
                    dropped.Add(b);
                    if (copy) continue;
                    foreach (A64Instruction ins in rawOf[b].Instructions)
                        foreach (int v in ins.IsCall ? [] : WrittenVariables(ins))
                        {
                            if (mainWrites.TryGetValue(v, out uint word))
                            {
                                if (word != ins.Word)
                                    return Fail("the landing pads of one try region set up registers differently" + (EhDebug
                                        ? $" (0x{ins.Address:X} {ins} / 0x{mainWriter[v].Address:X} {mainWriter[v]})" : ""));
                                continue;
                            }
                            padLost[t].Add(v);
                        }
                }
            }
        }

        // Code reached neither from the entry nor from a landing pad - the ways the settled tests leave - is gone.
        var live = new HashSet<Block>();
        var walk = new Stack<Block>();
        walk.Push(_fn.Blocks[0]);
        for (int t = 0; t < count; t++) walk.Push(blockAt[pads[primary[t]]]);
        foreach (List<int> kept in keptPads.Values)
            foreach (int pad in kept)
                walk.Push(blockAt[pads[pad]]);
        while (walk.Count > 0)
        {
            Block b = walk.Pop();
            if (dropped.Contains(b) || !live.Add(b)) continue;
            foreach (Block s in b.Succs) walk.Push(s);
        }
        foreach (Block b in _fn.Blocks)
            if (!live.Contains(b)) dropped.Add(b);
        var parentBlocks = _fn.Blocks.Where(b => !dropped.Contains(b)).ToList();

        // The handlers: from each landing pad up to where it ends the catch.
        var handlerOf = new Dictionary<Block, int>();
        var continuations = new List<Block>[count];
        for (int t = 0; t < count; t++)
        {
            continuations[t] = [];
            Block pad = blockAt[pads[primary[t]]];
            var work = new Stack<Block>();
            work.Push(pad);
            if (keptPads.TryGetValue(t, out List<int>? keptHere))
                foreach (int k in keptHere)
                    work.Push(blockAt[pads[k]]);
            while (work.Count > 0)
            {
                Block b = work.Pop();
                if (handlerOf.TryGetValue(b, out int other))
                {
                    if (other != t) return Fail($"two handlers share code (0x{b.Start:X})");
                    continue;
                }
                handlerOf[b] = t;
                bool ends = EndsCatch(b);
                foreach (Block s in b.Succs)
                    if (ends)
                    {
                        if (!continuations[t].Contains(s)) continuations[t].Add(s);
                    }
                    else work.Push(s);
            }
        }
        var handlerCalls = new List<(int Handler, int Region)>();
        foreach (var (b, t) in handlerOf)
        {
            if (b.Preds.FirstOrDefault(p => !handlerOf.ContainsKey(p) && !dropped.Contains(p)) is { } outsider)
                return Fail($"a handler is also reached by the function's own code (0x{b.Start:X} from 0x{outsider.Start:X})");
            foreach (A64Instruction ins in rawOf[b].Instructions)
                if (ins.IsCall && !IsUnwindCall(ins) && RegionOfCall(ins.Address) is int u and >= 0) handlerCalls.Add((t, u));
        }
        for (int t = 0; t < count; t++)
            if (continuations[t].Any(handlerOf.ContainsKey)) return Fail("a catch continues inside a handler");

        // Which regions the calls of each block of the function's own code belong to (-1: none).
        var callRegions = new Dictionary<Block, HashSet<int>>();
        foreach (Block b in parentBlocks)
        {
            if (handlerOf.ContainsKey(b) || !rawOf.TryGetValue(b, out A64Block? raw)) continue;
            foreach (A64Instruction ins in raw.Instructions)
            {
                if (!ins.IsCall || IsUnwindCall(ins)) continue;
                if (!callRegions.TryGetValue(b, out HashSet<int>? set)) callRegions[b] = set = [];
                set.Add(RegionOfCall(ins.Address));
            }
        }
        // (A call that no landing pad protects cannot throw, or is outside every try: either way it belongs to no region.)
        if (callRegions.Values.Any(s => s.Count(r => r >= 0) > 1)) return Fail("a block mixes calls of different try regions");
        var protectedCalls = new List<Block>[count];
        for (int t = 0; t < count; t++)
            protectedCalls[t] = callRegions.Where(kv => kv.Value.Contains(t)).Select(kv => kv.Key).ToList();
        // A catch whose own code (the class test, the rethrow when it fails) another region protects, where that
        // region also protects calls of the function's own code: the try statement of the catch stands inside the
        // other region's. What the inner one protects reaches the outer handler too - by the rethrow - so the outer
        // region holds it all; clang lists those calls under the inner pad alone. (Where the other region protects
        // nothing outside the catch, it is a try statement inside the catch, which is not taken apart.)
        if (!NoEnclosingRegions)
            for (int round = 0; round < 4; round++)
            {
                bool grew = false;
                foreach (var (handler, region) in handlerCalls)
                {
                    if (handler == region || protectedCalls[region].Count == 0) continue;
                    foreach (Block b in protectedCalls[handler])
                        if (!protectedCalls[region].Contains(b))
                        {
                            protectedCalls[region].Add(b);
                            grew = true;
                        }
                }
                if (!grew) break;
            }

        // Control flow of the function's own code, with the exceptional edges from protected calls to where
        // their handler continues.
        var own = parentBlocks.Where(b => !handlerOf.ContainsKey(b)).ToList();
        var ownSet = new HashSet<Block>(own);
        var succs = new Dictionary<Block, List<Block>>();
        var preds = new Dictionary<Block, List<Block>>();
        foreach (Block b in own)
        {
            succs[b] = b.Succs.Where(ownSet.Contains).ToList();
            preds[b] = b.Preds.Where(ownSet.Contains).ToList();
        }
        for (int t = 0; t < count; t++)
            foreach (Block from in protectedCalls[t])
                foreach (Block to in continuations[t])
                    if (ownSet.Contains(to) && !succs[from].Contains(to))
                    {
                        succs[from].Add(to);
                        preds[to].Add(from);
                    }
        Dictionary<Block, Block> idom = X64Lifter.Dominators(own[0], succs, preds);
        bool Dominates(Block a, Block b)
        {
            for (Block? x = b; x != null; x = idom.TryGetValue(x, out Block? up) && !ReferenceEquals(up, x) ? up : null)
                if (ReferenceEquals(x, a)) return true;
            return false;
        }

        var found = new List<(int Region, Block Entry, HashSet<Block> Body)>();
        for (int t = 0; t < count; t++)
        {
            List<Block> must = protectedCalls[t];
            if (must.Count == 0 || must.Any(b => !idom.ContainsKey(b))) continue; // nothing in it can raise an exception
            Block entry = must[0];
            foreach (Block b in must.Skip(1))
                while (!Dominates(entry, b)) entry = idom[entry];
            HashSet<Block> Body(Block start)
            {
                var blocks = new HashSet<Block>(must) { start };
                var work = new Stack<Block>(must);
                while (work.Count > 0)
                {
                    Block b = work.Pop();
                    if (ReferenceEquals(b, start)) continue;
                    foreach (Block p in preds[b])
                        if (!continuations[t].Contains(p) && Dominates(start, p) && blocks.Add(p)) work.Push(p);
                }
                return blocks;
            }
            var body = Body(entry);
            // A way into the protected code that passes by its first block (code the compiler shares between
            // two paths, a branch around the first call): the try statement starts higher up, where all the ways
            // in meet.
            for (int round = 0; round < 8 && !NoWidenedTries; round++)
            {
                Block? stray = null;
                foreach (Block b in body)
                {
                    if (ReferenceEquals(b, entry)) continue;
                    foreach (Block p in preds[b])
                        if (!body.Contains(p) && !continuations[t].Contains(p)) { stray = p; break; }
                    if (stray != null) break;
                }
                if (stray == null) break;
                Block widened = entry;
                for (int guard = 0; guard < 256 && !Dominates(widened, stray) && idom.TryGetValue(widened, out Block? up) && !ReferenceEquals(up, widened); guard++)
                    widened = up;
                if (!Dominates(widened, stray) || ReferenceEquals(widened, entry)) break;
                entry = widened;
                body = Body(entry);
            }
            // The table lists the calls a landing pad protects, not where the try statement begins. Where its ways
            // part in a block that holds none of those calls, the statement begins no earlier than the branch that
            // ends the block: what stands before the branch - calls no pad protects among it, as the "new T()" of a
            // using statement - is before the try statement, and registers set there are set when the handler runs.
            if (!NoLateTryStarts && !must.Contains(entry) && rawOf.TryGetValue(entry, out A64Block? parting) && parting.Instructions.Count > 1 &&
                parting.End is BlockEnd.Branch or BlockEnd.Switch)
            {
                ulong at = parting.Instructions[^1].Address;
                if (!_lateStarts.Contains(at)) _newStarts.Add(at);
            }
            if (body.Any(continuations[t].Contains)) return Fail("the catch continues inside its own try region");
            if (ReferenceEquals(entry, own[0])) return Fail("try region entry not found");
            found.Add((t, entry, body));
        }

        // Outermost first: a region's code is carved out of the scope its try statement is in.
        var made = new List<(int Region, Block Entry, List<Block> Outside, HashSet<Block> Body)>();
        // (Of two with the same code, the one that protects the other's catch is around it.)
        foreach (var (t, entry, body) in found.OrderByDescending(f => f.Body.Count).ThenByDescending(f => handlerCalls.Any(h => h.Region == f.Region && h.Handler != f.Region)))
        {
            int outer = entry.Scope;
            if (body.Any(b => b.Scope != outer)) return Fail("try regions overlap");
            var outside = new List<Block>();
            // A handler of a try statement nested in this one runs inside it too: where it continues (the
            // shared code of a finally, say) is no way in from outside. (Funclets elsewhere; here pads are inline.)
            bool NestedHandler(Block p) => !NoNestedHandlerEntries && handlerOf.TryGetValue(p, out int u) && u != t &&
                                           found.Any(f => f.Region == u && f.Body.IsSubsetOf(body));
            foreach (Block b in body)
                foreach (Block p in b.Preds)
                {
                    if (body.Contains(p)) continue;
                    if (!ReferenceEquals(b, entry) && NestedHandler(p)) continue;
                    if (!ReferenceEquals(b, entry))
                        return Fail("try region entered in several places" + (Environment.GetEnvironmentVariable("REWIND_EH_DEBUG") != null ? $" (0x{b.Start:X} from 0x{p.Start:X}, entry 0x{entry.Start:X}, pred is {(handlerOf.ContainsKey(p) ? "a handler block" : continuations[t].Contains(p) ? "a continuation" : ownSet.Contains(p) ? "own code" : "other")})" : ""));
                    if (!outside.Contains(p)) outside.Add(p);
                }
            foreach (Block b in body) b.Scope = 2 * t;
            _fn.TryRegions[t].Outer = outer;
            made.Add((t, entry, outside, body));
        }
        // Every call a region protects is inside it (and not in one nested in it that catches for itself).
        foreach (var (b, regions) in callRegions)
            foreach (int r in regions)
                if (r >= 0 && b.Scope != 2 * r) return Fail("a protected call outside its try region");
        bool Encloses(int region, int scope)
        {
            for (int s = scope, guard = 0; s >= 0 && guard < 64; guard++, s = _fn.TryRegions[s >> 1].Outer)
                if (s == 2 * region) return true;
            return false;
        }
        // A handler's own calls are protected by a region around its try statement, if by any.
        foreach (var (handler, region) in handlerCalls)
            if (!Encloses(region, _fn.TryRegions[handler].Outer)) return Fail("try inside a catch clause");

        foreach (var (t, entry, outside, body) in made)
        {
            // Callee-saved registers the protected code writes: the unwinder gives the handler their values as
            // they were at the call that raised the exception, which one path into the handler cannot say.
            var lost = new SortedSet<int>(padLost[t]);
            foreach (Block b in body)
                foreach (A64Instruction ins in rawOf[b].Instructions)
                {
                    for (byte r = 19; r <= 29; r++)
                        if (A64Cfg.Writes(ins, r)) lost.Add(r);
                    if (A64Cfg.IsFpDestination(ins) && ins.Rd is >= 8 and < 16)
                        for (int lane = 0; lane < 2; lane++) lost.Add(LaneVar(ins.Rd, lane));
                    if (ins.Vector && ins.Op is A64Op.Ldr or A64Op.Ldp or A64Op.LdrLit)
                        foreach (byte v in ins.Op == A64Op.Ldp ? new[] { ins.Rd, ins.Ra } : new[] { ins.Rd })
                            if (v is >= 8 and < 16)
                                for (int lane = 0; lane < 2; lane++) lost.Add(LaneVar(v, lane));
                }

            // Registers the handler was found to use as they were when the exception was raised: a copy kept up to
            // date through the region - made at its start and after every change (see ThrowTimeRegisters). Only
            // where that is the whole story: no try region inside this one (whose handler could change them before
            // passing the exception on), the stack pointer left as it is (the copy's slot is found from it), and no
            // pad of its own setting the register.
            if (ThrowTimeRegisters.AnyFor(_fn.Address) && !made.Any(m => m.Region != t && m.Body.IsSubsetOf(body)) &&
                !body.Any(b => rawOf[b].Instructions.Any(WritesStackPointer)))
            {
                var copied = lost.Where(v => ThrowTimeRegisters.IsWanted(_fn.Address, t, v) && !padLost[t].Contains(v)).ToList();
                foreach (int v in copied) _throwTimeLoads.Add((t, v));
                if (copied.Count != 0)
                {
                    _throwTimeEntries[t] = copied;
                    foreach (Block b in body)
                        foreach (A64Instruction ins in rawOf[b].Instructions)
                        {
                            if (ins.IsCall) continue;
                            var written = WrittenVariables(ins).ToHashSet();
                            foreach (int v in copied)
                                if (written.Contains(v))
                                {
                                    if (!_throwTimeStores.TryGetValue(ins.Address, out List<(int, int)>? stores)) _throwTimeStores[ins.Address] = stores = [];
                                    stores.Add((t, v));
                                }
                        }
                }
            }

            var gate = new Block { Id = _fn.Blocks.Count, Start = entry.Start, End = entry.Start, Scope = _fn.TryRegions[t].Outer };
            _fn.Blocks.Add(gate);
            var landing = new Block { Id = _fn.Blocks.Count, Start = pads[primary[t]], End = pads[primary[t]], Scope = 2 * t + 1 };
            _fn.Blocks.Add(landing);
            // (The ways in as they are now: where a region around this one begins at the same block, its gate - made
            // just before - is what leads in, and the ways in found before lead to that gate.)
            List<Block> waysIn = NoSharedEntryGates ? outside : entry.Preds.Where(p => !body.Contains(p)).ToList();
            foreach (Block p in waysIn)
                for (int i = 0; i < p.Succs.Count; i++)
                    if (ReferenceEquals(p.Succs[i], entry))
                    {
                        p.Succs[i] = gate;
                        gate.Preds.Add(p);
                    }
            entry.Preds.RemoveAll(waysIn.Contains);
            gate.Succs.Add(landing);
            landing.Preds.Add(gate);
            gate.Succs.Add(entry);
            entry.Preds.Add(gate);
            Block pad = blockAt[pads[primary[t]]];
            landing.Succs.Add(pad);
            pad.Preds.Add(landing);
            // (Pads kept on their own: the way in goes on to the one the exception came through - see LiftLanding.)
            if (keptPads.TryGetValue(t, out List<int>? keptOfRegion))
                foreach (int k in keptOfRegion.Skip(1))
                {
                    Block keptPad = blockAt[pads[k]];
                    landing.Succs.Add(keptPad);
                    keptPad.Preds.Add(landing);
                }
            _gates[gate] = t;
            _landings[landing] = (t, selector[t], lost.ToList());
        }
        foreach (var (b, t) in handlerOf) b.Scope = 2 * t + 1;

        // Which pad each call of a region with kept pads unwinds to: stored before the call (see StorePadState).
        if (keptPads.Count != 0)
            foreach (Block b in parentBlocks)
                if (rawOf.TryGetValue(b, out A64Block? raw))
                    foreach (A64Instruction ins in raw.Instructions)
                    {
                        if (!ins.IsCall || IsUnwindCall(ins)) continue;
                        foreach (CallSite site in table.CallSites)
                        {
                            if (ins.Address < site.Start || ins.Address >= site.End) continue;
                            if (site.Catches && ProtectsProgramCalls(site) && pads.IndexOf(CanonicalPad(site.LandingPad)) is int padOfCall and >= 0 &&
                                keptPads.TryGetValue(regionOfPad[padOfCall], out List<int>? kept))
                                _padStates[ins.Address] = (regionOfPad[padOfCall], Math.Max(0, kept.IndexOf(padOfCall)));
                            break;
                        }
                    }
        return true;
    }

    private static readonly bool NoPadStates = Environment.GetEnvironmentVariable("REWIND_NO_PAD_STATES") != null;

    /// <summary>Call address -> the region and the number of the kept pad its exception goes through (0: the main pad).</summary>
    private readonly Dictionary<ulong, (int Region, int Pad)> _padStates = [];

    /// <summary>Where a region keeps the number of the pad an exception goes through (a slot of the lifter's own).</summary>
    private static long PadStateOffset(int region) => ThrowTimeRegisters.SlotOffset(region, 1000);

    /// <summary>Before a call of a region with pads kept on their own: which pad its exception goes through.</summary>
    private void StorePadState(ulong at)
    {
        if (_padStates.Count == 0 || !_padStates.TryGetValue(at, out var state)) return;
        _b.Store(_b.Add(Var(VarSp), C(VT.I64, PadStateOffset(state.Region))), C(VT.I32, state.Pad));
    }

    /// <summary>
    /// Whether a landing pad's own code, up to where it meets the main pad's, is a copy of the main pad's own code.
    /// clang gives each group of calls in a try a pad of its own and may copy the first steps of the handler (the
    /// test of the clause, the class test of the catch, the rethrow when it fails) into each pad, the copies
    /// meeting further on: in the catch block, say. Block for block the same instructions (where they are aside;
    /// a test turned round, its ways swapped, allowed), every way out paired with the main pad's, and the ways
    /// meeting the main pad's code where the main pad's own ways meet it. A copy sets every register as the main
    /// pad does, so entering the handler through the main pad loses nothing.
    /// </summary>
    private static bool CopyOfPad(Block other, Block main, HashSet<Block> mainReach, Dictionary<Block, A64Block> rawOf, Func<Block, bool> endsCatch)
    {
        Block PastJumps(Block b)
        {
            for (int hop = 0; hop < 4 && b.Succs.Count == 1 && rawOf.TryGetValue(b, out A64Block? raw) && raw.Instructions.Count == 1 &&
                              raw.Instructions[0].Op == A64Op.B; hop++)
                b = b.Succs[0];
            return b;
        }
        var paired = new Dictionary<Block, Block>();
        // (With each pair: whether x1 still holds the number of the clause the pad was entered for, on each side.)
        var work = new Stack<(Block Other, Block Main, bool ClauseOther, bool ClauseMain)>();
        work.Push((other, main, true, true));
        while (work.Count > 0)
        {
            var (o, m, clauseOther, clauseMain) = work.Pop();
            o = PastJumps(o);
            m = PastJumps(m);
            if (ReferenceEquals(o, m)) continue;
            if (mainReach.Contains(o) || !mainReach.Contains(m)) return false;
            if (paired.TryGetValue(o, out Block? before))
            {
                if (!ReferenceEquals(before, m)) return false;
                continue;
            }
            if (paired.Count >= 64) return false;
            paired[o] = m;
            if (!rawOf.TryGetValue(o, out A64Block? ro) || !rawOf.TryGetValue(m, out A64Block? rm)) return false;
            if (ro.Instructions.Count == 0 || rm.Instructions.Count == 0 || o.Succs.Count != m.Succs.Count || endsCatch(o) != endsCatch(m)) return false;
            // (A block that jumps on and one that runs into the next are alike: the way on is paired below.)
            int body = ro.Instructions.Count - (ro.Instructions[^1].IsBranch ? 1 : 0);
            if (body != rm.Instructions.Count - (rm.Instructions[^1].IsBranch ? 1 : 0) ||
                !SameCode(ro.Instructions, rm.Instructions, body, ref clauseOther, ref clauseMain))
                return false;
            bool plainOther = ro.End is BlockEnd.FallThrough or BlockEnd.Jump, plainMain = rm.End is BlockEnd.FallThrough or BlockEnd.Jump;
            if (plainOther != plainMain || (!plainOther && ro.End != rm.End)) return false;
            A64Instruction lastOther = ro.Instructions[^1], lastMain = rm.Instructions[^1];
            bool swapped = false;
            if (!plainOther && lastOther.IsBranch && !SameInstruction(lastOther, lastMain, branch: true))
            {
                if (o.Succs.Count != 2 || !TurnedRound(lastOther, lastMain)) return false;
                swapped = true;
            }
            for (int i = 0; i < o.Succs.Count; i++)
            {
                Block to = m.Succs[swapped ? 1 - i : i];
                // Where a catch ends, the handler goes on in the function's own code: the same code for both.
                if (endsCatch(o))
                {
                    if (!ReferenceEquals(PastJumps(o.Succs[i]), PastJumps(to))) return false;
                }
                else work.Push((o.Succs[i], to, clauseOther, clauseMain));
            }
        }
        return paired.Count != 0;
    }

    /// <summary>
    /// Whether the first <paramref name="count"/> instructions of two blocks do the same: the same instructions,
    /// where they stand aside, in an order that may differ only where it cannot matter - simple register work
    /// (moves, adds, compares, loads) that does not touch what the other one reads or writes. A copy of the clause
    /// number (x1, a small number, on entry to a pad) is the same copy made 32 or 64 bits wide. The clause flags
    /// say whether x1 still holds it, and are brought up to the end of the blocks.
    /// </summary>
    private static bool SameCode(List<A64Instruction> a, List<A64Instruction> b, int count, ref bool clauseA, ref bool clauseB)
    {
        bool[] ClauseBefore(List<A64Instruction> code, ref bool clause)
        {
            var at = new bool[count];
            for (int k = 0; k < count; k++)
            {
                at[k] = clause;
                if (code[k].IsCall || A64Cfg.Writes(code[k], 1)) clause = false;
            }
            return at;
        }
        bool[] inA = ClauseBefore(a, ref clauseA), inB = ClauseBefore(b, ref clauseB);
        bool ClauseCopy(in A64Instruction i) => i.Op == A64Op.Orr && i.Rn == A64Instruction.Zr && i.Rm == 1 && i.Amount == 0 && i.Shift == default;
        var match = new int[count];
        var taken = new bool[count];
        for (int i = 0; i < count; i++)
        {
            match[i] = -1;
            for (int j = 0; j < count && match[i] < 0; j++)
                if (!taken[j] && (SameInstruction(a[i], b[j], branch: false) ||
                                  (ClauseCopy(a[i]) && ClauseCopy(b[j]) && a[i].Rd == b[j].Rd && inA[i] && inB[j])))
                {
                    match[i] = j;
                    taken[j] = true;
                }
            if (match[i] < 0) return false;
        }
        // Two instructions that come in the other order on the other side must not depend on each other.
        for (int i = 0; i < count; i++)
            for (int k = i + 1; k < count; k++)
                if (match[i] > match[k] && !Commute(a[i], a[k])) return false;
        return true;
    }

    /// <summary>Two simple instructions (register moves, adds, compares, plain loads) that may run in either order.</summary>
    private static bool Commute(in A64Instruction p, in A64Instruction q)
    {
        if (!Effects(p, out var readsP, out var writesP) || !Effects(q, out var readsQ, out var writesQ)) return false;
        return !writesP.Overlaps(readsQ) && !writesP.Overlaps(writesQ) && !writesQ.Overlaps(readsP);
    }

    private static readonly bool NoJoinLiveness = Environment.GetEnvironmentVariable("REWIND_NO_JOIN_LIVENESS") != null;

    /// <summary>
    /// Whether two landing pads of one region leave different values in a register that the code they share - or
    /// what follows it - can read (null: they do not; else what differs). Only the code of each pad that leads to
    /// the shared code counts (not a path that throws). A register only the other pad sets is added to
    /// <paramref name="lost"/>, as the other pad's own code is dropped; one only the main pad sets, where it can be
    /// read, differs. Registers no shared code can read before writing them may be set any way.
    /// </summary>
    private static string? PadsDiffer(HashSet<Block> main, HashSet<Block> other, Block mainPad, Block otherPad, Dictionary<Block, A64Block> rawOf,
        Dictionary<Block, ulong> functionLive, SortedSet<int> lost)
    {
        var shared = new HashSet<Block>(main);
        shared.IntersectWith(other);
        if (shared.Count == 0) return "no shared code";
        // The own code of each pad that leads into the shared code, in a line (no ways that part and both join).
        List<Block>? Leading(HashSet<Block> reach, Block pad)
        {
            var line = new List<Block>();
            for (Block b = pad; !shared.Contains(b); )
            {
                if (line.Count > 32 || !rawOf.ContainsKey(b)) return null;
                line.Add(b);
                var onward = b.Succs.Where(s => reach.Contains(s) && (shared.Contains(s) || Reaches(s, shared, reach))).ToList();
                if (onward.Count != 1) return null;
                b = onward[0];
            }
            return line;
        }
        List<Block>? mainLine = Leading(main, mainPad), otherLine = Leading(other, otherPad);
        if (mainLine == null || otherLine == null) return "pad code that parts before the shared code";
        // What the other pad's own code sets that the main pad's does not: lost, as before (its code is dropped).
        foreach (Block b in other)
            if (!main.Contains(b))
                foreach (A64Instruction ins in rawOf[b].Instructions)
                    if (!ins.IsCall)
                        foreach (int v in WrittenVariables(ins))
                            if (!mainLine.Any(m => rawOf[m].Instructions.Any(i => WrittenVariables(i).Contains(v))))
                                lost.Add(v);

        ulong live = SharedLiveIn(shared, functionLive, mainLine.Count == 0 ? mainPad : mainLine[^1], otherLine.Count == 0 ? otherPad : otherLine[^1]);
        // SIMD registers: no values are worked out for them; the two must set them with the same instructions.
        List<A64Instruction> LaneWriters(List<Block> line) =>
            line.SelectMany(b => rawOf[b].Instructions).Where(i => !i.IsCall && WrittenVariables(i).Any(v => v > 30)).ToList();
        List<A64Instruction> lanesA = LaneWriters(mainLine), lanesB = LaneWriters(otherLine);
        if (lanesA.Count != lanesB.Count || lanesA.Zip(lanesB).Any(p => !SameInstruction(p.First, p.Second, branch: false)))
            return "SIMD registers set differently";
        Dictionary<int, string>? mainValues = PadValues(mainLine, rawOf), otherValues = PadValues(otherLine, rawOf);
        if (mainValues == null || otherValues == null) return "pad code not followed";
        for (int v = 0; v <= 30; v++)
        {
            if ((live & (1UL << v)) == 0) continue;
            string va = mainValues.GetValueOrDefault(v, $"in{v}"), vb = otherValues.GetValueOrDefault(v, $"in{v}");
            // (What a call leaves in a register it does not return in means nothing: compiled code reads no register
            // that is junk on one of the ways in. Only calls, taken here to read every argument register, seem to.)
            if (va == vb || va == Clobbered || vb == Clobbered) continue;
            return $"x{v}: {vb} / {va}";
        }
        return null;
    }

    private const string Clobbered = "clobbered";

    /// <summary>
    /// What each general register holds after a pad's own code (straight-line, from the pad's first instruction): an
    /// expression of what the registers held on entry ("in1" is the clause number), the instructions and the calls
    /// made. Null where an instruction is not one followed here or the stack pointer changes.
    /// </summary>
    private static Dictionary<int, string>? PadValues(List<Block> line, Dictionary<Block, A64Block> rawOf)
    {
        var value = new Dictionary<int, string>();
        string V(int r) => r == A64Instruction.Zr ? "0" : value.TryGetValue(r, out string? s) ? s : $"in{r}";
        int stores = 0;
        foreach (A64Instruction ins in line.SelectMany(b => rawOf[b].Instructions))
        {
            if (ins.IsBranch) continue;
            if (ins.IsCall)
            {
                // The result of a call is that function of the argument registers; the others it may change are junk.
                string args = string.Join(",", Enumerable.Range(0, 8).Select(V));
                string result = $"call {(ins.Op == A64Op.Bl ? $"0x{ins.Target:X}" : V(ins.Rn))}({args}) #{stores}";
                for (int r = 1; r <= 18; r++) value[r] = Clobbered;
                value[30] = Clobbered;
                value[0] = result;
                stores++;
                continue;
            }
            if (WritesStackPointer(ins)) return null;
            if (ins.Op is A64Op.Str or A64Op.Stp or A64Op.Stlr or A64Op.St1Lane)
            {
                stores++;
                continue;
            }
            ulong reads = GeneralReads(ins);
            if (reads == (1UL << 31) - 1) return null;
            // A register copy is the value copied (at either width, for the clause number, which fits in 32 bits).
            if (ins.Op == A64Op.Orr && !ins.SetFlags && ins.Rn == A64Instruction.Zr && ins.Amount == 0 && ins.Rd <= 30)
            {
                string copied = V(ins.Rm);
                value[ins.Rd] = ins.Is64 || copied == "in1" ? copied : $"w({copied})";
                continue;
            }
            A64Instruction shape = ins;
            shape.Address = 0;
            shape.Word = 0;
            shape.Rd = shape.Rn = shape.Rm = shape.Ra = 0;
            var operands = new List<string>();
            for (int r = 0; r <= 30; r++)
                if ((reads & (1UL << r)) != 0) operands.Add(V(r));
            if (ins.Op is A64Op.Ldr or A64Op.Ldp && ins.Rn == A64Instruction.Sp) operands.Add("sp");
            string made = $"{shape}({string.Join(",", operands)})" + (ins.Op is A64Op.Ldr or A64Op.Ldp or A64Op.LdrLit ? $" #{stores}" : "");
            int k = 0;
            foreach (int v in WrittenVariables(ins))
                if (v <= 30)
                    value[v] = $"{made}.{k++}";
        }
        return value;
    }

    private static bool Reaches(Block from, HashSet<Block> target, HashSet<Block> within)
    {
        var seen = new HashSet<Block>();
        var work = new Stack<Block>();
        work.Push(from);
        while (work.Count > 0)
        {
            Block b = work.Pop();
            if (target.Contains(b)) return true;
            if (!seen.Add(b)) continue;
            foreach (Block s in b.Succs)
                if (within.Contains(s))
                    work.Push(s);
        }
        return false;
    }

    /// <summary>
    /// The general registers (a mask of x0-x30) each block of the function can read before writing them: worked out
    /// over all of its code, a protected call also reading what its landing pad can. Where control goes on to code
    /// not decoded, or the function returns, every register counts as read.
    /// </summary>
    private static Dictionary<Block, ulong> FunctionLiveIn(Dictionary<Block, A64Block> rawOf, Func<ulong, Block?> padOfCall)
    {
        const ulong All = (1UL << 31) - 1;
        var liveIn = new Dictionary<Block, ulong>();
        var blocks = rawOf.Keys.OrderByDescending(b => b.Start).ToList();
        bool changed = true;
        for (int round = 0; changed && round < 200; round++)
        {
            changed = false;
            foreach (Block b in blocks)
            {
                A64Block raw = rawOf[b];
                ulong live = 0;
                if (b.Succs.Count == 0)
                    live = raw.Instructions.Count != 0 && raw.Instructions[^1].Op is A64Op.Ret or A64Op.Br ? All : 0;
                foreach (Block s in b.Succs) live |= rawOf.ContainsKey(s) ? liveIn.GetValueOrDefault(s) : All;
                for (int k = raw.Instructions.Count - 1; k >= 0; k--)
                {
                    A64Instruction ins = raw.Instructions[k];
                    for (byte r = 0; r <= 30; r++)
                        if (A64Cfg.Writes(ins, r)) live &= ~(1UL << r);
                    live |= GeneralReads(ins);
                    // (A call that can raise an exception goes on to its landing pad, with what it left in the registers.)
                    if (ins.IsCall && padOfCall(ins.Address) is { } pad) live |= liveIn.GetValueOrDefault(pad, All) & ~CallerSaved;
                }
                if (!liveIn.TryGetValue(b, out ulong before) || before != live)
                {
                    liveIn[b] = live;
                    changed = true;
                }
            }
        }
        if (changed)
            foreach (Block b in blocks) liveIn[b] = All; // did not settle: everything counts
        return liveIn;
    }

    /// <summary>x0-x18 and x30: what a call may leave changed.</summary>
    private const ulong CallerSaved = (1UL << 19) - 1 | 1UL << 30;

    /// <summary>
    /// The general registers (a mask of x0-x30) the shared code of two pads can read before writing them, where it is
    /// entered from the last block of each pad's own code (or at that block itself, where the pad has none of its own).
    /// </summary>
    private static ulong SharedLiveIn(HashSet<Block> shared, Dictionary<Block, ulong> liveIn, Block mainEnd, Block otherEnd)
    {
        const ulong All = (1UL << 31) - 1;
        ulong at = 0;
        foreach (Block end in new[] { mainEnd, otherEnd })
        {
            if (shared.Contains(end)) at |= liveIn.GetValueOrDefault(end, All);
            foreach (Block s in end.Succs)
                if (shared.Contains(s))
                    at |= liveIn.GetValueOrDefault(s, All);
        }
        return at;
    }

    /// <summary>The general registers an instruction can read (a mask of x0-x30); all of them for one not known here.</summary>
    private static ulong GeneralReads(in A64Instruction i)
    {
        const ulong All = (1UL << 31) - 1;
        ulong m = 0;
        void R(byte r)
        {
            if (r <= 30) m |= 1UL << r;
        }
        switch (i.Op)
        {
            case A64Op.Adr or A64Op.Adrp or A64Op.MovZ or A64Op.MovN or A64Op.LdrLit or A64Op.B or A64Op.BCond or A64Op.Nop or A64Op.Barrier
                or A64Op.Clrex or A64Op.Brk or A64Op.Udf or A64Op.Hlt or A64Op.Mrs:
                return 0;
            case A64Op.MovK: R(i.Rd); return m;
            case A64Op.AddImm or A64Op.SubImm or A64Op.AndImm or A64Op.OrrImm or A64Op.EorImm or A64Op.Sbfm or A64Op.Ubfm
                or A64Op.Rbit or A64Op.Rev16 or A64Op.Rev32 or A64Op.Rev or A64Op.Clz or A64Op.Cls or A64Op.CcmpImm or A64Op.CcmnImm or A64Op.Prfm:
                R(i.Rn); return m;
            case A64Op.Bfm: R(i.Rn); R(i.Rd); return m;
            case A64Op.Extr or A64Op.AddReg or A64Op.SubReg or A64Op.AddExt or A64Op.SubExt or A64Op.And or A64Op.Bic or A64Op.Orr or A64Op.Orn
                or A64Op.Eor or A64Op.Eon or A64Op.Adc or A64Op.Sbc or A64Op.Csel or A64Op.Csinc or A64Op.Csinv or A64Op.Csneg or A64Op.Udiv
                or A64Op.Sdiv or A64Op.Lslv or A64Op.Lsrv or A64Op.Asrv or A64Op.Rorv or A64Op.Smulh or A64Op.Umulh or A64Op.CcmpReg or A64Op.CcmnReg:
                R(i.Rn); R(i.Rm); return m;
            case A64Op.Madd or A64Op.Msub or A64Op.Smaddl or A64Op.Smsubl or A64Op.Umaddl or A64Op.Umsubl:
                R(i.Rn); R(i.Rm); R(i.Ra); return m;
            case A64Op.Cbz or A64Op.Cbnz or A64Op.Tbz or A64Op.Tbnz: R(i.Rd); return m;
            // A call reads the argument registers (and x8, an indirect result's address); a return what it returns.
            case A64Op.Bl: return 0x1FF;
            case A64Op.Blr: R(i.Rn); return m | 0x1FF;
            case A64Op.Br: R(i.Rn); return m;
            case A64Op.Ret: return All;
            case A64Op.Ldr or A64Op.Ldp or A64Op.Ldxr or A64Op.Ldaxr or A64Op.Ldar:
                R(i.Rn);
                if (i.Mode == A64Mode.RegOffset) R(i.Rm);
                return m;
            case A64Op.Str or A64Op.Stlr:
                R(i.Rn);
                if (i.Mode == A64Mode.RegOffset) R(i.Rm);
                if (!i.Vector) R(i.Rd);
                return m;
            case A64Op.Stp:
                R(i.Rn);
                if (!i.Vector)
                {
                    R(i.Rd);
                    R(i.Ra);
                }
                return m;
            case A64Op.FMovFromGp or A64Op.FMovFromGpHigh or A64Op.DupGp or A64Op.InsGp or A64Op.Scvtf or A64Op.Ucvtf:
                R(i.Rn); return m;
            case A64Op.Ld1Lane or A64Op.St1Lane or A64Op.Ld1R:
                R(i.Rn); return m;
            case A64Op.FMov or A64Op.FMovImm or A64Op.FMovToGp or A64Op.FMovToGpHigh or A64Op.FAbs or A64Op.FNeg or A64Op.FSqrt or A64Op.FCvt
                or A64Op.FRint or A64Op.FAdd or A64Op.FSub or A64Op.FMul or A64Op.FDiv or A64Op.FMax or A64Op.FMin or A64Op.FMaxNm or A64Op.FMinNm
                or A64Op.FNMul or A64Op.FMAdd or A64Op.FMSub or A64Op.FNMAdd or A64Op.FNMSub or A64Op.FCmp or A64Op.FCmpe or A64Op.FCcmp or A64Op.FCcmpe
                or A64Op.FCsel or A64Op.FCvtToInt or A64Op.Movi or A64Op.VMov or A64Op.Dup or A64Op.DupScalar or A64Op.Ins or A64Op.Umov or A64Op.Smov
                or A64Op.VAnd or A64Op.VOrr or A64Op.VEor or A64Op.VBic or A64Op.VFAdd or A64Op.VFSub or A64Op.VFMul or A64Op.VFDiv:
                return 0;
            default:
                return All;
        }
    }

    /// <summary>What a simple instruction reads and writes (registers 0-30, 32 the stack pointer, 64 the flags); false for any other.</summary>
    private static bool Effects(in A64Instruction i, out HashSet<int> reads, out HashSet<int> writes)
    {
        HashSet<int> read = [], written = [];
        reads = read;
        writes = written;
        const int Flags = 64;
        void Read(byte r)
        {
            if (r != A64Instruction.Zr) read.Add(r);
        }
        void Write(byte r)
        {
            if (r != A64Instruction.Zr) written.Add(r);
        }
        switch (i.Op)
        {
            case A64Op.Orr when !i.SetFlags:
                Read(i.Rn);
                Read(i.Rm);
                Write(i.Rd);
                return true;
            case A64Op.AddImm or A64Op.SubImm:
                Read(i.Rn);
                Write(i.Rd);
                if (i.SetFlags) writes.Add(Flags);
                return true;
            case A64Op.MovZ or A64Op.MovN or A64Op.Adr or A64Op.Adrp:
                Write(i.Rd);
                return true;
            case A64Op.Ldr when !i.Vector && i.Mode is A64Mode.Offset or A64Mode.RegOffset:
                Read(i.Rn);
                if (i.Mode == A64Mode.RegOffset) Read(i.Rm);
                Write(i.Rd);
                return true;
            default:
                return false;
        }
    }

    /// <summary>Two instructions alike but for where they stand (and, for branches, where they go).</summary>
    private static bool SameInstruction(A64Instruction a, A64Instruction b, bool branch)
    {
        a.Address = b.Address = 0;
        a.Word = b.Word = 0;
        if (branch) a.Target = b.Target = 0;
        return a.Equals(b);
    }

    /// <summary>Two conditional branches that test the same thing the other way round.</summary>
    private static bool TurnedRound(A64Instruction a, A64Instruction b)
    {
        switch (b.Op)
        {
            case A64Op.Tbz: b.Op = A64Op.Tbnz; break;
            case A64Op.Tbnz: b.Op = A64Op.Tbz; break;
            case A64Op.Cbz: b.Op = A64Op.Cbnz; break;
            case A64Op.Cbnz: b.Op = A64Op.Cbz; break;
            case A64Op.BCond when b.Cond < 14: b.Cond ^= 1; break;
            default: return false;
        }
        return SameInstruction(a, b, branch: true);
    }

    /// <summary>Whether an instruction sets the stack pointer (a dynamic allocation, a write-back to sp).</summary>
    private static bool WritesStackPointer(A64Instruction ins) =>
        (ins.Rd == A64Instruction.Sp && !ins.IsBranch && !ins.IsCall) || (ins.Mode is A64Mode.PreIndex or A64Mode.PostIndex && ins.Rn == A64Instruction.Sp);

    /// <summary>After an instruction that changes a register a handler reads: its copy (see ThrowTimeRegisters).</summary>
    private void StoreThrowTimeCopies(ulong at)
    {
        if (_throwTimeStores.Count == 0 || !_throwTimeStores.TryGetValue(at, out List<(int Region, int Variable)>? stores)) return;
        foreach (var (region, variable) in stores)
            _b.Store(_b.Add(Var(VarSp), C(VT.I64, ThrowTimeRegisters.SlotOffset(region, variable))), Var(variable));
    }

    /// <summary>A branch whose way was settled before lifting: a plain jump to the one successor left.</summary>
    private bool LiftDecided(Block block)
    {
        if (!_decided.Contains(block) || block.Succs.Count != 1) return false;
        _b.Raw(Op.Jump, VT.None);
        return true;
    }

    /// <summary>The variables an instruction writes: general registers, and all four lanes of a SIMD/FP register it sets.</summary>
    private static IEnumerable<int> WrittenVariables(A64Instruction ins)
    {
        for (byte r = 0; r <= 30; r++)
            if (A64Cfg.Writes(ins, r)) yield return r;
        var vectors = new List<byte>();
        if (A64Cfg.IsFpDestination(ins)) vectors.Add(ins.Rd);
        if (ins.Vector && ins.Op is A64Op.Ldr or A64Op.Ldp or A64Op.LdrLit)
        {
            vectors.Add(ins.Rd);
            if (ins.Op == A64Op.Ldp) vectors.Add(ins.Ra);
        }
        foreach (byte v in vectors)
            for (int lane = 0; lane < 4; lane++) yield return LaneVar(v, lane);
    }

    /// <summary>The gate of a try region: "was an exception raised in the region?", the way into the handler.</summary>
    private void LiftGate(Block block, int region)
    {
        _b.CurrentAddr = block.Start;
        if (_throwTimeEntries.TryGetValue(region, out List<int>? copied))
            foreach (int variable in copied)
                _b.Store(_b.Add(Var(VarSp), C(VT.I64, ThrowTimeRegisters.SlotOffset(region, variable))), Var(variable));
        Node raised = _b.Raw(Op.Idiom, VT.I1);
        raised.Imm = (long)IdiomKind.TryEntry;
        raised.Aux = region;
        _b.Raw(Op.Branch, VT.None, raised);
    }

    /// <summary>
    /// Entering a landing pad: the exception in x0 (only handed to __cxa_begin_catch), the clause in x1, the
    /// scratch registers undefined, the callee-saved registers the region changes lost.
    /// </summary>
    private void LiftLanding(Block block, (int Region, long Selector, List<int> Lost) landing)
    {
        _b.CurrentAddr = block.Start;
        Clobber();
        SetVar(1, C(VT.I64, landing.Selector));
        foreach (int variable in landing.Lost)
        {
            if (_throwTimeLoads.Contains((landing.Region, variable)))
            {
                SetVar(variable, _b.Load(_b.Add(Var(VarSp), C(VT.I64, ThrowTimeRegisters.SlotOffset(landing.Region, variable))), VarTypes[variable]));
                continue;
            }
            Node lost = _b.Raw(Op.Idiom, VarTypes[variable]);
            lost.Imm = (long)IdiomKind.LostRegister;
            lost.Aux = variable;
            SetVar(variable, lost);
        }
        // Pads kept on their own: on to the one the exception came through, by the number stored before the call.
        if (block.Succs.Count > 1)
        {
            Node which = _b.Load(_b.Add(Var(VarSp), C(VT.I64, PadStateOffset(landing.Region))), VT.I32);
            Node sw = _b.Raw(Op.Switch, VT.None, which);
            sw.Aux = new List<Block>(block.Succs);
            return;
        }
        _b.Raw(Op.Jump, VT.None);
    }

    /// <summary>What a call leaves undefined: the scratch registers, the flags, the upper halves of v8-v15.</summary>
    private void Clobber()
    {
        for (int r = 0; r <= 18; r++) SetVar(r, _b.Undef(VT.I64));
        SetVar(30, _b.Undef(VT.I64));
        for (int v = 0; v < 32; v++)
        {
            if (v is < 8 or >= 16)
            {
                SetLane(v, 0, _b.Undef(VT.I32));
                SetLane(v, 1, _b.Undef(VT.I32));
            }
            SetLane(v, 2, _b.Undef(VT.I32));
            SetLane(v, 3, _b.Undef(VT.I32));
        }
        SetVar(VarFlags, _b.Undef(VT.Flags));
    }

    /// <summary>The runtime's own calls in a handler: they stand for the catch and are not calls of the program.</summary>
    private bool LiftUnwindCall(in A64Instruction i)
    {
        if (!IsUnwindCall(i) || (_block.Scope & 1) == 0 || _block.Scope < 0) return false;
        int region = _block.Scope >> 1;
        Clobber();
        if (i.Target == _beginCatch)
        {
            // The caught object: the wrapper, whose first field is the managed exception.
            Node wrapper = _b.Raw(Op.Idiom, VT.I64);
            wrapper.Imm = (long)IdiomKind.CaughtWrapper;
            wrapper.Aux = region;
            SetVar(0, wrapper);
        }
        else if (i.Target == _allocateException)
        {
            // The copy of the wrapper that "throw e" throws: memory of its own, like the frame slot MSVC uses.
            SetVar(0, _b.Add(Var(VarSp), C(VT.I64, -0x300000 - 0x1000L * region)));
        }
        return true;
    }
}
