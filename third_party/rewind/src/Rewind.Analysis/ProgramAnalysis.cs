using Rewind.Analysis.Abi;
using Rewind.Analysis.Ir;
using Rewind.Analysis.Runtime;
using Rewind.Analysis.X64;
using Rewind.Model;

namespace Rewind.Analysis;

/// <summary>What a direct call target is, in program terms.</summary>
public sealed class CallTarget
{
    public HelperInfo? Helper;
    public List<MethodDef> Methods = [];
    public List<MethodInst> Insts = [];
    /// <summary>The address is the native implementation of these "extern" methods, not their generated wrapper.</summary>
    public bool Forwarded;
    public bool IsManaged => Methods.Count != 0 || Insts.Count != 0;
}

/// <summary>Everything about one loaded program that per-function analysis needs.</summary>
public sealed class ProgramAnalysis
{
    public bool direct_bodies { get; init; }
    public Il2CppModel Model { get; }
    public ModelCodeContext Context { get; }
    public RuntimeHelpers Helpers { get; }
    public LayoutCalculator Layouts { get; }
    /// <summary>What lies where in the replicated memory of networked objects (Photon Fusion).</summary>
    public ReplicatedLayout Replicated { get; }
    public CallingConvention Abi { get; }
    public DefaultsTable Defaults { get; }
    public KlassLayout Klass { get; }

    private readonly Dictionary<ulong, CallShape?> _shapes = [];

    private static readonly bool NoSlotInvokers = Environment.GetEnvironmentVariable("REWIND_NO_SLOT_INVOKERS") != null;
    private readonly System.Collections.Concurrent.ConcurrentDictionary<ulong, SlotInvoker?> _slotInvokers = new();

    /// <summary>
    /// The function at <paramref name="address"/> when it is an invoker specialized for one slot of the class's
    /// table (see SlotInvoker): only for a function no table or library names, and under the Windows x64
    /// convention, which numbers integer and floating point arguments in one sequence.
    /// </summary>
    public SlotInvoker? SlotInvokerAt(ulong address)
    {
        if (NoSlotInvokers || address == 0 || Model.Image.Arch != Rewind.Binary.CpuArch.X64 || !Abi.Regs.SharedPositions) return null;
        return _slotInvokers.GetOrAdd(address, at =>
        {
            CallTarget target = Resolve(at);
            if (target.IsManaged || target.Helper != null || Helpers.At(at) != null) return null;
            return SlotInvoker.Recognize(Context, Klass, at);
        });
    }

    /// <summary>
    /// Native functions that implement managed "extern" methods, found from the binary itself: the wrapper
    /// IL2CPP generates for an internal call does nothing but hand its arguments to the implementation, so
    /// whatever such a wrapper jumps to is that method. Callers usually call the implementation directly.
    /// </summary>
    public Dictionary<ulong, List<MethodDef>> ForwardedMethods { get; } = [];
    public Dictionary<ulong, List<MethodInst>> ForwardedInsts { get; } = [];

    /// <summary>Unlisted functions whose code equals that of listed methods exactly (see <see cref="CopyMatcher"/>).</summary>
    public CopyMatcher.Result ExactCopies { get; private set; } = new();
    private readonly Dictionary<ulong, CallTarget> _copyTargets = [];

    /// <summary>Unlisted functions identified as private copies of managed methods (see <see cref="InlineCopyFinder"/>).</summary>
    public Dictionary<ulong, InlineCopy> InlineCopies { get; private set; } = [];

    /// <summary>Unlisted functions that are a listed method compiled again, differently (see <see cref="NearCopyFinder"/>): copy to method address.</summary>
    public Dictionary<ulong, List<ulong>> NearCopies { get; private set; } = [];

    /// <summary>
    /// Unlisted functions that may be a listed method's copy, with the methods each is compared with when a
    /// caller needs to know (see <see cref="CopyByRecovery"/>).
    /// </summary>
    public Dictionary<ulong, NearCopyFinder.Candidates> CopyCandidates { get; private set; } = [];

    private Recover.AccessorIndex? _accessors;
    /// <summary>Which method of a class is the plain accessor of which field (computed on demand).</summary>
    public Recover.AccessorIndex Accessors => _accessors ??= new Recover.AccessorIndex(this);

    private Dictionary<MethodDef, List<MethodInst>>? _instsOf;

    /// <summary>The compiled instantiations of a generic method or of a method of a generic type.</summary>
    public IReadOnlyList<MethodInst> InstsOf(MethodDef method) =>
        InstTable().TryGetValue(method, out List<MethodInst>? found) ? found : [];

    private Dictionary<MethodDef, List<MethodInst>> InstTable()
    {
        if (_instsOf != null) return _instsOf;
        var table = new Dictionary<MethodDef, List<MethodInst>>();
        foreach (MethodInst inst in Model.MethodInsts)
        {
            if (inst.Address == 0) continue;
            if (!table.TryGetValue(inst.Method, out List<MethodInst>? list)) table[inst.Method] = list = [];
            list.Add(inst);
        }
        return _instsOf = table;
    }

    private static readonly bool no_inline = Environment.GetEnvironmentVariable("REWIND_NO_INLINE") == "1";
    private Dictionary<ulong, Rewind.Binary.FunctionRange>? _ranges;
    private readonly Dictionary<ulong, CxxFunctionInfo?> _cxx = [];

    /// <summary>The unwind-table entry of the function starting at <paramref name="address"/>, if it has one.</summary>
    public Rewind.Binary.FunctionRange? RangeOf(ulong address) =>
        RangeTable().TryGetValue(address, out Rewind.Binary.FunctionRange found) ? found : null;

    private Dictionary<ulong, Rewind.Binary.FunctionRange> RangeTable()
    {
        if (_ranges != null) return _ranges;
        var table = new Dictionary<ulong, Rewind.Binary.FunctionRange>();
        foreach (Rewind.Binary.FunctionRange f in Model.Image.FunctionTable)
            if (!f.Chained)
                table.TryAdd(f.Start, f);
        return _ranges = table;
    }

    // (One table for the program and every fork of it, made by whoever asks first.)
    private readonly Lazy<(Dictionary<ulong, PInvokeImport> BySlot, Dictionary<MethodDef, PInvokeImport> ByMethod)> _pinvoke;

    private (Dictionary<ulong, PInvokeImport> BySlot, Dictionary<MethodDef, PInvokeImport> ByMethod) PInvoke => _pinvoke.Value;

    private (Dictionary<ulong, PInvokeImport>, Dictionary<MethodDef, PInvokeImport>) ScanPInvoke(import_entry[]? entries = null)
    {
        var bySlot = new Dictionary<ulong, PInvokeImport>();
        var byMethod = new Dictionary<MethodDef, PInvokeImport>();
        var shared = new HashSet<ulong>();
        var imports = entries == null ? PInvokeImports.Scan(Model, Helpers, Context) :
            entries.Select(i => new PInvokeImport(Model.Methods[i.method], i.module, i.entry_point, i.convention, i.charset, i.no_mangle, i.last_error, i.slot));
        foreach (PInvokeImport import in imports)
        {
            byMethod[import.Method] = import;
            if (!bySlot.TryAdd(import.CacheSlot, import)) shared.Add(import.CacheSlot);
        }
        foreach (ulong slot in shared) bySlot.Remove(slot); // two declarations, one cache: not a usable key
        return (bySlot, byMethod);
    }

