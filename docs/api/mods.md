# Mods and inspection

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/calls-reasons)

Use Calls to see which methods ran. Open a method in Native for instruction details, or use a mod to manage recurring work and cleanup.

## Skipped methods in Calls

~~~text
GET /api/calls/reasons?q=N10&offset=0
~~~

### Look up a method

In Calls, expand Filters, limits & diagnostics and choose Skipped methods. Type a name to compare active hit counters with refusal details.

Diagnostics exports up to 4000 active methods and 4096 refusals. Check detail_complete and detail_consistent.

The default capture rates are 300 per method and 1200 total per second. Device history defaults to 10000 rows. Methods marked observation only support Calls logging without Native control or replay. Bursts are bounded and infrequent methods get priority during contention.

Latest per method keeps an extra sample for up to 2048 methods in this browser session. The default Ignore first duration is zero.

Search by code, name or detail. Totals count attempts since Clear. The most recent 40000 refusals are retained, newest first, in pages of 100. `evicted` counts older refusals. `/api/calls/status` also returns `reasons`. Call `calls_reasons` through MCP for the first page.

Unseen types and inlined calls cannot be counted. An inlined call never reaches a separate entry.

### Watch a scene

Scene watch starts with live components. Choose an assembly for plain classes. A name excluded by the scene filter never becomes a candidate. The watch journal applies to the whole feature. A shared entry has a single owner and additional names in `aliases` when another candidate reaches that entry. Its hit count cannot distinguish aliases.

### Choose a recording mode

In Methods choose Full, Count or Sample. `POST /api/calls/mode` accepts a method id and `stride`. Use 0 for counting, 1 for normal capture or 2 to 100000 for one candidate per N hits. Full and Sample still obey capture limits. `filtered` counts hits excluded by the chosen mode. Ignore first waits before scanning or installing scene hooks. Set `mute_active` to true on `POST /api/calls/scene` or select Mute active to count during setup and then mute methods seen in the next `ignore_seconds` seconds until Resume. Both modes are off at zero seconds. Pause does not stop counting.

### Read a captured call

Entry capture has no return value or duration. It keeps one caller. Stack arguments and unknown layouts can be unavailable. A missing value does not mean zero.

### Return values

Design for optional return capture. Entry instrumentation alone cannot identify a returned value. A future adapter would require a verified signature, an exact ABI match and per-thread pairing of nested entries with their exits. Only complete pairs could report elapsed time. Exceptions and missing exits would produce incomplete events. Deeper stacks would need bounded unwinding on the originating thread. These options stay disabled until a device fixture verifies each layout and failure path.

### Example

~~~lua
print(main_thread_status().ready) -- true once the main thread is ready
~~~

### Reference table

Name | Type | Meaning
--- | --- | ---
N1 | Frame | No recognized stack frame
N2 | Instructions | Unsupported word in the first four
N3 | Entry | Unsupported load/store or short entry
N4 | Mapping | Mapping, alignment, read or changed entry
N5 | Name | Excluded callback
N6 | Signature | Metadata, constructor, generic, abstract, P/Invoke, thread or parameter limit
N7 | Scene | Lifecycle method excluded
N8 | Scope | Classes outside the scene are unknown. No synthetic count.
N9 | Address | Already owned or ambiguous
N10 | Limit | Active hook or assembly scan limit
N11 | Conflict | Another hook or instrumentation error
N12 | Journal | Watch blocked or journal unavailable
L1 / L2 | Throttled | Per-method / total limit
L3 / L4 | Lost | Busy lock / formatting over 2 ms
L5 | Eviction | Old record removed by retention limit
L6 | Muted | Pause, ignore or stale generation. Check callback_errors and reentered separately.

## Native code preview

~~~text
native.resolve(query), native.read(query), native.disasm(query) -> table
~~~

### Find a method

Open in Native accepts a hex address, `libil2cpp.so+0x...` or `Class.Method`. Select Methods and scroll to load entries by address. Game analysis reads the libil2cpp.so method index in pages of 80, up to 200,000 entries. Search by type, method or address. The dropdown lists the 50 largest types. Cancel stops further pages. This covers indexed methods only.

### Navigate the CPU view

