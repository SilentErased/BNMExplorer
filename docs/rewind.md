# Rewind method recovery

BNMExplorer can embed Rewind's WebAssembly engine into the ARM64 library and serve it to Explorer's browser. The recovery job runs in a dedicated browser worker, not in Unity's process. The live metadata dump and Dummy DLL export remain available independently. No separate desktop executable or server is required at runtime, and local input is processed in the browser; registered developer input transfers only over loopback.

## Choose a workflow

- To browse live class declarations, open **Windows**, choose **Class** and select an assembly. This works without Rewind.
- For a local C# preview, check that the build includes Rewind, then use **Full Game Analysis** in Windows. Read [input options](#automatic-input) before starting.
- If the browser runs low on memory, see [parallel recovery](#parallel-recovery). Check progress before starting another job.

[Workspace guide](api/workspace.md) · [LuaBNM documentation](https://silenterased.github.io/BNMExplorer/)

## Build

For the default build with Rewind, install the .NET 10 SDK and WebAssembly workload alongside the usual Android NDK, CMake, Ninja, and Python 3:

```powershell
dotnet workload install wasm-tools
.\build.ps1 -with_rewind
```

The default PowerShell and Python builds embed the compressed WebAssembly assets. For a build without .NET, pass `-with_rewind:$false` in PowerShell or `--without_rewind` in Python. The Rewind build uses partial trimming, reflection-based JSON and invariant globalization. Check recovery output against a matching APK before depending on identical formatting. It writes `libBNMExplorer-Rewind.so` and `BNMExplorer-Release-arm64-v8a-Rewind.zip` (the library inside the ZIP keeps its usual name). `-rewind_max_size_mb` controls the compressed asset budget separately.

Python equivalent:

```sh
python3 tools/build_android.py --with_rewind
```

The default build includes every adapter listed in `Include/autodetect/unity_variants.inc`. The loader picks one adapter. CMake derives its IL2CPP header from that same list. Version-specific class layouts and patch boundaries still matter. The Lua and Freeze callback tables, workspace storage and page decompressor are shared.

For custom CMake builds, `-DBNM_DEFAULT_HTTPS=OFF` disables HTTPS and `-DBNM_DUMMY_DLL=OFF` disables DummyDLL and advanced ARM64 export. Both features remain enabled in the distributed build. The Native preview uses the existing ARM64 decoder and remains available with either option.

## Full Game Analysis

Open **Windows → Full Game Analysis**. It starts with all assemblies unless you have already edited the analysis scope. You can also reach the recovered-source browser from Assemblies and open **Recovered C# · local** on a class.

1. Choose **Automatic** for the running app or **Manual** for a local APK or matching binary and metadata. Enter the Unity version if detection fails.
2. Select an assembly (`*` for all, or `Assembly-CSharp` for the main game assembly) and optionally a type-name substring. **Fast** skips the optional native-copy matching passes and uses lower-level state-machine/closure source; expect potentially more recovery gaps. **Full** preserves the deep copy analysis and normal C# rendering. Neither mode guarantees original-source equivalence.
3. Press **Recover ZIP**. Each counted phase shows completed work divided by its actual total: input, fingerprints and signature-library scans, helper role scans, methods, assembly output, source types or source shards, and packaging. Where there is no reliable denominator, the progress bar is indeterminate; the phase name still updates. Cancel ends the browser worker. Large or heavily optimized inputs may exhaust browser memory or take many minutes; choose a type filter to avoid reconstructing thousands of unnecessary bodies.
4. Open a matching class in Assemblies: recovered C# appears automatically from the cached scope. Syntax coloring uses a continuously scrolling virtual viewport with visible lines plus overscan, and the recovered source search jumps to matching text across the full class. Underlined type names resolve to exact live metadata matches; ambiguous matches require a selection. The original class tools and Generate Structure (live metadata) remain available. The recovered C# is read-only and labelled with the input identity; it is not automatically assumed to correspond to the currently running game.
5. The latest completed result is saved in browser IndexedDB, if storage is available, so reconnecting to the same Explorer origin or reloading the browser does not require another analysis just to browse source. A recovered class opens directly from the saved result, even if the Rewind dialog has not been opened. A class outside the cached scope stays in its metadata view. If you select identical inputs again with the same Unity version, assembly/type scope, analysis mode and engine version, exact fingerprint reuse skips decompilation. Use **Clear local cache** to remove the saved result. A cancelled or failed analysis is not cached as completed. Closing the dialog does not stop recovery; Cancel asks for confirmation. Reloading the same browser origin reconnects to an active shared worker whenever the browser keeps it alive. The pending inputs and settings are stored in IndexedDB when available, so if the browser destroys the worker, analysis automatically restarts from the saved inputs instead of asking for files again. After input retrieval, the exact binary and metadata are saved locally, so an expired pairing does not prevent resume. If storage is unavailable or pairing expires before retrieval completes, reconnect or pair again as needed. Completed ZIPs are saved directly by the recovery session even when the dialog is closed.

The ZIP contains rebuilt `assemblies/`, recovered source under `src/`, `recovery-report.tsv` and `recovery-summary.json`. Only selected methods get recovered IL; dependent DLLs contain placeholders. `__Rewind` and other failure markers indicate unresolved parts. A clean marker count is not proof of semantic equivalence, and recovered assemblies are not intended for execution.

Browser limits: standard single APK up to 1 GiB, ARM64 native binary up to 256 MiB, metadata up to 64 MiB, local source preview up to 2 MiB per file. Manual multi-APK selection, encrypted or nonstandard formats, and automatic live-process memory extraction are not supported. Automatic mode supports standard installed split entries. Choose the APK for automatic file/version selection. Desktop Chromium is the reference browser; mobile memory and unsupported browser features may limit recovery. Built-in native C# dump and Dummy DLL export remain independent.

## Attribution

[Rewind](https://github.com/ratman-bit/Rewind-IL2CPP-Decompiler) is Apache-2.0 licensed. The vendored source snapshot, changes and notices are in `third_party/rewind`. Upstream signatures do not cover every Unity runtime version; reconstruction quality varies with architecture, optimization and metadata version.

## Automatic input

Automatic detects the running package and Unity version in Release and Debug builds. No manifest changes or C# helper are needed. Use Manual for unsupported layouts.

- On the device, open `http://127.0.0.1:4192`.
- Over USB, run `adb forward tcp:4192 tcp:4192` and open the same address on your computer.
- On trusted Wi-Fi, generate a **Wi-Fi code** in Full Game Analysis on the device. Open `http://<device-private-ipv4>:4192` on your computer and use **Pair device**. The eight-character, case-insensitive code expires after two minutes or five failed attempts. The session lasts 15 minutes. HTTP traffic is unencrypted. Pairing covers Rewind input only.

For smaller embedded assets, install the optional Python package `zopfli` and set `BNM_ZOPFLI=1` before building. The first build takes longer.

## Inspector and Calls in this private build

Set **Limit** before **Watch scene**. The default is 64. Use 0 for unlimited. Larger watches can slow or crash the game. **Ignore first** adds methods observed in the first N seconds after setup to the ignore list. Set 10 to learn for 10 seconds. The default is 0, which disables learning. **Delay start** waits before scanning. Restore individual methods under **Ignored**.

Inspector and Assemblies embed 22 unique PNGs from the supplied dnSpy.Images archive, credited there to Microsoft Visual Studio Image Library. The archive includes no separate license. Verify Microsoft terms before redistribution.

## Parallel recovery

Fast and Full recovery use the same browser worker pipeline. Auto selects up to sixteen desktop workers (two on mobile), depending on the available processor count and device memory. Explicit worker counts range from 1 to 128; the actual count is limited by the number of applicable methods or assemblies. Large counts need substantial browser RAM.

The engine fingerprints and analyzes the native runtime once, then shares the exact helper and program analysis tables with recovery workers. Full mode retains the same native copy-matching and high-level reconstruction passes. A single recovery plan is created for the selected scope before fan-out. Every eligible method is assigned exactly once, and the recover_methods denominator is independent of the worker count. A selected assembly is divided by estimated native function size, and the recovered IL bodies are merged into its DLL. When recovering all assemblies, ownership is balanced across workers. If a single assembly would dominate the workload, method shards split that large assembly as well; only its affected DLLs are exported by peers. Full assembly ownership otherwise avoids duplicate DLL exports. The C# output is then produced in parallel from the complete rebuilt assembly set, including dependencies. Large assemblies can be subdivided into top-level type shards. Export and source-shard counters measure physical shard operations, not unique assemblies; the method count remains fixed. Progress includes all workers, with separate phases for signatures, program analysis, assembly construction, method recovery, DLL export, IL merge, source output, and ZIP packaging.

The session keeps running in a background shared worker when supported. If the browser destroys that worker, it can reuse the saved inputs and completed method-recovery shards from IndexedDB. A partially completed shard is recovered again; C# output may also be regenerated. Storage availability and browser memory limits still apply. Cancel requires confirmation. Closing or refreshing the interface does not intentionally cancel recovery.

If a shard cannot be merged or a worker exits, the engine retries with fewer workers; one worker uses the original direct pipeline. The report includes per-worker phase timings, source worker timings, and parallel wall time. Compare method and source counts, gap counts, DLL names and recovered method bodies with Workers set to 1 and your chosen count. Worker count is excluded from the result cache key.