    /// <summary>
    /// Set by the method pipeline: the check for a function that its caller names (it is handed a method's
    /// descriptor): whether, read as the listed method at the given address, it uses what that method uses.
    /// </summary>
    public Func<ulong, ulong[], bool>? NamedVerifier { get; set; }

    /// <summary>What listed methods use (see MethodPipeline.Uses; null: not recovered completely), by address.</summary>
    public Dictionary<ulong, string?> OwnUses { get; } = [];

    /// <summary>
    /// Whether what is being translated right now is the method a recovery was asked for (and not one recovered
    /// on the way), and how many translations are under way inside one another.
    /// </summary>
    /// <summary>How many functions that a caller named were checked, how many were copies, and the time it took.</summary>
    public int NamedChecks, NamedCopies;
    public long NamedCheckTime;
    private static readonly bool CopyTrace = Environment.GetEnvironmentVariable("REWIND_COPY_TRACE") != null;

    /// <summary>
    /// The functions being checked right now as copies of a method: there, the function is read as that method -
    /// in the two readings the check compares, not in what those ask for in turn (the statements of another
    /// method are the same whether or not a check is under way).
    /// </summary>
    private readonly HashSet<(ulong, MethodDef)> _assumed = [];
    private int _assumedAt;
    public bool CheckingCopies => _assumed.Count != 0 && Auxiliary == _assumedAt;
    public bool AssumedCopy(ulong address, MethodDef method) => Auxiliary == _assumedAt && _assumed.Contains((address, method));

    public bool OwnTranslation;
    public int Translations, Building;
    /// <summary>How many recoveries for the use of another recovery are under way inside one another (see MethodPipeline.Ask).</summary>
    public int Auxiliary;

    /// <summary>
    /// What recoveries ask each other for: one for the program and all its forks. And the same for the
    /// recoveries that look for a field's accessor (AccessorIndex): while one of those runs, a field has no
    /// accessor to ask for, so what is recovered on the way may read differently and is kept apart.
    /// </summary>
    internal Recover.RecoveryCache Kept { get; } = new();
    internal Recover.RecoveryCache KeptForAccessors { get; } = new();

    /// <summary>For REWIND_CHECK_KEPT: how many bodies are kept, and which of them were changed after they were kept (none should be).</summary>
    public (int Kept, List<string> Changed) CheckKept()
    {
        List<string> changed = Kept.Changed();
        changed.AddRange(KeptForAccessors.Changed());
        return (Kept.Count + KeptForAccessors.Count, changed);
    }

    private readonly Dictionary<(ulong, string), bool> _copiesOf = [];

    /// <summary>
    /// Whether the unlisted function at <paramref name="address"/> does what a listed method does, as far as
    /// the recovery of both can tell (<see cref="NamedVerifier"/>). Asked where a caller names the method, and of
    /// the code that the instantiation it names has: its own where that is listed, otherwise the code it shares
    /// with every instantiation that differs from it in reference types only. Two functions of very different
    /// sizes are not copies of each other; that much is told without reading them.
    /// </summary>
    public bool IsCopyOf(ulong address, MethodDef method, MethodInst? named)
    {
        if (NamedVerifier == null) return false;
        TypeSig Shared(TypeSig t) => t switch
        {
            GenericParamSig => Model.Sigs.Primitive(Rewind.Runtime.Il2CppTypeEnum.Object),
            GenericInstSig { IsValueType: true } g => Model.Sigs.GenericInst(g.Definition!, g.Arguments.Select(Shared).ToArray()),
            _ => t.IsValueType || t is PointerSig or ByRefSig ? t : Model.Sigs.Primitive(Rewind.Runtime.Il2CppTypeEnum.Object),
        };
        static string KeyOf(IEnumerable<TypeSig> classArguments, IEnumerable<TypeSig> methodArguments) =>
            string.Join(",", classArguments.Select(a => a.Key)) + "|" + string.Join(",", methodArguments.Select(a => a.Key));

        var originals = new List<ulong>();
        string asked = "";
        if (named == null)
        {
            if (method.Address != 0) originals.Add(method.Address);
        }
        else
        {
            string exact = KeyOf(named.ClassArguments, named.MethodArguments);
            asked = KeyOf(named.ClassArguments.Select(Shared), named.MethodArguments.Select(Shared));
            IReadOnlyList<MethodInst> insts = InstsOf(method);
            foreach (MethodInst inst in insts)
                if (KeyOf(inst.ClassArguments, inst.MethodArguments) == exact && !originals.Contains(inst.Address))
                    originals.Add(inst.Address);
            if (originals.Count == 0)
                foreach (MethodInst inst in insts)
                    if (KeyOf(inst.ClassArguments, inst.MethodArguments) == asked && !originals.Contains(inst.Address))
                        originals.Add(inst.Address);
        }
        if (_copiesOf.TryGetValue((address, method.Index + ":" + asked), out bool known)) return known;
        _copiesOf[(address, method.Index + ":" + asked)] = false; // while it is being checked (the check may come back here)
        bool same = false;
        ulong size = SizeBound(address);
        NamedChecks++;
        var watch = System.Diagnostics.Stopwatch.StartNew();
        _assumed.Add((address, method));
        int assumedAt = _assumedAt;
        _assumedAt = Auxiliary;
        try
        {
        foreach (ulong original in originals)
        {
            ulong listed = SizeBound(original);
            if (size != ulong.MaxValue && listed != ulong.MaxValue && (size > 2 * listed + 32 || listed > 2 * size + 32)) continue;
            if (!NamedVerifier(address, [original])) continue;
            same = true;
            break;
        }
        }
        finally
        {
            _assumed.Remove((address, method));
            _assumedAt = assumedAt;
        }
        if (same) NamedCopies++;
        NamedCheckTime += watch.ElapsedMilliseconds;
        if (CopyTrace) Console.Error.WriteLine($"[copy] 0x{address:X} named {method.FullName} ({originals.Count} listed): {(same ? "a copy" : "not one")}, {watch.ElapsedMilliseconds} ms");
        return _copiesOf[(address, method.Index + ":" + asked)] = same;
    }

    /// <summary>
    /// Set by the method pipeline: whether the function at an address, read as the listed method at another,
    /// recovers completely to the very statements that method recovers to.
    /// </summary>
    public Func<ulong, ulong, bool>? SameVerifier { get; set; }
    /// <summary>The recovered statements of listed methods, in the form bodies are compared in (null: not recovered completely).</summary>
    public Dictionary<ulong, string?> OwnBodies { get; } = [];
    private readonly Dictionary<ulong, CallTarget?> _recoveredCopies = [];
    public int RecoveredCopyChecks, RecoveredCopiesFound;

