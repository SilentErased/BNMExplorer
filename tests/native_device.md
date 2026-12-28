# Native checks on Android ARM64

Use a disposable development build of your own IL2CPP app. Keep the device log open and save work first. Pausing an important thread can stall rendering. A host test cannot confirm live ARM64 register preservation, frame pointers, code signing, or runtime patch safety.

## Prepare a fixture

1. Add the included native_probe.cs to an empty Unity scene and attach the component to an active object. Build for Android ARM64 with IL2CPP. Use the same integration that loads BNMExplorer in your development app.
2. Open the explorer in a browser. Install the main-thread tick hook using the existing tick setup. Confirm the fixture button changes its label when tapped.
3. Open Native and search for native_probe.probe. If the method index is pending, let it finish. If the name is ambiguous, open the exact address from Assemblies. The nearest name does not guarantee a precise function boundary. A compiler may merge methods.
4. Save an unmodified disassembly before tracing. Calls keeps installed instrumentation until process exit, even after stopping capture. Restart the test app before comparing original bytes again.

## Check the viewer and analysis

1. Pick a method longer than 512 bytes. Confirm Next starts four bytes beyond the last instruction and Previous returns to the preceding page. Toggle Hex. Verify the last page stops at the next indexed entry or the executable mapping end.
2. Follow a branch arrow and use Back. Compare symbols, strings and possible receiver fields against your own source. Fields marked with a question mark assume x0 still holds the receiver. Printable strings require an ADR or adjacent ADRP and ADD pair. Unknown instructions should remain visible as raw words.
3. Select a row, choose Note selected row, type a note and reload the method. Check Bookmarks and export JSON. Verify the saved rows include the address and note. Notes use browser storage. Clear the note by saving an empty value. Exports stop above 1 MiB.
4. Run References on the fixture and find the call site if the compiler emitted a direct branch. Scan progress covers the current executable mapping and the UI stops after about 2,048 hits. Try Cancel. Indirect calls are outside this scan.
5. On builds without Rewind, confirm Pseudocode stays hidden. On Rewind builds open Pseudocode. Compare the estimate against the source, allowing for compiler optimizations. Analysis is bounded to 128 instructions, 24 blocks and a 4 KiB window.
6. In the assembler type add x0, x1, #4 and choose Assemble to hex. Expect 20 10 00 91. Try b 0x3 and expect rejection. Preview alone must leave the app unchanged. Test Write hex only with the same four original bytes on a separate, inactive fixture method. Confirm Active patches lists it, Restore clears it, and the original bytes match.

## Check entry tracing

1. Return to the entry for native_probe.probe. Choose Trace and tap the fixture button. Confirm the dot turns red, the sample counter advances, and the thread, register and frame data appear. A rejected prologue or an existing hook should return a reason. Do not force unsupported methods.
2. The fixture is static. Verify x0 starts at 7 and x1 at 9. Compare the caller frame with the fixture call site. Frame-pointer omission can truncate the stack. The bridge uses x17 internally. Do not interpret that slot as the original register.
3. Enter x0==6 and choose Trace again. Tap the button and confirm the sample counter stays unchanged. Use x0==7 and confirm it advances. Tracing publishes at most one snapshot per 16 ms. It keeps only the latest snapshot.
4. Leave Allow Unity pause unchecked for the first attempt and verify the Unity thread keeps running. Then check Allow Unity pause, choose Pause next and tap once. The entry should highlight and the app should resume automatically after about three seconds. Repeat and use Resume before timeout. Only the triggering thread pauses.
5. Preselect x1 and type 10. Arm Pause next, tap and press Set while paused, then Resume. The second fixture argument should change from 9 to 10 only for this invocation. Repeat for sp+0, the ninth integer argument. The controls only accept an unsigned decimal or hex bit pattern for a known integer argument. No receiver, arbitrary memory, or control-register edits are available.
6. Stop and verify later taps leave the counter unchanged. Check that the normal Calls and Lua tick tabs still work. Restart the app before testing a different hook type on the same entry.
7. For Lua, use the commands below individually. Trigger the fixture between hook and state. If the Unity thread is paused, use the browser to resume.

