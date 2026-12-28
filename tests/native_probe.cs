using System.Runtime.CompilerServices;
using UnityEngine;

public sealed class native_probe : MonoBehaviour
{
    private static volatile int sink;
    private static int taps;
    private static string output = "Run native probe";

    [MethodImpl(MethodImplOptions.NoInlining)]
    public static int probe(int first, int second, int third, int fourth, int fifth, int sixth, int seventh, int eighth, int ninth)
    {
        int sum = first + second + third + fourth + fifth + sixth + seventh + eighth + ninth;
        sink = sum;
        output = "Tap " + (++taps) + "   x1 " + second + "   stack " + ninth + "   sum " + sum;
        Debug.Log(output);
        return sum;
    }

    private void OnGUI()
    {
        if (GUI.Button(new Rect(30, 80, 600, 100), output))
            sink = probe(7, 9, 3, 4, 5, 6, 7, 8, 11);
    }
}