    /// <summary>
    /// The listed method an unlisted function is a private copy of, told by recovering it: read as that method,
    /// it gives the statements the method's own code gives, all of them and nothing unexplained. Nothing names
    /// the method here (no descriptor is handed over); the methods tried are those that refer to the same
    /// classes, methods and runtime functions and are about as long (<see cref="CopyCandidates"/>). Two bodies
    /// that are the same statements do the same, so a call of the function is a call of the method.
    ///
    /// Two methods of different types can be the same statements (two awaiters that each pass on to the task
    /// they hold): the function is then the copy of either, and which one a call means is told by what it is
    /// called on - so all of them are given, as for functions whose code equals several methods'. They read and
    /// write the same, which puts them side by side among the methods compared; where the list was cut short
    /// just there, another may have been left out, and the function is left alone.
    /// </summary>
    private readonly Dictionary<ulong, HashSet<int>?> register_reads = [];
    private readonly Dictionary<ulong, (int variable, ulong? bits)[]?> parameter_bits = [];
    private readonly Dictionary<ulong, Function> probe_graphs = [];
    private IMachineLifter? probe_lifter;
    private int probe_nodes;

    private Function probe(ulong address)
    {
        if (probe_graphs.TryGetValue(address, out var saved)) return saved;
        var lifter = probe_lifter ?? NewLifter();
        probe_lifter = null;
        Function fn = lifter.Lift(address);
        if (fn.Blocks.Count == 0) return fn;
        Passes.DeadCode.Run(fn);
        if (fn.NextId <= 4096)
        {
            probe_lifter = lifter;
            if (probe_nodes + fn.NextId > 8192 || probe_graphs.Count >= 16)
            {
                probe_graphs.Clear();
                probe_nodes = 0;
            }
            probe_graphs[address] = fn;
            probe_nodes += fn.NextId;
        }
        return fn;
    }

    public bool? ReadsRegister(ulong address, int register)
    {
        if (register_reads.TryGetValue(address, out var known)) return known?.Contains(register);
        try
        {
            Function fn = probe(address);
            if (fn.Blocks.Count == 0) return null;
            var reads = new HashSet<int>();
            var seen = new HashSet<Node>();
            var pending = new Stack<Node>();
            foreach (var block in fn.Blocks)
                foreach (var node in block.Nodes)
                    if (!node.Dead && node.Op is not (Op.Return or Op.Phi))
                        foreach (var input in node.In)
                            if (input.Op is Op.Param or Op.Phi) pending.Push(input);
            while (pending.TryPop(out var at))
            {
                if (!seen.Add(at) || at.Op != Op.Phi) continue;
                foreach (var input in at.In)
                    if (input.Op is Op.Param or Op.Phi) pending.Push(input);
            }
            foreach (var (variable, value) in fn.Params)
                if (seen.Contains(value)) reads.Add(variable);
            register_reads[address] = reads;
            return reads.Contains(register);
        }
        catch (Exception)
        {
            register_reads[address] = null;
            return null;
        }
    }

    public ulong? ParameterBits(ulong address, int variable)
    {
        if (!parameter_bits.TryGetValue(address, out var summary))
        {
            try
            {
                Function fn = probe(address);
                if (fn.Blocks.Count == 0 || fn.Problems.Count != 0)
                {
                    parameter_bits[address] = null;
                    return null;
                }
                var demand = Passes.DemandedBits.Compute(fn);
                summary = new (int, ulong?)[fn.Params.Count];
                int index = 0;
                foreach (var (id, value) in fn.Params)
                    summary[index++] = (id, demand?.GetValueOrDefault(value));
                parameter_bits[address] = summary;
            }
            catch (Exception)
            {
                parameter_bits[address] = null;
                return null;
            }
        }
        if (summary == null) return null;
        foreach (var entry in summary)
            if (entry.variable == variable) return entry.bits;
        return 0;
    }

    private readonly System.Collections.Concurrent.ConcurrentDictionary<ulong, bool?> _readsStackArguments = new();

    /// <summary>
    /// Whether the function at an address looks at any argument passed on the stack: reads memory at or above the
    /// first stack argument slot, takes an address there, or jumps on to another function (which may). Null when
    /// it cannot be lifted. A function shared by many methods of different signatures (folded identical code) is
    /// called with whatever stack arguments its callers' signatures say; when its code reads none, none matter.
    /// </summary>
    public bool? ReadsStackArguments(ulong address) => _readsStackArguments.GetOrAdd(address, key =>
    {
        try
        {
            Function fn = probe(key);
            if (fn.Blocks.Count == 0 || fn.Problems.Count != 0) return null;
            if (!fn.Params.TryGetValue(fn.Regs.StackPointer, out Node? sp0)) return false;
            // (Offsets from the entry stack pointer of the values made from it by adding constants.)
            var offset = new Dictionary<Node, long> { [sp0] = 0 };
            long? Offset(Node n)
            {
                if (offset.TryGetValue(n, out long known)) return known;
                if (n.Op is Op.Add or Op.Sub && n.In.Length == 2 && n.In[1].IsConst && Offset(n.In[0]) is long inner)
                    return offset[n] = inner + (n.Op == Op.Add ? Ir.IrBuilder.SImm(n.In[1]) : -Ir.IrBuilder.SImm(n.In[1]));
                return null;
            }
            foreach (Block b in fn.Blocks)
                foreach (Node n in b.Phis.Concat(b.Nodes))
                {
                    if (n.Dead) continue;
                    if (n.Op is Op.TailCall) return true;
                    if (Offset(n) is long at)
                    {
                        if (at >= fn.Regs.StackArgBase) return true;
                        continue;
                    }
                    // A stack address used other than as the address of a load or store (handed on, kept, merged):
                    // what it reaches is not known.
                    // (The address of a load or store may be the entry stack pointer itself: the first stack argument
                    // where they start right there.)
                    for (int i = 0; i < n.In.Length; i++)
                        if (Offset(n.In[i]) is long input)
                        {
                            if (i == 0 && n.Op is Op.Load or Op.Store)
                            {
                                if (input >= fn.Regs.StackArgBase) return true;
                            }
                            else if (!(n.Op is Op.Add or Op.Sub && i == 0 && n.In[1].IsConst)) return true;
                        }
                }
            return false;
        }
        catch (Exception)
        {
            return null;
        }
    });

    public CallTarget? CopyByRecovery(ulong address)
    {
        if (_recoveredCopies.TryGetValue(address, out CallTarget? known)) return known;
        if (SameVerifier == null || !CopyCandidates.TryGetValue(address, out NearCopyFinder.Candidates? compared)) return null;
        _recoveredCopies[address] = null; // while it is being checked (the check may come back here)
        CallTarget? found = null;
        ulong size = SizeBound(address);
        var watch = System.Diagnostics.Stopwatch.StartNew();
        int group = -1;
        for (int index = 0; index < compared.Addresses.Length; index++)
        {
            ulong original = compared.Addresses[index];
            if (group >= 0 && compared.Groups[index] != group) continue;
            MethodDef? method = null;
            if (Model.MethodsByAddress.TryGetValue(original, out List<MethodDef>? defs))
                method = defs.FirstOrDefault(m => m.DeclaringType.GenericParameters.Length == 0 && m.GenericParameters.Length == 0);
            if (method == null && Model.InstsByAddress.TryGetValue(original, out List<MethodInst>? insts) && insts.Count != 0) method = insts[0].Method;
            if (method == null) continue;
            ulong listed = SizeBound(original);
            if (size != ulong.MaxValue && listed != ulong.MaxValue && (size > 2 * listed + 32 || listed > 2 * size + 32)) continue;
            RecoveredCopyChecks++;
            bool same;
            _assumed.Add((address, method));
            int assumedAt = _assumedAt;
            _assumedAt = Auxiliary;
            try
            {
                same = SameVerifier(address, original);
            }
            finally
            {
                _assumed.Remove((address, method));
                _assumedAt = assumedAt;
            }
            if (CopyTrace) Console.Error.WriteLine($"[copy] 0x{address:X} read as {method.FullName}: {(same ? "the same statements" : "not the same")}");
            if (!same) continue;
            found ??= new CallTarget();
            group = compared.Groups[index];
            if (Model.MethodsByAddress.TryGetValue(original, out List<MethodDef>? ms))
                foreach (MethodDef m in ms)
                    if (!found.Methods.Contains(m))
                        found.Methods.Add(m);
            if (Model.InstsByAddress.TryGetValue(original, out List<MethodInst>? instances))
                foreach (MethodInst i in instances)
                    if (!found.Insts.Contains(i))
                        found.Insts.Add(i);
            // (The last one compared, of a list cut short: its like may be among those left out.)
            if (!compared.Complete && index == compared.Addresses.Length - 1) found = null;
        }
        if (found != null) RecoveredCopiesFound++;
        NamedCheckTime += watch.ElapsedMilliseconds;
        return _recoveredCopies[address] = found;
    }

