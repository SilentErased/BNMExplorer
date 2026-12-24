namespace Rewind.Analysis.Ir;

/// <summary>
/// Callee-saved registers a catch handler uses as they were when the exception was raised. The unwinder gives the
/// handler (and the code after the catch) the values those registers held at the call that raised the exception,
/// and a try region's code may change them between its calls: the one way into the handler a lifted function
/// has - from the start of the try - cannot say which value that was, and the lifter marks such registers lost
/// (IdiomKind.LostRegister). Where the recovered handler turns out to use one (HirBuilder.LostRegistersUsed), the
/// method pipeline lifts the function again with those registers asked for here: the lifter then keeps a copy of
/// each in a stack slot of its own, written just before every call the region protects (a call leaves callee-saved
/// registers as they were, so that is their value if the call raises the exception), and the handler reads the
/// copy. A slot written in protected code and read after an exception stays memory (see StackPromotion), so the
/// copy reads as a local the try block assigns and the catch block reads.
///
/// (Copies are made only where a handler needs them: a register the compiler reuses for unrelated values at
/// different calls would otherwise give one slot values of different types.)
/// </summary>
public static class ThrowTimeRegisters
{
    public static readonly bool Disabled = Environment.GetEnvironmentVariable("REWIND_NO_THROW_TIME_REGISTERS") != null;

    /// <summary>The function being lifted again and the (try region, lifter variable) pairs to keep copies of.</summary>
    [ThreadStatic] public static (ulong Function, HashSet<(int Region, int Variable)> Registers)? Wanted;

    /// <summary>Whether the copy of a variable is asked for in a region of the function being lifted.</summary>
    public static bool IsWanted(ulong function, int region, int variable) =>
        !Disabled && Wanted is { } wanted && wanted.Function == function && wanted.Registers.Contains((region, variable));

    /// <summary>Whether any copy is asked for in the function being lifted.</summary>
    public static bool AnyFor(ulong function) => !Disabled && Wanted is { } wanted && wanted.Function == function;

    /// <summary>Where the copy is kept, from the stack pointer the region's code runs with: far from any real slot.</summary>
    public static long SlotOffset(int region, int variable) => -0x380000L - 0x4000L * region - 16L * variable;
}
