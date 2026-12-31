# LuaBNM hook test report

Run `python3 -B tests/hooks.py` from the repository root on Linux with g++ and C++20. No Unity project, managed bridge or changes to game methods are required by the API. See [the reference](../docs/api/hooks.md) and [the Lua example](../docs/examples/hook_refs.lua). The example names a fixture method. Select a matching method from your own build before using it.

## What was reproduced

With the original register assignment, the static fixture with Int32, Vector3 and out Vector3 failed its slot assertion. It reserved an instance slot on a modern Unity version. The corrected planner follows the embedded BNM Method.hpp convention for static methods and retains the older Unity 2017 convention. The synthetic runtime uses UNITY_VER 600.

The old by-reference callback arguments were address strings. Existing scripts still receive these strings. New scripts can access values by parameter number during the synchronous callback. The layout and supported direct fields are cached at installation. The helpers require an identified Unity main thread.

## Evidence

The test compiles the repository's hook implementation, callback table, value converters, guarded copies and Lua VM. Test doubles provide method and field metadata, object representation, thread state, clock, and a stand-in installer that returns the fixture function. The native installer does not run. The test drives explicit register snapshots through the existing callback functions on Linux x86_64.

| Check | Result on the host |
| --- | --- |
| Static and instance argument positions | Passed, including seven static word arguments and rejection of seven instance words |
| Selectors | Passed for short and full names, &, in, ref, out, ambiguity, malformed selectors and shared bodies |
| Two Vector3 inputs and a Vector3 result | Passed original argument and result edits |
| Vector4 with Quaternion, Vector2 with Color | Passed result conversion and default alpha |
| Boolean probe with a nullable object, in Vector3, ref Single, out Vector3 and out RaycastHit | Passed with synthetic field locations, including preservation of the untouched collider value |
| Ref Vector3 and out Vector3 | Passed complete replacement, rejection of partial output and callback swap during dispatch |
| Custom values | Passed two Int32 and two Single field argument/result round trips, named ref field edits and a separate indirect input copy |
| Other custom returns | Classification only for one, three and four floats and one double. Rejected padding, overlapping fields, managed fields and large general returns |
| Errors and cleanup | Passed throwing conversions, sparse vectors, nested call bypass, simulated deadline, three failures, removal during a callback, bulk cleanup and off-main access rejection |
| Documentation example | Passed 3,000 calls with the original fixture and baseline after stop_probe |

A second host run with UndefinedBehaviorSanitizer also passed. All original documentation anchors were retained. The generated index and help were checked against the Markdown files.

## Shared Lua patches

The fixture loads the same tools/mods.lua source that tools/embed.py embeds. It also executes [mod_patches.lua](../docs/examples/mod_patches.lua). The unmodified Speed fixture returns 2 for input 1. Two owners change the result to 7, and unloading both restores 2.

| Case | Observed result |
| --- | --- |
| Register by full type and by count | Both owners share one slot. A standalone callback blocks registration. |
| Priority and dependency order | Prefixes run forward. Postfixes and finalizers run in reverse. Cycles fail before registration. |
| Removing a dependency | Reproduced stale priority after removing the middle owner. The new sort puts the higher priority owner first. |
| Batch with an unsupported overload | The batch rolls back and the previous registrations survive. Sparse lists fail before installation. |
| Per-call state | Owners remain isolated. A saved context rejects reads outside dispatch. |
| Callback failures | The next owner sees the prior value. A finalizer can read the failure but cannot edit references. Three consecutive failures disable only that owner. |
| Replacement and void skip | Complete outputs bypass the original. A missing output falls back to the original. An explicit void skip returns without running the body. |
| Ownership | Pause, resume, cancellation, stale handles after replacing a callback, mod unload and the runtime cleanup function were exercised. |
| Threads and null values | The off-main fixture bypasses callbacks. The object fixture passes and returns null. A destroyed Unity object remains unverified. |

## AArch64 verification

The hardware-independent checks run on Linux x86_64. The same test also ran with Zig 0.14.1 targeting AArch64 Linux musl under qemu-aarch64 10.0.13. The harness forces assertions on because the initial optimized cross-compile skipped calls inside assertions. Use these optional environment variables with the tools on PATH.