    private readonly Dictionary<ulong, bool> _inlinable = [];

    /// <summary>
    /// Whether a call target is code generated for one method's own use rather than a method: a C++ lambda (a
    /// finally block's body the compiler did not inline) or a private helper. Such code is lifted in place; it
    /// has no managed meaning of its own. Only small functions of the generated-code section that nothing names.
    /// </summary>
    /// <summary>
    /// An upper bound on the size of the function at <paramref name="target"/>: its unwind-table entry, or - for
    /// a leaf function, which has none - the distance to the next known function.
    /// </summary>
    private ulong SizeBound(ulong target)
    {
        if (RangeOf(target) is { } range) return range.End - range.Start;
        if (!Context.IsFunctionStart(target)) return ulong.MaxValue;
        ulong next = Context.NextFunctionStart(target);
        return next > target ? next - target : ulong.MaxValue;
    }

    /// <summary>
    /// Functions written in the generated code's headers land outside its section, so the section does not
    /// tell them from the runtime: the accessors Unity 2020 gives every field ("get_x()", "set_x()"), one-line
    /// helpers like "il2cpp_codegen_add". What can be told without it: a function with no frame and no unwind
    /// data that is over in a few instructions. Lifted in place it is what it does, whoever it belongs to.
    /// </summary>
    private bool IsPlainLeaf(ulong target)
    {
        if (Model.Image.SectionAt(target) is not { IsExecutable: true } || RangeOf(target) != null) return false;
        // (Its neighbours are of the same kind and nothing lists them: where it ends is told by its code alone.)
        X64Cfg body = X64Cfg.Build(Context, target);
        if (body.Problems.Count != 0 || body.Blocks.Count is 0 or > 3 || body.Blocks[0].Start != target) return false;
        int instructions = 0;
        foreach (RawBlock block in body.Blocks)
        {
            if (block.End is not (BlockEnd.Return or BlockEnd.Branch or BlockEnd.Jump or BlockEnd.FallThrough)) return false;
            foreach (Iced.Intel.Instruction instruction in block.Instructions)
            {
                if (instruction.FlowControl is Iced.Intel.FlowControl.Call or Iced.Intel.FlowControl.IndirectCall) return false;
                instructions++;
            }
        }
        return instructions <= 12 && body.Blocks.Any(b => b.End == BlockEnd.Return);
    }

    /// <summary>
    /// A few instructions that are, byte for byte, the code of listed methods, in a game whose generated code
    /// has an accessor function for every field (Unity 2020 and earlier): "mov eax, [rcx+8]; ret" is the getter
    /// of every property kept eight bytes into its object, and of every field there as well - a static one too,
    /// handed the class's static memory. Which of them a call means is not told by the code; what it does is.
    /// So it is lifted in place like any other function of the headers, not called as one of the methods.
    /// </summary>
    private bool IsHeaderLeafCopy(ulong target) =>
        Model.Version < Rewind.Metadata.MetaVersion.V29_0 && ExactCopies.Copies.ContainsKey(target) &&
        !Model.MethodsByAddress.ContainsKey(target) && !Model.InstsByAddress.ContainsKey(target) && IsPlainLeaf(target);

    public bool ShouldInline(ulong target)
    {
        lock (_inlinable)
        {
            if (_inlinable.TryGetValue(target, out bool known)) return known;
            if (no_inline) return _inlinable[target] = false;
            bool result = ((Model.Image.SectionAt(target) is { Name: "il2cpp", IsExecutable: true } && SizeBound(target) <= 2048) || IsPlainLeaf(target)) &&
                          !Context.NoReturn.Contains(target) && Helpers.At(target) == null &&
                          ExceptionInfo(target) == null && (Resolve(target) is { IsManaged: false, Helper: null } || IsHeaderLeafCopy(target));
            return _inlinable[target] = result;
        }
    }

    /// <summary>
    /// Optional: types of stack memory known before recovery, by function address (offset from the entry stack
    /// pointer -> type). Fed by a type predictor, or by the compiler's records when measuring.
    /// </summary>
    public Func<ulong, IReadOnlyDictionary<int, TypeSig>?>? FrameHints { get; set; }

    /// <summary>The P/Invoke declaration whose resolved function pointer is cached at <paramref name="slot"/>.</summary>
    public PInvokeImport? PInvokeAtSlot(ulong slot) => PInvoke.BySlot.GetValueOrDefault(slot);

    /// <summary>What a P/Invoke declaration imports (library, entry point, ...), when its wrapper could be read.</summary>
    public PInvokeImport? PInvokeOf(MethodDef method) => PInvoke.ByMethod.GetValueOrDefault(method);

    private Dictionary<ulong, List<MethodDef>>? _pinvokeStubs;

    /// <summary>
    /// AArch64: the P/Invoke declarations a function the image imports (a PLT stub, by its symbol) is called for.
    /// A declaration whose code calls one imported function and no other is that function's wrapper; IL2CPP links
    /// such imports directly instead of resolving them at run time, so a call of the stub is a call of the
    /// declaration (made through it, the way its wrapper marshals the arguments).
    /// </summary>
    public IReadOnlyDictionary<ulong, List<MethodDef>> PInvokeStubs => _pinvokeStubs ??= FindPInvokeStubs();

    private Dictionary<ulong, List<MethodDef>> FindPInvokeStubs()
    {
        var result = new Dictionary<ulong, List<MethodDef>>();
        if (Model.Image is not Rewind.Binary.ElfImage { Arch: Rewind.Binary.CpuArch.Arm64 } elf || elf.ImportStubs.Count == 0 ||
            Environment.GetEnvironmentVariable("REWIND_NO_PINVOKE_STUBS") != null) return result;
        foreach (MethodDef method in Model.Methods)
        {
            if ((method.Flags & MethodDef.PInvokeImpl) == 0 || method.Address == 0 || !method.IsStatic) continue;
            Arm64.A64Cfg cfg = Arm64.A64Cfg.Build(Context, method.Address);
            var stubs = new HashSet<ulong>();
            foreach (Arm64.A64Block block in cfg.Blocks)
                foreach (Arm64.A64Instruction ins in block.Instructions)
                    if (ins.Op is Arm64.A64Op.Bl or Arm64.A64Op.B && elf.ImportStubs.ContainsKey(ins.Target) && Helpers.At(ins.Target) == null)
                        stubs.Add(ins.Target);
            if (stubs.Count != 1) continue;
            ulong stub = stubs.First();
            if (!result.TryGetValue(stub, out List<MethodDef>? list)) result[stub] = list = [];
            list.Add(method);
        }
        return result;
    }

