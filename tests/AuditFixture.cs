// Optional development-player fixture. Attach to one active object in an isolated test scene.
using System;
using UnityEngine;
using UnityEngine.Scripting;
[Preserve]
public class AuditBase : MonoBehaviour {
    public virtual int VirtualCount() => -1;
}
[Preserve]
public class AuditFixture : AuditBase {
    public int hits;
    public int health = 123132;
    public string labelText = "sample";
    public int HealthValue => health;
    [Preserve] public int Increment(int x) { ++hits; return health += x; }
    [Preserve] public int Pick(int x) { ++hits; return 1; }
    [Preserve] public int Pick(float x) { ++hits; return 2; }
    [Preserve] public int Select<T>(int x) { ++hits; return 3; }
    [Preserve] public int Select<T>(float x) { ++hits; return 4; }
    [Preserve] public int Fail() { ++hits; throw new InvalidOperationException("fixture exception"); }
    [Preserve] public bool Widths(bool b, int i, float f, double d) {
        ++hits; return b && i == -7 && f == 1.5f && d == 1.25;
    }
    [Preserve] public override int VirtualCount() { ++hits; return hits; }
    [Preserve] public int Negative() { ++hits; return -7; }
    [Preserve] public void Bump(ref int n) { ++hits; ++n; }
    [Preserve] public void Place(Vector3 v) { ++hits; transform.position=v; }
    [Preserve] public static int StaticCount() => 23;
}