Right-click an instruction or select it and press Actions on a phone or VR headset. Wide screens show registers beside the CPU table. Drag the divider to adjust the pane width. Select Registers to open the pane again. On phones each tool uses the whole view. Choose Back to CPU to return. CPU returns to instructions. With the table focused, use Up and Down to select, Enter to follow a target and Shift+F10 to open Actions. Hex shows bytes and RVA on small screens.

### Read strings and C# previews

Strings lists detected ASCII references across the selected indexed method range, limited to 1 MiB and about 1,024 matches. Results open the referencing instruction. In the C# viewer, press the ARM64 address beside a method to expand the first eight instructions with absolute addresses and RVAs. These are native instructions, not recovered source lines.

### Follow a target

Select a target to follow it. Click an address or offset to copy it. Back and Forward keep up to 100 locations. Check Calls shows the matching entry from the current watch list. Scroll to read more instructions.

### Read a page from Lua

Read and disasm return up to 512 bytes per page. Follow `next` or pass a byte offset as the second argument. `native.xrefs(query, offset)` scans direct branches, ADR and adjacent ADRP plus ADD references in this mapping. Continue with next until zero. Pseudocode requires a Rewind build. Assembly remains available without it.

### Entry controls

`native.hook(query, condition)` traces a single supported Calls entry. The optional condition accepts `x1==0x10`. `native.pause(query, condition)` arms one worker pause for up to three seconds. Confirm Allow Unity pause in the browser to pause Unity. While paused, routes that could wait for Unity report paused.

Poll `native.state()` for the latest snapshot. Use `native.set(tostring(state.serial), "1=42")` for an editable integer argument during a pause.

Slots 0 through 7 are x registers and slot 8 starts at SP. `native.resume(tostring(state.serial))` resumes and `native.stop()` stops tracing.

A paused Unity thread cannot service Lua. Use the web controls in that case.

### Interpret addresses

The nearest name is an estimate. It does not prove a function boundary. The C++ decoder shows unknown instructions as `.word`.

### Lua and MCP

Lua and MCP share read, disasm and resolve. Pass `query` in MCP. The initial lookup starts the asynchronous index. Retry if `pending` is true. Check `error` for unavailable or ambiguous methods. Addresses are strings. Read returns rows with bytes. Disasm adds instruction and optional target. Resolve returns name, address, offset and delta.

### Example

~~~lua
local query = "UnityEngine.Transform.get_position"
local info = native.resolve(query)
if info.error then
    print(info.error)
else
    print(info.name, info.offset) -- Method name and module-relative offset
    local data = native.read(info.address)
    local view = native.disasm(info.address)
    if data.rows and view.rows then print(data.rows[1].bytes, view.rows[1].instruction) end
end
~~~

## Mod lifetime and logging

~~~text
luabnm.mod(def), mod:on_load(fn), mod:on_unload(fn), mod:own(item[, release]), mod:unload()
~~~

Use a unique `id`. A second registration unloads the previous owner. `on_load` executes immediately.

Cleanup callbacks and owned resources release in reverse registration order on manual unload or a main-thread workspace restart, Stop or Reset. Exceptions in one cleanup are logged and later callbacks still run.

If Unity is unavailable the runtime reports skipped cleanup. Use an explicit release function for custom handles. Plain global tasks and hooks are outside this ownership model.

Use `mod.log.info`, `mod.log.warn`, `mod.log.error` and `mod.log.once(key,text)`. Identical consecutive messages within a second are summarized on the next output. `luabnm_capabilities().extensions` lists individual entry points.

### Example

~~~lua
local mod = luabnm.mod({id="demo.owner"})
mod:on_load(function() mod.log.info("ready") end)
mod.log.once("hello", "one message")
mod:own({}, function() mod.log.warn("handle closed") end)
mod:on_unload(function() mod.log.info("unloaded") end)
mod:unload()
~~~

## Scheduling and events

~~~text
mod:every(seconds, fn[, opts]), mod:after(seconds, fn), mod:on(name, fn), luabnm.emit(name, ...), handle:cancel()
~~~

Timed mod tasks need an installed tick hook. They run in a shared scheduler on the main thread. The default repeating policy backs off after failures, starting at 0.25 seconds. Choose `on_error` of `stop`, `continue` or `backoff`. Plain Lua tasks keep the existing stop policy. A failed event listener is disabled individually.

Events `update`, `fixed_update` and `late_update` require a matching tick method and fire only during that tick. A skipped scheduler pump also skips that event. The delta is elapsed pump time. Unsupported phases and scene or application lifecycle subscriptions return nil and a reason. Custom events are synchronous.