    /// <summary>
    /// The P/Invoke declarations the build links directly, each with the name of the function it is linked to:
    /// the entry point its [DllImport] names (the metadata keeps only the method's own name, which need not be it).
    /// </summary>
    public IEnumerable<(MethodDef Method, string Symbol)> LinkedImports
    {
        get
        {
            if (Model.Image is not Rewind.Binary.ElfImage elf) yield break;
            foreach (var (stub, declarations) in PInvokeStubs)
            {
                if (!elf.ImportStubs.TryGetValue(stub, out string? symbol) || symbol.Length == 0) continue;
                int version = symbol.IndexOf('@');
                if (version > 0) symbol = symbol[..version];
                foreach (MethodDef declaration in declarations) yield return (declaration, symbol);
            }
        }
    }

    /// <summary>All P/Invoke declarations whose wrapper could be read.</summary>
    public IEnumerable<PInvokeImport> PInvokeDeclarations => PInvoke.ByMethod.Values;

    /// <summary>The C++ exception tables of a function (try blocks, handlers, states), or null when it has none.</summary>
    public CxxFunctionInfo? ExceptionInfo(ulong address)
    {
        if (_cxx.TryGetValue(address, out CxxFunctionInfo? known)) return known;
        CxxFunctionInfo? info = null;
        if (RangeOf(address) is { } range && UnwindData.TryGetHandler(Model.Image, range, out _, out ulong data))
        {
            info = UnwindData.ReadFh4(Model.Image, address, data);
            if (info is { HasRegions: false }) info = null;
        }
        return _cxx[address] = info;
    }

    private bool _allocatorSearched;
    private MethodDef? _rawAllocator, _typeFromHandle;

    private void FindAllocator()
    {
        if (_allocatorSearched) return;
        _allocatorSearched = true;
        MethodDef? Find(string type, string name) => Model.FindType(type)?.Methods.FirstOrDefault(m =>
            m.Name == name && m.IsStatic && m.Parameters.Length == 1 && m.GenericParameters.Length == 0);
        _typeFromHandle = Find("System.Type", "GetTypeFromHandle");
        _rawAllocator = Find("System.Runtime.Serialization.FormatterServices", "GetUninitializedObject")
                        ?? Find("System.Runtime.CompilerServices.RuntimeHelpers", "GetUninitializedObject");
        if (_typeFromHandle == null) _rawAllocator = null;
    }

    /// <summary>
    /// The class library's own way of making an object without running a constructor (what the machine code
    /// does when a constructor was inlined); null when this build's library does not have one.
    /// </summary>
    public MethodDef? RawAllocator
    {
        get
        {
            FindAllocator();
            return _rawAllocator;
        }
    }

    /// <summary>Type.GetTypeFromHandle, which turns a type token into the Type the allocator takes.</summary>
    public MethodDef? TypeFromHandle
    {
        get
        {
            FindAllocator();
            return _typeFromHandle;
        }
    }

    private readonly Dictionary<ulong, MethodDef?> _internalCalls = [];

    /// <summary>
    /// The "extern" method an internal-call name denotes. Generated code looks such a method up the first time
    /// it is called, by a name of the form "Namespace.Type::Method(ParameterTypes)".
    /// </summary>
    public MethodDef? InternalCallNamed(ulong nameAddress, out string name)
    {
        name = Model.Image.TryCString(nameAddress) ?? "";
        if (_internalCalls.TryGetValue(nameAddress, out MethodDef? known)) return known;
        return _internalCalls[nameAddress] = FindInternalCall(name);
    }

    private static string SignatureName(TypeSig type) => type switch
    {
        ByRefSig r => SignatureName(r.ElementType) + "&",
        PointerSig p => SignatureName(p.ElementType) + "*",
        SzArraySig a => SignatureName(a.ElementType) + "[]",
        ArraySig a => SignatureName(a.ElementType) + "[" + new string(',', Math.Max(0, a.Rank - 1)) + "]",
        GenericInstSig g => g.Definition.ReflectionName + "<" + string.Join(",", g.Arguments.Select(SignatureName)) + ">",
        GenericParamSig g => g.Parameter.Name,
        PrimitiveSig { Definition: null } p => "System." + p.Element switch
        {
            Rewind.Runtime.Il2CppTypeEnum.I => "IntPtr",
            Rewind.Runtime.Il2CppTypeEnum.U => "UIntPtr",
            Rewind.Runtime.Il2CppTypeEnum.TypedByRef => "TypedReference",
            _ => p.Element.ToString(),
        },
        _ => type.Definition?.ReflectionName ?? type.DisplayName,
    };

    private static int ParameterCount(string list)
    {
        if (list.Length == 0) return 0;
        int depth = 0, count = 1;
        foreach (char c in list)
        {
            if (c is '<' or '[') depth++;
            else if (c is '>' or ']') depth--;
            else if (c == ',' && depth == 0) count++;
        }
        return count;
    }

    private MethodDef? FindInternalCall(string name)
    {
        int split = name.IndexOf("::", StringComparison.Ordinal);
        if (split <= 0) return null;
        string rest = name[(split + 2)..];
        int open = rest.IndexOf('(');
        string methodName = open < 0 ? rest : rest[..open];
        string? parameters = open < 0 ? null : rest[(open + 1)..].TrimEnd(')').Replace(" ", "").Replace("0...", "");
        TypeDef? type = Model.FindType(name[..split]);
        if (type == null) return null;

        const ushort InternalCall = 0x1000;
        List<MethodDef> candidates = type.Methods.Where(m => m.Name == methodName && (m.ImplFlags & InternalCall) != 0).ToList();
        if (candidates.Count > 1 && parameters != null)
        {
            List<MethodDef> exact = candidates.Where(m => string.Join(",", m.Parameters.Select(p => SignatureName(p.Type))) == parameters).ToList();
            if (exact.Count == 0)
            {
                int count = ParameterCount(parameters);
                exact = candidates.Where(m => m.Parameters.Length == count).ToList();
            }
            candidates = exact;
        }
        return candidates.Count == 1 ? candidates[0] : null;
    }

    private CodeIndex? _code;
    /// <summary>Position-independent descriptions of the image's functions (computed on demand).</summary>
    public CodeIndex Code => _code ??= new CodeIndex(Context);

    public sealed record inline_entry(int method, int[] insts, int sites);
    public sealed record import_entry(int method, string module, string entry_point, int convention, int charset, bool no_mangle, bool last_error, ulong slot);
    public sealed record analysis_snapshot(
        KlassLayout layout, Dictionary<ulong, int> default_slots,
        import_entry[] imports, Dictionary<ulong, int[]> stubs,
        Dictionary<ulong, int[]> forwarded_methods, Dictionary<ulong, int[]> forwarded_insts,
        Dictionary<ulong, ulong[]> exact_copies, int examined, int rounds,
        Dictionary<ulong, inline_entry> inline_copies, Dictionary<ulong, List<ulong>> near_copies,
        Dictionary<ulong, NearCopyFinder.Candidates> copy_candidates);