~~~sh
HOOK_CXX='zig c++ -target aarch64-linux-musl -static' HOOK_RUNNER=qemu-aarch64 python3 -B tests/hooks.py
HOOK_CXX='g++ -fsanitize=undefined -fno-sanitize-recover=all' python3 -B tests/hooks.py
~~~

The AArch64-only cases call the callback table with typed C++ signatures. The original functions check the trailing method metadata and the harness checks the result, reference writes and call count. These six cases passed.

| Fixture | Layout |
| --- | --- |
| MoveTyped | Two Vector3 arguments and Vector3 result |
| Sweep | Vector3, Single, Vector3, Single, out Vector3, out synthetic RaycastHit and Boolean result |
| StepTyped | Instance, Int32, null object, in Vector3, ref Single, out Vector3, out synthetic RaycastHit and Boolean result |
| PairTyped | A pair of Int32 fields passed and returned by value |
| Offset | Two Vector2 arguments and Vector2 result |
| RotateTyped | Vector4 and Quaternion with a four-float result |

Android NDK r27c parsed native-lib.cpp with the flags for all 22 adapter variants. This was a syntax check. No final shared library was linked for this revision. The emulated process uses synthetic metadata, objects and a stub installer. No Unity player, Android device or VR headset ran these tests.

## Scope

The shared API handles Lua callbacks inside BNMExplorer. It has no managed assembly host, MelonLoader plug-in binary compatibility, IL transpilers or managed exception interception. Unsupported calling conventions still fail during signature checks. The patch API keeps the existing low-level hooks available for scripts that need explicit original invocation.

## Timings

Linux x86_64, g++ 14.2.0 -O2 with assertions enabled. Three batches. Each scalar batch timed 100,000 calls after 5,000 warm-up calls. Each Probe batch timed 1,000 calls of the supplied Lua script, including argument checks, edits, original call and fixture assertions. Lua heap values are whole KiB before the batch, at the end and after explicit collection. These are sample points, not peak memory or allocation counts.

| Case | Batch ns/call | Median ns/call | Lua KiB |
| --- | --- | --- | --- |
| Inactive forwarding | 8.7, 21.0, 9.0 | 9.0 | 21 / 21 / 21 |
| Scalar replacement | 112.0, 97.1, 97.4 | 97.4 | 21 / 31-49 / 21 |
| Scalar wrapper with original | 135.7, 143.9, 129.6 | 135.7 | 21 / 35-48 / 21 |
| One mod with a scalar prefix and postfix | 3977.4, 3484.0, 3464.2 | 3484.0 | 156 / 462 / 156 |
| Mixed Probe example | 45406.6, 40997.0, 49895.4 | 45406.6 | 25 / 30 / 25 |

The mod case includes the Lua mod runtime, per-call state, two protected callbacks, an input edit, the original and a result edit. The low-level wrapper performs the same scalar arithmetic in one callback. The timings give total time per dispatch through the fixture. They do not measure installation or the cost of a real Unity method.

The mixed path performs guarded reads and checks writable mappings for each write. It costs much more than scalar dispatch. Avoid rewriting unchanged outputs. The mock clock omits real deadline polling cost. No Android frame rate or headset timings can be inferred from these numbers.

## Device checks still needed

1. On a matching offline development build, record the normal return and outputs before registering the hook. Check that the main thread is ready.
2. Select the overload with its actual parameter names and directions. Compare get_hook(id).parameters with the declaration. If typed_ref is false, skip typed edits. Missing direction flags can make a readonly or output parameter look like ref.
3. Start with a pass-through callback. Check one original invocation per call, then test one input edit and one output edit. Verify any fields omitted from the edit remain unchanged.
4. Trigger a callback error after calling the original. Check the original side effect occurred once. Remove the hook, stop the script, restart the workspace and compare with the baseline.
5. Measure frame and heap costs on the target device. Runtime installation, IL2CPP metadata, actual ARM64 argument passing, destroyed Unity objects and the full application lifecycle were not exercised on a device.

By-reference returns, stack-passed arguments, arbitrary struct returns, writes through managed by-reference slots, unboxed instance receivers and open generic methods remain outside the supported layouts. A cooperative deadline cannot contain a native fault. The guarded write path attempts to undo earlier writes on failure. It cannot provide an atomic transaction against other threads.