### Example

~~~lua
local mod = luabnm.mod({id="demo.tasks"})
mod:on("greeting", mod.log.info)
luabnm.emit("greeting","hello")
if has_tick_hook() then
    local timer = mod:every(1, function() mod.log.info("tick") end, {on_error="continue"})
    mod:after(3, function() timer:cancel() end)
    local sub, reason = mod:on("update", function(dt) mod.log.once("dt",dt) end)
    if not sub then mod.log.warn(reason) end
end
~~~

## Coroutines

~~~text
mod:spawn(fn), luabnm.wait(seconds), luabnm.wait_frames(n), luabnm.wait_until(fn[, timeout])
~~~

All mod jobs share one on_update slot. The first resume is on a later pump. Frame waits count main-thread pumps. The predicate wait returns a boolean. Cancelled or unloaded jobs never resume. Call waits only inside spawn. The shorter names wait, wait_frames and wait_until are local to manifest environments.

### Example

~~~lua
if has_tick_hook() then
    local mod = luabnm.mod({id="demo.jobs"})
    mod:spawn(function()
        luabnm.wait(0.5)
        luabnm.wait_frames(2)
        print(luabnm.wait_until(is_main_thread, 1)) -- true if the condition succeeds before timeout
    end)
end
~~~

## Preferences

~~~text
mod:prefs(group), prefs:entry(key, default[, options]), entry:get(), entry:set(value), entry:on_changed(fn)
~~~

A tick hook is required. Scalars may be strings, booleans or finite numbers. Numeric min and max are inclusive. Invalid writes raise an error. The workspace stores `prefs/id.json` by temporary file and rename after a quiet half second or during unload. A malformed file or wrong entry is backed up as `.json.bak` before replacement.

### Example

~~~lua
if has_tick_hook() then
    local mod = luabnm.mod({id="demo.settings"})
    local speed = mod:prefs("movement"):entry("speed",1,{min=0.1,max=10})
    speed:on_changed(function(value,old) print(old,value) end)
    speed:set(2)
    print(speed:get()) -- 2
end
~~~

## Manifest projects

~~~text
luabnm.load_mods(), luabnm.list(), luabnm.reload(id), luabnm.unload(id), mod:export(key,value), luabnm.import(id,key)
~~~

### Create a mod

Call load_mods explicitly. Create `mods/demo/mod.json` with { "id": "demo", "entry": "main.lua" } and a main.lua containing `mod:export("message","hello")`. A manifest entry receives `mod` automatically. The environment has private global assignments and a local module cache. Shared libraries and global workspace modules remain shared. This is not a security sandbox.

### Manifest options

Optional keys include name, author, version, package, numeric priority, dependencies, optional_dependencies and incompatible. Dependencies are id arrays. Higher priority runs first subject to dependencies. A stale load.pending file prevents automatic retry after interruption. Check the mod before removing that marker. Reload recompiles the selected project, invalidates its local imports and leaves other owners in place. Existing references in consumers are not rewritten.

### Manage a running mod

MCP provides mod_list, mod_reload, mod_unload, mod_hooks and mod_profiler. Hooks report lock_busy, recursion, inactive, thread_unavailable and timeouts. The global hook API retains one callback per address.

### Component lifetime

Keep one owner per instance. Release callbacks when the mod unloads. This build cannot inject new runtime types.

### Example

~~~lua
local ids, skipped = luabnm.load_mods()
for id, reason in pairs(skipped) do print(id, reason) end
for _, id in ipairs(luabnm.list()) do print(id) end
if luabnm.import("demo","message") then
    luabnm.reload("demo")
    luabnm.unload("demo")
end
~~~

## Callback profile

~~~text
luabnm.profiler.enable(boolean), luabnm.profiler.report()
~~~

Off by default. Start resets the totals. Report returns mod callback groups sorted by total seconds with calls, average, max and errors. Give timed tasks a name in options to separate them. The counts exclude native work performed outside the callback and coroutine resumes.

### Example

~~~lua
luabnm.profiler.enable(true)
local mod = luabnm.mod({id="demo.stats"})
mod:on_load(function() mod.log.info("ready") end)
luabnm.profiler.enable(false)
for _, row in ipairs(luabnm.profiler.report()) do print(row.name,row.calls) end
mod:unload()
~~~