    public analysis_snapshot export_snapshot() => new(
        Klass, Defaults.Slots.ToDictionary(p => p.Key, p => p.Value.Index),
        PInvokeDeclarations.Select(i => new import_entry(i.Method.Index, i.Module, i.EntryPoint, i.CallingConvention, i.CharSet, i.NoMangle, i.SetLastError, i.CacheSlot)).ToArray(),
        PInvokeStubs.ToDictionary(p => p.Key, p => p.Value.Select(m => m.Index).ToArray()),
        ForwardedMethods.ToDictionary(p => p.Key, p => p.Value.Select(m => m.Index).ToArray()),
        ForwardedInsts.ToDictionary(p => p.Key, p => p.Value.Select(m => m.SpecIndex).ToArray()),
        ExactCopies.Copies, ExactCopies.Examined, ExactCopies.Rounds,
        InlineCopies.ToDictionary(p => p.Key, p => new inline_entry(p.Value.Method.Index, p.Value.Insts.Select(i => i.SpecIndex).ToArray(), p.Value.Sites)),
        NearCopies, CopyCandidates);

    private void import_snapshot(analysis_snapshot snapshot)
    {
        _pinvokeStubs = snapshot.stubs.ToDictionary(p => p.Key, p => p.Value.Select(i => Model.Methods[i]).ToList());
        foreach (var (address, methods) in snapshot.forwarded_methods)
            ForwardedMethods.Add(address, methods.Select(i => Model.Methods[i]).ToList());
        foreach (var (address, insts) in snapshot.forwarded_insts)
            ForwardedInsts.Add(address, insts.Select(i => Model.MethodInsts[i]).ToList());
        ExactCopies = new CopyMatcher.Result { Copies = snapshot.exact_copies, Examined = snapshot.examined, Rounds = snapshot.rounds };
        foreach (var (address, entry) in snapshot.inline_copies)
            InlineCopies.Add(address, new InlineCopy { Method = Model.Methods[entry.method], Insts = entry.insts.Select(i => Model.MethodInsts[i]).ToList(), Sites = entry.sites });
        NearCopies = snapshot.near_copies;
        CopyCandidates = snapshot.copy_candidates;
    }

    public ProgramAnalysis(Il2CppModel model, RuntimeHelpers helpers, ModelCodeContext? context = null, Action<string>? progress = null, bool full_copies = true, analysis_snapshot? snapshot = null, Action<string, int, int>? detail = null)
    {
        Model = model;
        Helpers = helpers;
        _pinvoke = new(() => ScanPInvoke(snapshot?.imports), LazyThreadSafetyMode.ExecutionAndPublication);
        Context = context ?? new ModelCodeContext(model);
        Context.ShapeProvider = ShapeOf;
        Context.ExceptionProvider = ExceptionInfo;
        Context.InlineProvider = ShouldInline;
        Layouts = new LayoutCalculator(model);
        Replicated = new ReplicatedLayout(model);
        Abi = CallingConvention.Of(model, Layouts);
        if (snapshot == null)
        {
            Defaults = DefaultsTable.Locate(model, detail);
            Klass = KlassLayout.Measure(model, detail: detail);
        }
        else
        {
            Klass = snapshot.layout ?? throw new InvalidDataException("Missing shared class layout");
            Defaults = new DefaultsTable();
            foreach (var (slot, index) in snapshot.default_slots) Defaults.Slots.Add(slot, model.Types[index]);
        }
        foreach (var (address, info) in helpers.ByAddress)
            if (info.NoReturn)
                Context.NoReturn.Add(address);
        if (snapshot != null)
        {
            progress?.Invoke("Reusing shared full program analysis");
            import_snapshot(snapshot);
            targets_ready = true;
            return;
        }
        progress?.Invoke("Resolving runtime forwarders");
        FindForwarders();
        if (full_copies)
        {
            progress?.Invoke("Matching native method copies");
            ExactCopies = CopyMatcher.Find(this, detail);
            progress?.Invoke("Matching inlined method copies");
            InlineCopies = InlineCopyFinder.Find(this, detail);
            progress?.Invoke("Matching near method copies");
            NearCopies = NearCopyFinder.Find(this, CopyCandidates, detail);
            foreach (var (copy, originals) in NearCopies) ExactCopies.Copies.TryAdd(copy, originals.ToArray());
        }
        else progress?.Invoke("Fast recovery: optional copy-matching passes skipped");
        _shapes.Clear();
        targets_ready = true;
    }

    /// <summary>
    /// The same program for another thread to recover methods with. What was found out about the program when
    /// it was loaded is shared and no longer changes: the model, the support functions, the copies, the tables
    /// of the image. Everything that is filled in or set while methods are recovered is the fork's own - what
    /// was computed so far, what is being recovered right now and inside what, the accessors found - so that no
    /// thread sees another's unfinished work. A thread uses one fork, and one fork is used by one thread.
    /// </summary>
    public ProgramAnalysis Fork() => new(this);

    private ProgramAnalysis(ProgramAnalysis source)
    {
        Model = source.Model;
        Helpers = source.Helpers;
        Kept = source.Kept;
        KeptForAccessors = source.KeptForAccessors;
        direct_bodies = source.direct_bodies;
        _pinvoke = source._pinvoke;
        Context = source.Context.Fork();
        Context.ShapeProvider = ShapeOf;
        Context.ExceptionProvider = ExceptionInfo;
        Context.InlineProvider = ShouldInline;
        Layouts = new LayoutCalculator(Model);
        Replicated = new ReplicatedLayout(Model);
        Abi = CallingConvention.Of(Model, Layouts);
        Defaults = source.Defaults;
        Klass = source.Klass;
        ForwardedMethods = source.ForwardedMethods;
        ForwardedInsts = source.ForwardedInsts;
        ExactCopies = source.ExactCopies;
        InlineCopies = source.InlineCopies;
        NearCopies = source.NearCopies;
        CopyCandidates = source.CopyCandidates;
        targets_ready = true;
        FrameHints = source.FrameHints;
        // (Tables made on first use: made now, by the one thread that forks, and then only read.)
        _instsOf = source.InstTable();
        _ranges = source.RangeTable();
        source.FindAllocator();
        (_allocatorSearched, _rawAllocator, _typeFromHandle) = (true, source._rawAllocator, source._typeFromHandle);
    }