~~~lua
local result = native.hook("native_probe.probe", "x0==7")
print(result.ok, result.error)
~~~

~~~lua
local snapshot = native.state()
print(snapshot.serial, snapshot.address, snapshot.tid)
if snapshot.registers then print(snapshot.registers.x1) end
~~~

~~~lua
print(native.stop().ok)
~~~

## Verify Calls in a fresh process

1. Restart the fixture with Native tracing off. Install the main-thread tick hook and open Calls. Set Ignore first to 0 and clear the filter. Watch the fixture class. Wait for the watch job to finish.
2. Open Why missing? and search for the fixture method. Record any refusal before running the test. Only use a supported entry for the remaining capture checks.
3. Trigger ten calls one second apart. Check the hit and record counts, thread ID and sequence. Compare against a counter in the fixture. Export Diagnostics after the UI catches up. Verify detail_complete and detail_consistent before interpreting missing entries.
4. Trigger a second, busy method for 30 seconds. Tap the first one every two seconds. Enable Latest per method and verify both methods appear. Allow the browser history to roll over and repeat. Check L1 and L2 per method and L5 separately.
5. Pause Calls capture, trigger the fixture, then resume. Verify the paused count changes. Repeat with Ignore and restore the method. Clear history and verify older samples are gone.
6. Repeat a fixed workload at 200 and 1200, then 300 and 1200, for the method and total rate settings respectively. Compare recorded counts, distinct methods, frame times, memory, logcat and callback errors. Stop if the app becomes unresponsive or memory climbs continuously. Keep the lower settings on devices that struggle.

## Verify observation only entries

1. Use a disposable fixture method whose first four instructions save callee-saved registers in distinct aligned pairs on the stack, starting with a double-precision pair. Save its disassembly before starting Calls.
2. Start a class watch. Verify the method shows observation only in Why missing? and observation_only in Diagnostics. Check its counter against a separate fixture counter.
3. Confirm replay stays unavailable. Stop Calls and confirm Native refuses control on this frame. Restart the fixture before comparing code bytes. Check logcat and the fixture output during repeated calls. Other N3 refusals can still be valid.

## Verify Rewind source identity

1. In a Rewind build open Automatic and recover a class from the running app with Turbo. Reload the page in the same process and check that this class opens its saved source if the metadata and names look consistent.
2. Restart the app and reopen the same class. Expect live metadata first. Open the unverified source manually to see the warning. Run Automatic recovery again and verify the current source appears.
3. Import a different ZIP with the same class path. Confirm it remains available for manual review and does not replace live metadata automatically. Clear local cache and confirm the old inline view disappears.
4. If unusual names persist, save the original ZIP and compare recovery-summary.json and the same class from Fast and Turbo with Reuse cache off. Keep the assembly, class filter and Unity version identical. The recovery key includes the mode, so it will change between these runs. Compare member names with the matching build's metadata.

## Check Lua compilation

1. Enter a valid line followed by local = 2 in the Lua editor. After 400 ms expect an error for line 2. Click the error and check the cursor moves to that line.
2. Fix the line and confirm the error disappears. Use the check route only to verify that code is compiled without execution.

## Repeat host checks

Use Python 3, g++ with C++20, Node.js, Playwright, Chromium and LLVM. Point LLVM_MC, LLVM_OBJDUMP and CHROMIUM_BIN to their executables if needed. Run from the source root.

~~~sh
python3 tests/native_llvm.py
python3 tests/native_view.py
python3 tests/native_trace.py
python3 tests/native_browser.py
python3 tests/lua_check_http.py
python3 tests/browser.py
node tests/calls_detail.js
python3 tests/calls_budget.py
python3 tests/calls_routes.py
python3 tests/calls_capacity.py
python3 tests/calls_stress.py
~~~