    private void FindForwarders()
    {
        if (Model.Image.Arch is not (Rewind.Binary.CpuArch.X64 or Rewind.Binary.CpuArch.Arm64)) return;
        const ushort InternalCall = 0x1000;
        CodeIndex index = Code;

        ulong ImplementationOf(ulong wrapper)
        {
            FunctionCode? code = index.Get(wrapper);
            if (code == null || code.Instructions > 24) return 0;
            ulong found = 0;
            foreach (ulong callee in code.Callees)
            {
                if (Context.IsManaged(callee) || Helpers.At(callee) != null) continue;
                if (found != 0 && found != callee) return 0; // more than one candidate: not a plain forwarder
                found = callee;
            }
            return found;
        }

        foreach (MethodDef m in Model.Methods)
        {
            if (m.Address == 0 || (m.ImplFlags & InternalCall) == 0) continue;
            ulong target = ImplementationOf(m.Address);
            if (target == 0) continue;
            if (!ForwardedMethods.TryGetValue(target, out List<MethodDef>? list)) ForwardedMethods[target] = list = [];
            if (!list.Contains(m)) list.Add(m);
        }
        foreach (var (address, insts) in Model.InstsByAddress)
        {
            if (!insts.Any(i => (i.Method.ImplFlags & InternalCall) != 0)) continue;
            ulong target = ImplementationOf(address);
            if (target == 0) continue;
            if (!ForwardedInsts.TryGetValue(target, out List<MethodInst>? list)) ForwardedInsts[target] = list = [];
            foreach (MethodInst inst in insts)
                if ((inst.Method.ImplFlags & InternalCall) != 0 && !list.Contains(inst))
                    list.Add(inst);
        }
    }

    public IMachineLifter NewLifter() => Model.Image.Arch == Rewind.Binary.CpuArch.Arm64 ? new Arm64.A64Lifter(Context) : new X64Lifter(Context);

    private readonly Dictionary<ulong, CallTarget> resolved_targets = new();
    private readonly HashSet<ulong> resolving_targets = new();
    private readonly bool targets_ready;

    public CallTarget Resolve(ulong address)
    {
        if (targets_ready && resolved_targets.TryGetValue(address, out var cached)) return cached;
        if (!resolving_targets.Add(address)) return new CallTarget();
        try
        {
            var result = resolve_target(address);
            if (targets_ready) resolved_targets[address] = result;
            return result;
        }
        finally { resolving_targets.Remove(address); }
    }

    private CallTarget resolve_target(ulong address)
    {
        var target = new CallTarget { Helper = Helpers.At(address) };
        if (Model.MethodsByAddress.TryGetValue(address, out List<MethodDef>? methods)) target.Methods = methods;
        if (Model.InstsByAddress.TryGetValue(address, out List<MethodInst>? insts)) target.Insts = insts;
        if (!target.IsManaged && target.Helper == null && ExactCopies.Copies.TryGetValue(address, out ulong[]? originals))
        {
            // The same code as these listed methods: a call to it is a call to one of them.
            if (!_copyTargets.TryGetValue(address, out CallTarget? copy))
            {
                copy = new CallTarget();
                foreach (ulong original in originals)
                {
                    if (Model.MethodsByAddress.TryGetValue(original, out List<MethodDef>? ms))
                        foreach (MethodDef m in ms)
                            if (!copy.Methods.Contains(m))
                                copy.Methods.Add(m);
                    if (Model.InstsByAddress.TryGetValue(original, out List<MethodInst>? instances))
                        foreach (MethodInst i in instances)
                            if (!copy.Insts.Contains(i))
                                copy.Insts.Add(i);
                }
                _copyTargets[address] = copy;
            }
            return copy;
        }
        if (!target.IsManaged && target.Helper == null)
        {
            if (ForwardedMethods.TryGetValue(address, out List<MethodDef>? forwarded)) target.Methods = forwarded;
            if (ForwardedInsts.TryGetValue(address, out List<MethodInst>? forwardedInsts)) target.Insts = forwardedInsts;
            target.Forwarded = target.IsManaged;
            if (!target.IsManaged && InlineCopies.TryGetValue(address, out InlineCopy? copy))
            {
                if (copy.Insts.Count != 0) target.Insts = copy.Insts;
                else target.Methods = [copy.Method];
            }
            // A function that only jumps on to another (the linker makes these where a call cannot reach
            // what it calls directly): a call to it is a call to that one.
            if (!target.IsManaged && !NoThunkCalls && Code.ThunkTarget(address) is var onward && onward != address && onward != 0)
            {
                CallTarget beyond = Resolve(onward);
                if (beyond.IsManaged || beyond.Helper != null) return beyond;
            }
            if (!target.IsManaged && !NoNamedMath && MathByName(address) is { } math) target.Helper = math;
        }
        return target;
    }

    private static readonly bool NoThunkCalls = Environment.GetEnvironmentVariable("REWIND_NO_THUNK_CALLS") != null;
    private static readonly bool NoNamedMath = Environment.GetEnvironmentVariable("REWIND_NO_NAMED_MATH") != null;
    private readonly System.Collections.Concurrent.ConcurrentDictionary<ulong, HelperInfo?> _namedMath = new();

    /// <summary>
    /// A C runtime math function the signature library does not know: it reports a domain error under its own
    /// name ("asinf"), itself or in the variant for the processor that it jumps to first. Names shorter than four
    /// letters ("log", "exp") are left alone: other text could be them.
    /// </summary>
    private HelperInfo? MathByName(ulong address) => _namedMath.GetOrAdd(address, start =>
    {
        FunctionCode? code = Code.Get(start);
        if (code == null) return null;
        var places = new List<FunctionCode> { code };
        if (code.Instructions <= 8)
            foreach (ulong variant in code.Callees)
                if (Code.Get(variant) is { } v)
                    places.Add(v);
        foreach (FunctionCode place in places)
        {
            if (place.Instructions > 400) continue;
            foreach (string text in place.Names)
                if (text.Length >= 4 && RuntimeHelpers.Classify(text) is { Kind: HelperKind.MathFunction } helper)
                    return helper;
        }
        return null;
    });

    private CallShape ShapeFrom(MethodAbi abi)
    {
        if (!Abi.Regs.SharedPositions) return SlotsFrom(abi, Abi.Regs);
        int count = abi.Params.Count;
        var shape = new CallShape
        {
            Count = count, IsFloat = new bool[Math.Max(4, count)], IsDouble = new bool[Math.Max(4, count)],
            Returns = ReturnFrom(abi),
        };
        foreach (AbiParam p in abi.Params)
        {
            if (p.Position >= shape.IsFloat.Length) continue;
            shape.IsFloat[p.Position] = p.Pass == PassKind.Float;
            shape.IsDouble[p.Position] = p.Pass == PassKind.Float && p.IsDouble;
        }
        return shape;
    }

    private static CallReturn ReturnFrom(MethodAbi abi) => abi.Return switch
    {
        ReturnKind.Void => CallReturn.Void,
        ReturnKind.Float => CallReturn.Float,
        ReturnKind.Double => CallReturn.Double,
        ReturnKind.FloatAggregate => abi.ReturnIsDouble ? CallReturn.Double : CallReturn.Float,
        // (AArch64 hands the buffer over in x8, which is no argument position, and returns nothing in x0.)
        ReturnKind.Buffer when abi.ReturnBuffer is { Position: 8 } => CallReturn.Void,
        _ => CallReturn.Integer,
    };

    /// <summary>The call slots of a method under a convention that counts register kinds separately (AArch64).</summary>
    internal static CallShape SlotsFrom(MethodAbi abi, RegisterModel regs)
    {
        var slots = new List<ArgSlot>();
        foreach (AbiParam p in abi.Params)
        {
            int registers = p.Pass is PassKind.IntegerPair or PassKind.FloatAggregate ? p.Count : 1;
            if (regs.IsStackPosition(p.Position))
            {
                int first = regs.StackSlotOf(p.Position);
                int count = p.Pass == PassKind.FloatAggregate || p.Pass == PassKind.IntegerPair ? (p.Size + 7) / 8 : 1;
                for (int k = 0; k < count; k++) slots.Add(new ArgSlot(ArgSlotKind.Stack, first + k));
                continue;
            }
            if (p.Pass is PassKind.Float or PassKind.FloatAggregate)
            {
                int v = regs.FloatRegisterOf(p.Position);
                for (int k = 0; k < registers; k++)
                {
                    slots.Add(new ArgSlot(ArgSlotKind.FloatReg, (v + k) * 4));
                    if (p.IsDouble) slots.Add(new ArgSlot(ArgSlotKind.FloatReg, (v + k) * 4 + 1));
                }
                continue;
            }
            int r = regs.IntRegisterOf(p.Position);
            for (int k = 0; k < registers; k++) slots.Add(new ArgSlot(ArgSlotKind.IntReg, r + k));
        }
        return new CallShape
        {
            Count = abi.Params.Count, IsFloat = new bool[4], IsDouble = new bool[4], Returns = ReturnFrom(abi), Slots = slots,
            IntResults = abi.Return == ReturnKind.StructInRegisterPair ? 2 : 1,
            FloatResults = abi.Return == ReturnKind.FloatAggregate ? abi.ReturnCount : 1,
        };
    }

    private static bool SameShape(CallShape a, CallShape b)
    {
        if (a.Count != b.Count) return false;
        if (a.Slots != null || b.Slots != null)
            return a.Slots != null && b.Slots != null && a.Slots.SequenceEqual(b.Slots) && a.IntResults == b.IntResults && a.FloatResults == b.FloatResults;
        for (int i = 0; i < Math.Min(4, a.Count); i++)
            if (a.IsFloat[i] != b.IsFloat[i] || a.IsDouble[i] != b.IsDouble[i])
                return false;
        return true;
    }

    /// <summary>
    /// Argument layout for a call target. When several methods share the address (identical code folding) the
    /// layout is used only if they all agree; otherwise the lifter captures every argument register.
    /// </summary>
    public CallShape? ShapeOf(ulong address)
    {
        if (_shapes.TryGetValue(address, out CallShape? cached)) return cached;
        CallShape? shape = null;
        HelperInfo? helper = Helpers.At(address);
        if (helper is { Kind: HelperKind.MathFunction })
        {
            int n = helper.FloatArgs;
            shape = new CallShape
            {
                Count = n, IsFloat = new bool[4], IsDouble = new bool[4],
                Returns = helper.IsDouble ? CallReturn.Double : CallReturn.Float,
            };
            for (int i = 0; i < n; i++)
            {
                shape.IsFloat[i] = true;
                shape.IsDouble[i] = helper.IsDouble;
            }
        }
        else if (helper is { Kind: HelperKind.SinCos })
        {
            // sincos(x, &sine, &cosine)
            shape = new CallShape
            {
                Count = 3, IsFloat = [true, false, false, false], IsDouble = [helper.IsDouble, false, false, false],
                Returns = CallReturn.Void,
            };
        }
        else if (helper is { Kind: HelperKind.Modf })
        {
            // modf(x, &whole): a floating point value, then a pointer; the fraction comes back as floating point.
            shape = new CallShape
            {
                Count = 2, IsFloat = [true, false, false, false], IsDouble = [helper.IsDouble, false, false, false],
                Returns = helper.IsDouble ? CallReturn.Double : CallReturn.Float,
            };
        }
        else if (helper != null && helper.Kind is not (HelperKind.InterfaceInvoker or HelperKind.VirtualInvoker
                or HelperKind.GenericInterfaceInvoker or HelperKind.GenericVirtualInvoker or HelperKind.ConstrainedInvoker
                or HelperKind.ArrayGetAt or HelperKind.ArraySetAt or HelperKind.ArrayGetAddressAt))
        {
            int n = helper.IntArgs;
            shape = new CallShape
            {
                Count = n, IsFloat = new bool[Math.Max(4, n)], IsDouble = new bool[Math.Max(4, n)],
                Returns = helper.ReturnsValue ? CallReturn.Integer : CallReturn.Void,
            };
        }
        else
        {
            bool conflict = false;
            void Merge(MethodAbi abi)
            {
                if (!abi.Known)
                {
                    conflict = true;
                    return;
                }
                CallShape s = ShapeFrom(abi);
                if (shape == null) shape = s;
                else if (!SameShape(shape, s)) conflict = true;
                else if (shape.Returns != s.Returns) shape.Returns = CallReturn.Unknown;
            }
            CallTarget target = Resolve(address);
            foreach (MethodDef m in target.Methods) Merge(Abi.For(m, [], []));
            foreach (MethodInst inst in target.Insts) Merge(Abi.For(inst));
            if (conflict) shape = null;
            // The implementation of an internal call takes no trailing MethodInfo.
            else if (shape != null && target.Forwarded && shape.Count > 0)
                shape = new CallShape
                {
                    Count = shape.Count - 1, IsFloat = shape.IsFloat, IsDouble = shape.IsDouble, Returns = shape.Returns,
                    Slots = shape.Slots?.Take(shape.Slots.Count - 1).ToList(), IntResults = shape.IntResults, FloatResults = shape.FloatResults,
                };
        }
        // An invoker made for one slot: its own arguments, of the kinds it reads them as. What it returns is
        // the method's, which depends on the object it is called on.
        if (shape == null && helper == null && SlotInvokerAt(address) is { } invoker)
        {
            int count = Math.Max(4, invoker.Count);
            shape = new CallShape { Count = invoker.Count, IsFloat = new bool[count], IsDouble = new bool[count], Returns = CallReturn.Unknown };
            for (int k = 0; k < 4; k++) shape.IsFloat[k] = shape.IsDouble[k] = invoker.FloatIn[k];
        }
        if (shape != null && shape.Slots == null && !Abi.Regs.SharedPositions) shape = SeparateCounters(shape);
        _shapes[address] = shape;
        return shape;
    }

    /// <summary>
    /// A shape made in one sequence of positions (a support function's C signature) for a convention that
    /// counts integer and floating-point registers separately: the slots each argument takes there.
    /// </summary>
    private CallShape SeparateCounters(CallShape shape)
    {
        RegisterModel regs = Abi.Regs;
        var slots = new List<ArgSlot>();
        int ints = 0, floats = 0, stack = 0;
        for (int i = 0; i < shape.Count; i++)
        {
            bool isFloat = i < shape.IsFloat.Length && shape.IsFloat[i];
            bool isDouble = i < shape.IsDouble.Length && shape.IsDouble[i];
            if (isFloat && floats < 8)
            {
                slots.Add(new ArgSlot(ArgSlotKind.FloatReg, floats * 4));
                if (isDouble) slots.Add(new ArgSlot(ArgSlotKind.FloatReg, floats * 4 + 1));
                floats++;
            }
            else if (!isFloat && ints < 8) slots.Add(new ArgSlot(ArgSlotKind.IntReg, ints++));
            else slots.Add(new ArgSlot(ArgSlotKind.Stack, stack++));
        }
        _ = regs;
        return new CallShape { Count = shape.Count, IsFloat = shape.IsFloat, IsDouble = shape.IsDouble, Returns = shape.Returns, Slots = slots };
    }
}
