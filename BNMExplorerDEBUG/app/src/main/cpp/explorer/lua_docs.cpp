/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                    ./lua_docs.cpp
    Inline MCP help generated from reference.json
*/

#include "lua_docs.hpp"

const char* lua_topic(const std::string& topic) {
    if (topic == "workspace") return R"BNM(# Explorer windows

Open Windows or press Ctrl+K to find a view. Press F1 or select Help to see instructions for the current view. The arrow in the bottom bar switches to the previous view.

## Scene

Browse objects and components.

1. Read the hierarchy, then expand a scene or search loaded branches. Switch to Object Search to look beyond the expanded tree.
2. Select a GameObject and open its component in Inspector. Filter by field, property or method. Expand gives the component the whole window.

If the tree is empty, load a scene and choose Read hierarchy. Live refreshes loaded branches.

[Related reference](https://silenterased.github.io/BNMExplorer/#guide/inspection)

## Class

Browse assemblies and C# declarations.

1. Open Assemblies. Choose an assembly, namespace and class, or use Search to find a member by name.
2. Select the address next to a method for an ARM64 preview. Open Instances to find objects of this type.

A declaration can exist without a live instance. Check the assembly and namespace before switching to Instances.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/find_class)

## Instances

Find live objects of a class.

1. Choose a class in Assemblies. Filter the list by object name or address. Scroll to load more rows.
2. Select Open to inspect one instance. Highlight marks its bounds in the scene. Clear highlight removes the marker.

Refresh after changing scenes. An empty list can mean the class has no active objects.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/scene_get_objects)

## Members

Read fields and inspect a target.

1. Open an object from Instances, or select Pick instance. For a class member select Static and check the assembly, namespace and class.
2. Choose Inspect target. Check the declared type before editing a field. In the Scene inspector, Evaluate opens one form for all method arguments.

If you changed scenes, pick the object again. Its previous address may no longer be valid.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/get_set_field)

## Scanner

Compare field values across frames.

1. Choose Exact value, enter a known number and select First scan. The result list shows matching fields on active scripts.
2. Change the value in your scene. Choose Changed or enter its new value and select Refine. This narrows the existing results.

Clear the text filter if you cannot see a match. First scan starts a fresh search. Stop interrupts the current scan.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/probe)

## Native

Read ARM64 instructions and method details.

1. Open a method from Class or choose Methods. Scroll to load more entries. Filter loaded rows only searches the entries already fetched.
2. Select a row and choose Actions. A right-click opens the same menu. On a wide screen drag the divider to adjust the registers pane.

On a phone use Back to CPU to close the details view. If the index is still loading, wait and retry.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/native-preview)

## Calls

Review recorded method calls.

1. Start with the call log. Filter by class, method, argument or thread. Turn Follow off to read an earlier event.
2. Latest per method reduces repeated events. Open Methods to see the current list. Export log saves the visible data.

For a missing entry, expand Filters, limits & diagnostics and choose Skipped methods. Check whether logging is paused.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/calls-reasons)

## Loops

Review repeating field updates.

1. Check the class, field, target and interval on each active row. Use the filter to isolate one target.
2. Choose Stop on one row to end that update. Refresh to confirm the row is gone. Stop all affects every listed loop, including filtered rows.

If the list is empty, check Lua > Tasks for scheduled Lua callbacks. Those have a separate lifetime.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/cancel)

## Freeze

Check blocked scene actions.

1. Open Scene and check the Freeze state. This page lists attempts that Freeze intercepted while active.
2. Filter by caller, action or target. Clear removes the recorded history. It does not resume a game held at startup.

If the game is waiting at launch, use Manager and choose Resume now.

[Related reference](https://silenterased.github.io/BNMExplorer/#guide/limits)

## Lua

Edit files, run scripts and read output.

1. Open Files and choose a workspace file. Use the file toolbar to create a script or upload an asset. On narrow screens the Files button toggles the list.
2. Run executes the open script. Inspect Output below the editor. Use Tasks for scheduled callbacks and Autorun to review the saved launch script.

Save edits before resetting the Lua state. Export ZIP downloads the workspace. Save on device stores a separate copy on the device.

[Related reference](https://silenterased.github.io/BNMExplorer/#guide/start)

## Signal

View the camera stream and input status.

1. Start one camera example from Lua on the Unity main thread. Return to Signal and check the status above the image.
2. Use Free mouse for normal pointer movement. On a desktop, Centered mouse and Lock mouse send relative movement. Escape releases the pointer.

If the stream stays blank, confirm that the selected camera is enabled and check camera_status in Lua.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/signal_overview)

## Manager

Manage startup and automatic scripts.

1. Review the current startup state. Resume now releases a launch hold. Freeze on next launch applies to the next start.
2. Set a finite timeout in seconds. Zero leaves the hold without a timeout. Check the workspace file path before enabling automatic Lua execution.

Test run now executes the configured file. Read the output before restarting the app.

[Related reference](https://silenterased.github.io/BNMExplorer/#guide/runtime)

## Game Info

Check Unity, Lua and runtime versions.

1. Read the Unity version, LuaBNM build and IL2CPP variant from the connected app. Refresh after restarting it.
2. Filter renamed methods by their original or runtime names. The two columns show how a method name changed in this build.

An empty mapping means this build supplied no name map. It does not mean the assembly is empty.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/dev_info)

## Settings

Adjust text, icons and highlights.

1. Change the interface font and size in Appearance. Check the sample before returning to a dense view such as Class.
2. Set the start and end colors, opacity and width for highlights. Choose Apply to update the visible lines.

Each section has its own Restore defaults button. If browser storage is unavailable, preferences last for this session.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/highlight)
)BNM";
    if (topic == "start" || topic == "module" || topic == "runtime" || topic == "threads" || topic == "crashes" || topic == "conversion" || topic == "refs" || topic == "stripped" || topic == "mcp" || topic == "limits" || topic == "inspection") return R"BNM(# Getting started

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#guide/start)

Run the checks in order. Verify that IL2CPP is ready, then confirm which thread runs your callback before accessing a Unity object.

## Quick start

~~~text
main.lua
~~~

Open `http://127.0.0.1:4192` on the device running your ARM64 Android debug build, or forward port 4192 over USB. Open Lua, paste the example and press Run.

The first line reports the Lua version and whether IL2CPP has loaded. If it says `false`, wait for the game to finish starting before looking up classes. Keep the server on a private connection. It can run scripts and change game state.

### Example

~~~lua
print(_VERSION, il2cpp_loaded()) -- Lua 5.1  true when ready
if il2cpp_loaded() then
  print(find_class("UnityEngine.Camera"):is_valid()) -- true if Camera is available
end
~~~

## Modules and require

~~~text
require(module_name) -> value
~~~

`require` loads Lua files from the workspace. The module runs once per Run and its return value is cached. A module that returns nothing is cached as `true`. A circular require raises an error.

Each Run clears the module cache, so edits apply the next time you press Run.

### Example

~~~lua
local movements = {}
local active = false

function movements.enable()
  active = true
end

function movements.disable()
  active = false
end

function movements.update()
  if not active then return end
end

return movements
~~~

### Using a module

Save the first block as `mods/movements.lua`. Put this second block in `main.lua`.

~~~lua
local movements = require("mods/movements.lua")

on_game_start(function()
  movements.enable()
  every(0.1, movements.update)
end)
~~~

### Reference table

Call | Kind | Result
--- | --- | ---
require("movements.lua") | file | Name ending in .lua is used as is
require("lib.utils") | dotted | Dots become folders, loads lib/utils.lua
require("lib/init.lua") | path | Slashes work too
require("lib") | folder | A folder name loads lib/init.lua

## Runtime facts

~~~text
Lua 5.1
~~~

One persistent Lua state serves everything. Globals and closures survive between Runs until you press Reset. Numbers are doubles, there is no integer type, no `goto` and no bitwise operators (use `bit`).

Running a new file stops all tasks of the previous run, disables hook callbacks (the trampolines stay and forward to the original methods) and clears the module cache.

Output also goes to a log file on the device that survives a game crash. The async output buffer holds 65536 characters and drops the oldest lines first. GET /api/lua/tasks can initialize the Lua state on the Unity main thread. A 503 reply means initialization or locking could not finish. Check the error before retrying.

### Example

~~~lua
dev.debug_pcall(true)
print(dev.log_path()) -- Absolute path of the current log

local ok, err = pcall(function()
  error("something broke")
end)
print(ok, err) -- Success flag and error detail, if any
~~~

### Reference table

Item | Value | Notes
--- | --- | ---
Removed globals | list | dofile, loadfile, module, package, io, os, debug, newproxy, gcinfo
Chunk timeout | 5 s | Raises "script timeout"
Scheduler callback timeout | 1 s per call | Same error
print | tabs | Joins values with tabs. Returned chunk values print one per line
SyntaxError: ... | compile | Script did not parse
RuntimeError: ... | runtime | Includes line and traceback
TaskError (task N): ... | task | The task is killed
MainThreadError: ... | main_thread | Error inside a main_thread callback
AsyncCallbackError: ... | http | Error inside an async http callback
[Hook N Class::Method] ... | hook | The original method runs afterwards

## Threads and the tick hook

~~~text
set_tick_hook(class, method)
~~~

A chunk started with Run asks for Unity main-thread execution. If no compatible frame hook can be installed, the run is rejected with a diagnostic and does not fall back to a worker thread.

Scheduler callbacks (`every`, `after`, `on_update`, `on_game_start`) run on a background worker by default. Many Unity calls survive that, some crash the game. Install a tick hook once, or call `dev.main_tasks(true)`, to move task callbacks onto the main thread.

`dev.info().on_main_thread` is the cheapest check for which thread you are on.

### Example

~~~lua
if not has_tick_hook() then
  local ok, err = pcall(set_tick_hook, "OVRManager", "LateUpdate")
  if not ok then print("tick hook failed", err) end
end

print(dev.info().on_main_thread) -- true inside a Unity main-thread callback
print(dev.info().tick_hook, dev.info().main_pumping) -- Example: true  true when the tick is active
~~~

## Crash rules

~~~text
read before writing
~~~

### Before you run a task

LuaBNM calls native code directly. A bad call kills the game and you have to relaunch. These practices reduce common errors but cannot contain native faults.

- Unity calls run on the main thread. Install `set_tick_hook` once at the top of `main.lua`.

- Check every reference before use with `is_valid`. Destroyed objects stay in Lua as dead references.

- Never call `find_objects_of_type` or `scene.get_objects` every frame. Cache the result and refresh it at most every 2 seconds.

- Skip inactive objects before reading their components.

- Wrap the body of every periodic callback in `pcall` and stop the task on the first error.

- Cache `find_class` and `get_method` results in locals. Do not resolve names inside loops.

- Read vectors once per frame into locals. Every `t.position` read builds a new table.

- Do not call `http.request` in a frame callback. Use the async versions.

- For ordinary Lua errors use `dev.debug_pcall(true)` and `dev.guard`. Neither contains a native crash.

- Never write to a field or call a method you found by walking a class dump without checking the type with `ref:list_members()` first.

### Example

~~~lua
local function safe_every(seconds, fn)
  local id
  id = every(seconds, function()
    local ok, err = pcall(fn)
    if not ok then
      cancel(id)
      print("task stopped: " .. tostring(err))
    end
  end)
  return id
end

local cache = {}
local cache_time = 0

safe_every(0.5, function()
  if get_time() - cache_time > 2 then
    cache = find_objects_of_type("UnityEngine.Rigidbody")
    cache_time = get_time()
  end
  for _, body in ipairs(cache) do
    if is_valid(body) then
      local velocity = body.velocity
    end
  end
end)
~~~

## Lua and IL2CPP values

~~~text
argument and return conversion
~~~

Method arguments convert by the declared IL2CPP parameter type, and return values convert back the same way. Overloads are picked by argument count first, then by types. A wrong count raises `method 'Name' expects N arguments, got M`.

Structs come back boxed and readable. Reading a struct field boxes a copy, so to change the owner write the whole struct back.

### Example

~~~lua
local t = some_object.transform
local p = t.localPosition
p.y = p.y + 1
t.localPosition = p

local bounds = some_collider.bounds
print(bounds.center.x, bounds.size.y) -- Center X and full height in world units

player.ID = "28973212732379415"
~~~

### Reference table

IL2CPP type | Lua value | Notes
--- | --- | ---
bool | boolean | Lua boolean
int8 to uint64, float, double, char, IntPtr | number | Enums are plain numbers
int64, uint64 | number or string | Pass a decimal or 0x hex string when the value can exceed 2^53, doubles round past that
string | string | nil gives a null string, a null string comes back as nil
Vector2/3/4, Quaternion, Color | table | From vec2, vec3, vec4, quat, color. Any table with x y z w or r g b a numbers works
Object parameter | reference, nil or string | nil is null, a string becomes a managed string
Other structs | boxed ref or address | Struct returns come back boxed
ref / out parameters | address | Use memory.read* and memory.write*

## Object references

~~~text
reference userdata
~~~

`find_class`, `wrap`, component lookups, method returns and field reads return reference userdata. A reference stores a class and, for instances, an object pointer held by a GC handle, so the object cannot be collected while Lua holds it. A class reference has no instance and reads as the static side.

Everything that is not a special member is looked up by name on the class and its parents. Properties read through the getter and write through the setter. Fields read and write directly. `ref:Name(args)` calls an instance method, `ref.Name(args)` a static one. An unknown name raises `member 'Name' not found`.

Two references are equal with `==` when they point at the same object. `tostring(ref)` gives `Namespace.Class<ObjectName @ 0xADDRESS>`.

### Example

~~~lua
local player = game_object.Find("GorillaPlayer")
local body = player:get_component("UnityEngine.Rigidbody")
body.velocity = vec3(0, 10, 0)
player.transform.localScale = vec3(1.5, 1.5, 1.5)

local pos = player.transform.position
print(pos.x, pos.y, pos.z) -- Example: 0  1.5  -2
print(tostring(player))
~~~

## Stripped builds

~~~text
has_class, list_assemblies
~~~

Games strip assemblies. `find_class` on a missing class returns an invalid reference instead of raising, so a script that assumes the class exists fails silently later. Check with `has_class` first and list what survived with `list_assemblies` and `list_classes`.

Stripping also removes property accessors. Member lookup falls back to `get_X` and `set_X` methods automatically, and `list_properties` shows `getter` and `setter` flags so a script can check before reading.

### Example

~~~lua
if not has_class("UnityEngine.AudioClip") then
  error("this build has no AudioClip")
end

for _, name in ipairs(list_assemblies()) do
  print(name)
end

for _, p in ipairs(find_class("UnityEngine.Camera"):list_properties("fieldOfView")) do
  print(p.name, p.getter, p.setter) -- Property name and its available accessors
end
~~~

## MCP session

~~~text
POST /mcp
~~~

Connect to the local endpoint with an MCP client. Start with tools/list. Request `lua_api_docs` with a topic such as `arrays`. Search with `search_symbols`, reuse next_cursor as cursor until complete and check progress. Use scene_branch for children and dump_cancel to stop a scene export. Use lua_stop to request interruption. Check state after timeouts before repeating a change.

### Example

~~~json
{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"lua_api_docs","arguments":{"topic":"arrays"}}}
~~~

## Known limits

~~~text
Android · arm64-v8a
~~~

### Numeric precision and runtime limits

Lua numbers use doubles. Use ptr for full addresses. Method hooks require a compiled, supported register signature. A timeout cannot stop a blocking native call. Stripped builds can omit classes or methods. A hook can miss a frame while Lua is busy.

### Scene and recovery limits

Read hierarchy loads roots on demand using the array or list overload. If Unity cannot enumerate roots, the browser pauses Live and tries Full hierarchy once. Full hierarchy includes persistent objects and may pause the game. Select Read hierarchy to retry paged loading. A dump skips complex fields and caps depth, time, size and preview. Recovery markers indicate interrupted operations, including forced app exits. Re-enable a feature only after checking the cause. Freeze covers intercepted calls only.

### Device access

Use a trusted debug device. Port 4192 can change memory and run code. Keep it off shared networks. Camera and game-specific samples need matching components. Device checks are pending.

### Example

~~~lua
print(9007199254740992 == 9007199254740993) -- true because Lua rounds the second value
~~~

## Read class and instance data

~~~text
GET /api/allclasses?q=Camera&a=UnityEngine.CoreModule&limit=50&cursor=0
~~~

### Search classes

Use a private debug connection to port 4192. The items array contains a, ns, name and t. Pass the next_cursor string unchanged until it is null. A limit can be 1 to 500. Use path for an assembly/namespace/class filter. A request without parameters retains the legacy full array.

### Read class metadata

GET /api/class accepts a, ns and n. Omit .dll or include it. The static flag is independent of the property setter flag s. val reads initialized static storage and auto-property backing fields. A null result can also mean unavailable or unsupported storage. Set values=0 to skip these reads. For a computed property, explicitly call its getter with invoke_method on the main thread. A getter can change game state.

### Inspect an instance

GET /api/object/info?addr=HEX&fields=1 adds bounded fields and props. Check truncated. The inspector can request live property values. Dictionary inspection skips unused and deleted entries. POST /api/invoke needs the declared argument types. Enum results use decimal text.

### Evaluate a method

In Inspector, filter by method name and check the parameter types. Choose Evaluate, fill all arguments in the same form and choose Run. The return value appears under the method. If the call fails, edit the values and retry. A method without arguments runs immediately. Use Escape to dismiss the form.

### Example

~~~lua
local camera = find_class("UnityEngine.Camera")
if is_valid(camera) then
  for _, field in ipairs(camera:list_fields()) do
    print(field.name, field.type) -- One name and declared type per visible field
  end
end
~~~

)BNM";
    if (topic == "menus" || topic == "panel_layout" || topic == "facing_player" || topic == "point_in_front" || topic == "hit_test" || topic == "read_game") return R"BNM(# Menus and placement

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#guide/panel_layout)

Start with one panel and one button. Check their positions while you turn your head, then add rows and input handling.

## Panel layout

~~~text
localPosition grid
~~~

### Keep one coordinate system

Most broken menus mix world space and local space. Parent every button, label and icon to one `panel_root` object, set their positions with `localPosition`, and move or rotate only `panel_root` in world space. The distance from the panel to a button is then a fixed local offset.

### Place the front face

A face that reads correctly looks along local +Z, so put children at negative local Z (-0.005 and smaller) to sit between the panel and the viewer. A world-space canvas with scale 0.001 makes one canvas unit equal one millimeter, so a 300 x 80 button is 0.3 m x 0.08 m. Do sizes and gaps in the same unit.

### Example

~~~lua
local function slot_position(col, row, cols, pitch_x, pitch_y, top_y)
  local x = (col - (cols - 1) / 2) * pitch_x
  local y = top_y - row * pitch_y
  return vec3(x, y, -0.005)
end

local button_w, button_h, gap, padding = 0.3, 0.08, 0.02, 0.03
local cols, rows = 2, 4
local pitch_x = button_w + gap
local pitch_y = button_h + gap
local panel_w = cols * pitch_x + 2 * padding
local panel_h = rows * pitch_y + 2 * padding
local top_y = panel_h / 2 - padding - button_h / 2
~~~

### Reference table

Name | Type | Formula
--- | --- | ---
pitch_x | number | button_width + gap
pitch_y | number | button_height + gap
panel height | number | rows * pitch_y + 2 * padding
panel width | number | cols * pitch_x + 2 * padding
top_y | number | panel_height / 2 - padding - button_height / 2

## Facing the player

~~~text
LookRotation(target - camera)
~~~

Text and canvases read correctly from the side opposite their forward direction, so aim them away from the camera. `LookRotation(target - camera)` is right. `LookRotation(camera - target)` mirrors the text. Zero the `y` component to keep the panel upright and skip the update when the vector is close to zero.

### Example

~~~lua
local quaternion_class = find_class("UnityEngine.Quaternion")

local function face_away_from(root_transform, camera_transform)
  local direction = root_transform.position - camera_transform.position
  direction.y = 0
  if direction:length() < 0.001 then return end
  root_transform.rotation = quaternion_class.LookRotation(direction:normalized(), vec3(0, 1, 0))
end
~~~

## In front of a hand

~~~text
origin + forward * d + up * h
~~~

Take the source transform and move along its own forward and up axes. Never add raw world offsets. If the hand transform comes back nil, print the `class_name` of the candidate object and look for a child named like the controller or anchor. Do not fall back to the world origin, the menu would spawn at 0,0,0 and look invisible.

### Example

~~~lua
local function point_in_front(source_transform, forward_distance, up_offset)
  local origin = source_transform.position
  local forward = source_transform.forward
  local up = source_transform.up
  return origin + forward * forward_distance + up * up_offset
end
~~~

## Hit test

~~~text
InverseTransformPoint(world_point)
~~~

Convert the touch point into panel space and compare it against the button rectangle. Keep `depth` between 0.02 and 0.04 for a finger poke, smaller values miss fast hands.

### Example

~~~lua
local function button_hit(panel_transform, world_point, center, half_w, half_h, depth)
  local local_point = panel_transform:InverseTransformPoint(world_point)
  return math.abs(local_point.x - center.x) <= half_w
    and math.abs(local_point.y - center.y) <= half_h
    and math.abs(local_point.z - center.z) <= depth
end
~~~

## Reading the game first

~~~text
workflow
~~~

Read before you write. The order below avoids most trial and error.

- Call `find_class("Namespace.Class", "Assembly-CSharp.dll")` and `:dump()` the classes that matter. Read the real field names and types.

- Look for the singleton or player class first: `Instance`, `Player`, `Manager`, `LocalPlayer`.

- Read a value and print it before you write to it.

- Hook one method, log its arguments, and build the feature from what you saw.

- Keep each mod in its own module that returns `enable`, `disable` and `update`.

### Example

~~~lua
local player_class = find_class("GorillaLocomotion.Player", "Assembly-CSharp.dll")
print(player_class:dump())

for _, field in ipairs(player_class:list_fields()) do
  print(field.name, field.type) -- Example: health  System.Int32
end

local instance = player_class.Instance
if is_valid(instance) then
  print(instance.maxJumpSpeed)
end
~~~

)BNM";
    if (topic == "probe") return R"BNM(# Probe - inspect active scripts

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/probe)

When you know a value but cannot name its field, compare the values on active components before and after a change.

## Probe

~~~text
probe.scan(value, type, limit)
probe.begin(value, type, limit)
~~~

If the HUD shows 100 health, start with 100. Then take damage and keep only the fields that changed.

Run these examples on the Unity main thread. Probe reads instance fields on active MonoBehaviours. Static fields and non-finite numbers are skipped.

### Find a value

Each row points to one field. Two scripts can hold the same value. Use the class and field names to tell them apart.

~~~lua
local hits = probe.scan(100, "int", 64)
print(#hits, hits.truncated) -- Example: 2  false
for i, hit in ipairs(hits) do
  print(i, hit.class_name, hit.field_name, hit.value) -- Example: 1  Player  health  100
end
~~~

### Compare two snapshots

With a main-thread tick installed, run this script and change health within five seconds. `hits:changed()` replaces the list. Use `hits:unchanged()` to keep stable values or `hits:next(75)` to keep exact matches.

~~~lua
local hits = probe.scan(100, "int")
after(5, function()
  hits:changed()
  for _, hit in ipairs(hits) do
    print(hit.field_name, hit.previous, hit.value) -- Example: health  100  75
  end
end)
~~~

### Scan a large scene over several frames

Use a main-thread tick. `probe.scan` finishes in one call and can stall a frame. `probe.begin` lists scripts immediately, then each step processes one script. Call `job:cancel()` to keep partial results.

~~~lua
local job = probe.begin(nil, "any", 512)
local task_id
task_id = on_update(function()
  if not job:step() then return end
  cancel(task_id)
  print(#job, job.truncated) -- Example: 512  true
end)
~~~

### Read a known field

Replace `Fixture.health` with the class and field from your scene. A hit includes `object`, `address`, `offset`, `class_name`, `field_name`, `previous` and `value`. Use `hits:to_list()` to copy the rows. Assigning to `hits[i]` writes through the managed setter. Refresh the snapshot before reading the new value.

~~~lua
local hits = probe.scan(100, "int")
for _, hit in ipairs(hits) do
  if hit.class_name == "Fixture" and hit.field_name == "health" then
    local field = probe.find("Fixture.health")
    print(field:get(hit:inspect())) -- 100 in the test fixture
    break
  end
end
~~~

### Match a stored value

A signature identifies bytes in a field. Other fields can match, and the same field can stop matching when its value changes. `probe.scan_signature("FC E0 ?? 00")` accepts one to eight bytes. In Assemblies, select Generate Signature, choose an instance and copy the result or send it to Scanner.

~~~lua
local hits = probe.scan(50, "int")
if #hits > 0 then
  local sig = probe.signature(hits[1])
  print(sig.text) -- 32 00 00 00 for an Int32 value of 50
  sig:save("sample")
  local saved = probe.signature_load("sample")
  print(#saved:find()) -- Number of fields with those bytes
end
~~~

### Limits

Probe checks up to 8192 scripts and budgets 128 members or 2 ms per object. Exact strings can contain up to 128 UTF-8 bytes and no embedded NUL. For a known member use field:get(instance), field:set(instance, value) or field:address(instance). Use nil for a static member. For methods use method:call(instance, ...) or select an overload with get_method and explicit parameter types.

### Arguments

Argument | Default | How to choose
--- | --- | ---
value | Required | Pass an exact value. Use `nil` with `"any"` to list numeric fields.
type | int | Use `int`, `long`, `byte`, `float`, `double`, `string` or `any`. Pass large 64-bit integers as decimal strings.
limit | 4096 | Choose 1 to 50000. Check `hits.truncated` before treating a result as complete.

**On failure** If the list is empty, check the field type and whether the object is active. A floating-point health field needs "float" even when the HUD shows a whole number.

)BNM";
    if (topic == "core" || topic == "print" || topic == "is_valid" || topic == "wrap" || topic == "get_time" || topic == "hex" || topic == "il2cpp_loaded" || topic == "ptr") return R"BNM(# Core and values

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/print)

Check a reference before reading it. Use the log to distinguish a missing object from an object with a zero value.

## print / log_info

~~~text
print(...)   log_info(...)   log_warn(...)   log_error(...)
~~~

`print` joins its arguments with tabs and writes them to the output panel and the device log file. `log_info`, `log_warn` and `log_error` do the same and also write to the Android logcat with the matching priority, so you can see them with `adb logcat`.

### Example

~~~lua
print("hp", 100, true) -- hp  100  true, separated by tabs
log_info("script loaded")
log_warn("player object is nil")
log_error("hook failed")
~~~

## is_valid / type_name

~~~text
is_valid(value) -> boolean   type_name(value) -> string
~~~

`is_valid` answers whether a value is safe to use.

- nil returns false.

- Non-reference values return true.

- A reference with an unresolved class returns false, which is what `find_class` gives for a class that does not exist.

- An instance reference returns true when the pointer is plausible and, for UnityEngine.Object subclasses, `m_CachedPtr` is not null. Destroyed Unity objects return false.

`type_name` returns the full class name for a reference, `"method"` for a method handle, `"vec"` for vector and color tables, and the Lua type name for everything else.

### Example

~~~lua
local player = scene.find_object("Player")
if is_valid(player) then
  print(type_name(player)) -- UnityEngine.GameObject for a scene object
end

print(type_name(vec3(0, 0, 0))) -- vec
print(type_name(42)) -- number
~~~

**On failure** A destroyed Unity object may still have a Lua reference. Check is_valid before reading its properties.

## wrap

~~~text
wrap(address) -> reference | nil
~~~

Casts a numeric address into a reference after plausibility checks on the pointer and its class pointer. It returns nil when the address looks invalid. Use it when you got a pointer from `memory.read64` or from a hook argument.

### Example

~~~lua
local address = memory.read64(base + 0x18)
local ref = wrap(address)
if ref then
  print(ref.class_name, hex(ref.addr)) -- Type name and current address
end
~~~

## get_time

~~~text
get_time() -> number
~~~

Monotonic seconds. Only differences between two calls mean anything. Use it for cooldowns and for measuring how long something took.

### Example

~~~lua
local started_at = get_time()
after(0.5, function()
  print(get_time() - started_at) -- About 0.5 seconds, depending on scheduling
end)
~~~

## hex / parse_hex

~~~text
hex(address) -> string   parse_hex(text) -> number
~~~

Use hex for unsigned 64-bit addresses. parse_hex converts to a Lua number and may round large values. Use ptr to keep all bits.

### Example

~~~lua
print(hex(ptr("18446744073709551615")), parse_hex("0x24")) -- 0xFFFFFFFFFFFFFFFF  36
~~~

## il2cpp_loaded

~~~text
il2cpp_loaded() -> boolean
~~~

True once the IL2CPP runtime is ready. Scripts that run very early can check it before touching any class.

### Example

~~~lua
if not il2cpp_loaded() then
  print("il2cpp is not ready yet")
  return
end
~~~

## 64-bit pointers

~~~text
ptr(address) -> pointer
~~~

Pass an exact nonnegative number through 2^53 − 1, a decimal or hex string, or another pointer. Add or subtract an exact byte offset. Compare pointers directly. Overflow and invalid input raise errors. Use the original allocation when freeing memory.

### Example

~~~lua
local p = ptr("0xB400001234567890")
print(hex(p + 4), p < p + 4) -- 0xB400001234567894  true
~~~

**On failure** Pass a decimal or hex string when an address exceeds the exact Lua number range.

)BNM";
    if (topic == "vectors" || topic == "vec_ctor" || topic == "quat" || topic == "color") return R"BNM(# Vectors and colors

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/vec_ctor)

Use a vector for position or direction, a quaternion for rotation and a color for RGBA channels. Assign edited values back to the Unity property.

## vec2 / vec3 / vec4

~~~text
vec2(x, y)   vec3(x, y, z)   vec4(x, y, z, w)
~~~

Constructors for vector tables. The fields are `x`, `y`, `z`, `w` and the tables are mutable. Any table with number fields named `x`, `y`, `z` or `w` is accepted wherever a vector is expected.

Operators work component-wise and the shorter operand decides the result length: `a + b`, `a - b`, `a * b`, `a / b`, `vector * number`, `number * vector`, `vector / number`, `-a` and `a == b`. Division by zero gives 0. `tostring(v)` gives `(x, y, z)`.

### Example

~~~lua
local a = vec3(1, 2, 3)
local b = vec3(0, 1, 0)
local sum = a + b
print(sum.x, sum.y, sum.z) -- 1  3  3
print(a == vec3(1, 2, 3)) -- true
~~~

### Direction and distance

~~~lua
local hand_pos = vec3(0, 1, 0)
local target_pos = vec3(2, 1, 4)
local dir = (target_pos - hand_pos):normalized()
print(dir, hand_pos:distance(target_pos), dir:dot(vec3(0, 0, 1)))
~~~

### Reference table

Method | Returns | Notes
--- | --- | ---
v:length() | number | Length of the vector
v:normalized() | vector | A zero vector stays zero
v:dot(other) | number | Dot product
v:distance(other) | number | Distance between two points

**On failure** Pass numeric components in the order shown.

## quat

~~~text
quat(x, y, z, w) -> quaternion
~~~

Creates a quaternion table. Missing values default to 0 except `w`, which defaults to 1, so `quat()` is the identity rotation.

### Example

~~~lua
local identity = quat()
local rot = quat(0, 0.7071, 0, 0.7071)
some_transform.rotation = rot
~~~

**On failure** Pass numeric components in the order shown.

## color

~~~text
color(r, g, b, a) -> color
~~~

Creates a color table with `r`, `g`, `b`, `a` from 0 to 1. Missing values default to 0 except `a`, which defaults to 1. A color with three components gets alpha 1 when returned from a hook.

### Example

~~~lua
local red = color(1, 0, 0)
local half_red = color(1, 0, 0, 0.5)
renderer.material.color = half_red
~~~

**On failure** Pass numeric components in the order shown.

)BNM";
    if (topic == "classes" || topic == "find_class" || topic == "has_class" || topic == "assembly" || topic == "ref_basic" || topic == "get_set_field" || topic == "get_method" || topic == "ref_new" || topic == "components" || topic == "ref_misc" || topic == "builtin_resource" || topic == "generic" || topic == "new_struct") return R"BNM(# Classes and members - properties and accessors

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/find_class)

Resolve a class by its full name. Check the assembly when two namespaces contain the same type. Inspect the declared parameter types before calling an overload.

## find_class

~~~text
find_class(full_name, [assembly_name]) -> class reference
~~~

Looks up a class by its namespace-qualified name. The text after the last dot is the class name and the rest is the namespace. The optional assembly name restricts the lookup, for example `"Assembly-CSharp.dll"`. Results are cached.

A missing class does not raise. The returned reference is invalid, so check it with `is_valid` or `has_class`. Unqualified names can resolve a unique match. Qualify names when assemblies collide.

### Example

~~~lua
local camera = find_class("UnityEngine.Camera")
if is_valid(camera) then
  print(camera.full_name) -- UnityEngine.Camera
end
~~~

## has_class

~~~text
has_class(full_name, [assembly_name]) -> boolean
~~~

True when the class exists in this build right now. Use it up front instead of assuming a class survived stripping.

### Example

~~~lua
if not has_class("UnityEngine.XR.InputDevices") then
  error("this game does not use Unity XR")
end
~~~

## assembly

~~~text
assembly(name):namespace(ns):class(name, [address])
assembly(name):class(full_name, [address])
~~~

Assembly-scoped lookup. A nonzero `address` wraps that address instead of looking the class up.

### Example

~~~lua
local player_class = assembly("Assembly-CSharp.dll"):namespace("GorillaLocomotion"):class("Player")
local same = assembly("Assembly-CSharp.dll"):class("GorillaLocomotion.Player")
~~~

## ref.addr / class_name / full_name

~~~text
ref.addr   ref.class_name   ref.full_name   ref:is_valid()   ref:get_class()
~~~

Special members on every reference.

- `ref.addr` is the object address, 0 for a class reference.

- `ref.class_name` is the short class name, `ref.full_name` the namespace-qualified one.

- `ref:is_valid()` is the method form of `is_valid(ref)`.

- `ref:get_class()` returns the class reference of an instance.

### Example

~~~lua
local cam = scene["Main Camera"]
print(cam.class_name, cam.full_name, hex(cam.addr)) -- Example: Camera  UnityEngine.Camera  0x…
print(cam:get_class().full_name) -- UnityEngine.Camera for a Camera instance
~~~

**On failure** If the object was destroyed, resolve it again before reading its class or members.

## get_field / set_field

~~~text
ref:get_field(name) -> value   ref:set_field(name, value)
~~~

Explicit field access. Fields and properties also read and write as `ref.name`, which is shorter and usually what you want. Use `get_field` and `set_field` when the name collides with a method or a Lua keyword.

For a static property, use `player_class.Instance`. For an instance property, use `player.transform`. If property metadata is missing, LuaBNM looks for a compiled `get_X()` or `set_X(value)` on the same declaring class. This also applies to inherited properties. Exact field and method names take priority over inferred properties. Names are case-sensitive.\n\nAn absent member raises an error. A getter returning nil means the lookup succeeded and the value is null. A read-only property rejects assignments. For indexers or ambiguous setters, call the method explicitly. `get_field` also checks properties and backing fields. `set_field` only writes fields.

### Example

~~~lua
local speed = player:get_field("maxJumpSpeed")
player:set_field("maxJumpSpeed", speed * 2)
player.maxJumpSpeed = speed * 2
~~~

## get_method / method handles

~~~text
ref:get_method(name, [argc_or_signature]) -> handle
~~~

Returns a method bound to the instance of that reference. A class reference gives static handles. A missing method gives an invalid handle, so check it before calling. Cache handles in locals.

Handles are callable directly. The handle also has helper methods. Use a comma-separated signature to select a concrete overload. Prefer a closed method over an open generic. A missing signature raises an error with candidates.

### Example

~~~lua
local menu = scene.find_object("Menu")
if is_valid(menu) then
  local set_active = menu:get_method("SetActive", "System.Boolean")
  print(set_active:get_name(), set_active:get_param_count()) -- SetActive  1
end
~~~

### Rebinding one handle to many objects

~~~lua
local get_name = find_class("UnityEngine.Object"):get_method("get_name", 0)
for _, body in ipairs(find_objects_of_type("UnityEngine.Rigidbody")) do
  get_name:set_instance(body)
  print(get_name())
end
~~~

### Reference table

Member | Returns | Notes
--- | --- | ---
handle(args...) | any | Calls the method, same as handle:invoke
handle:invoke(args...) | any | Calls the method
handle:is_valid() | boolean | False when the method was not found
handle:get_name() | string | Method name
handle:get_param_count() | number | Declared parameter count
handle:get_return_type() | string | Return type name
handle:set_instance(ref_or_nil) | nothing | Checks the live receiver and its class before rebinding. Pass nil to clear it.

**On failure** A missing signature raises a Lua error. Check list_methods and pass the declared parameter types in order.

## ref:new

~~~text
ref:new(...) -> reference
~~~

Constructs an instance of the class and picks the `.ctor` overload by argument count, then by types.

### Example

~~~lua
local texture = find_class("UnityEngine.Texture2D"):new(2, 2, 4, false)
local obj = find_class("UnityEngine.GameObject"):new("my_object")
print(texture.width, obj.name) -- 2  my_object
~~~

## get_component / add_component

~~~text
ref:get_component(type)   ref:add_component(type)   ref:get_component_in_children(type)
~~~

Component lookups on a GameObject or Component reference. The `type` is a full class name string such as `"UnityEngine.Rigidbody"` or a class reference. They return a reference or nil.

### Example

~~~lua
local go = scene["Player"]
local body = go:get_component("UnityEngine.Rigidbody")
if body then body.mass = 5 end

local light = go:add_component("UnityEngine.Light")
local child_renderer = go:get_component_in_children("UnityEngine.Renderer")
~~~

## destroy / find_objects / debug_info

~~~text
ref:destroy([delay])   ref:find_objects() -> table   ref:debug_info() -> string
~~~

`ref:destroy` calls `UnityEngine.Object.Destroy`, with an optional delay in seconds. On a class reference, `ref:find_objects()` returns every live object of that class. `ref:debug_info()` returns a short text with the class, pointer and validity for troubleshooting.

### Example

~~~lua
local cubes = find_class("UnityEngine.BoxCollider"):find_objects()
print(#cubes) -- Number of matching objects
cubes[1]:destroy(2.0)
print(cubes[1]:debug_info())
~~~

## get_builtin_resource

~~~text
get_builtin_resource(type, path) -> reference | nil
~~~

Loads a built-in Unity resource through `UnityEngine.Resources.GetBuiltinResource`. Common font paths are `"Arial.ttf"` and `"LegacyRuntime.ttf"`.

### Example

~~~lua
local font = get_builtin_resource("UnityEngine.Font", "LegacyRuntime.ttf")
if font then
  label_text.font = font
end
~~~

## Generic overloads

~~~text
ref:get_generic_method(name, [argc]) -> handle
handle:make_generic(...) -> handle
~~~

Inspect parameter types first. A numeric count alone can be ambiguous. Open generics need concrete type arguments and generated native code. Missing instantiations can fail on IL2CPP.

### Example

~~~lua
local marshal = find_class("System.Runtime.InteropServices.Marshal")
print(marshal:get_method("AllocHGlobal", "System.Int32"):is_valid())
~~~

## Box a value type

~~~text
new_struct(type, [fields]) -> reference
box(type, [fields]) -> reference
unbox(value) -> table
~~~

box is an alias of new_struct. Give a type name or class and a table keyed by instance field. Omitted fields start at zero. Pass the boxed result to methods expecting that struct. unbox copies fields into a Lua table. Unknown fields and unsupported layouts raise errors. Limit 1024 bytes.

### Example

~~~lua
local v = box("UnityEngine.Vector3", {x=2,y=3,z=4})
print(unbox(v).x) -- 2
print(find_class("UnityEngine.Vector3"):Dot(v, v)) -- 29
~~~

**On failure** Check the field list and type size. A class reference alone has no payload to unbox.

)BNM";
    if (topic == "scene" || topic == "scene_get_objects" || topic == "scene_find_object" || topic == "find_objects_of_type" || topic == "destroy" || topic == "asset_bundle" || topic == "assets") return R"BNM(# Scene

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/scene_get_objects)

Use a name when you know the GameObject. Use a component type when several objects can match. Run these lookups on the Unity main thread.

## scene.get_objects

~~~text
scene.get_objects() -> table
~~~

Returns active `UnityEngine.GameObject` instances. On Unity 6, the lookup can use FindObjectsByType. Calls in Scene mode also requests inactive MonoBehaviours when supported. In Calls diagnostics, enumeration_failed means Unity returned no array. An empty array is a successful query. It can be thousands of objects, so cache the result and refresh it at most every 2 seconds. Never call it per frame.

### Example

~~~lua
local all = scene.get_objects()
print(#all) -- Count of objects in this snapshot

for _, go in ipairs(all) do
  if go.activeInHierarchy and go.name:find("Button") then
    print(go.name)
  end
end
~~~

**On failure** An empty result can mean that the scene has not finished loading. Check again after the first frame.

## scene.find_object

~~~text
scene.find_object(name) -> reference | nil
scene.Name   scene["Some Name"]
find_object(name)
~~~

Wraps `GameObject.Find`, so it only sees active objects. `scene.Name` and `scene["Some Name"]` are shorthand for the same call, and `find_object` exists as a global.

### Example

~~~lua
local camera = scene["Main Camera"]
local menu = scene.find_object("Menu Root")
if is_valid(menu) then
  menu:SetActive(false)
end
~~~

**On failure** Check main thread access and whether the object still exists.

## find_objects_of_type

~~~text
scene.find_objects_of_type(type) -> table
find_objects_of_type(type) -> table
~~~

All live objects of one class, returned as references. Cache the result, do not call it every frame.

### Example

~~~lua
local bodies = find_objects_of_type("UnityEngine.Rigidbody")
for _, body in ipairs(bodies) do
  print(body.gameObject.name, body.mass) -- Example: Crate  2
end
~~~

**On failure** Check main thread access and whether the object still exists.

## destroy

~~~text
destroy(object_or_address, [delay_seconds])
~~~

`UnityEngine.Object.Destroy` with an optional delay. It accepts a reference or a raw address. The reference form `ref:destroy([delay])` does the same.

### Example

~~~lua
destroy(panel_root, 0.5)
panel_root:destroy()
~~~

**On failure** Check main thread access and whether the object still exists.

## Load an AssetBundle

~~~text
asset_bundle.load_from_file(path, [crc, offset]) -> AssetBundle | nil
AssetBundle.LoadFromFile(path, [crc, offset])
~~~

Place an Android AssetBundle in the device workspace. Pass its relative path on the Unity main thread. The loader reads the file synchronously. Large bundles can stall a frame.

CRC is an optional unsigned 32-bit checksum. Zero skips the check. Offset is the byte position of the bundle in the file and defaults to zero. Load dependencies first.

Unity 6 and earlier players can strip unused overloads. The loader uses the longest compatible public overload available. Release the bundle with `Unload(false)` to keep loaded assets alive.

### Example

~~~lua
main_thread(function()
  local bundle = asset_bundle.load_from_file("bundles/menu.bundle")
  if not bundle then return end
  local ok, prefab = pcall(function() return bundle:LoadAsset("assets/ui/menu.prefab") end)
  bundle:Unload(false)
  if not ok then error(prefab) end
end)
~~~

**On failure** Invalid paths, symlinks, invalid numeric arguments and missing methods raise a Lua error. Unity returns nil if it cannot load the file. Check the target platform, CRC and whether the same bundle is already loaded.

## Loaded assets

~~~text
scene.find_objects_of_type_all(type) -> managed array
~~~

On the Unity main thread, query Resources.FindObjectsOfTypeAll for inactive objects and loaded assets. This can be expensive. A stripped or unloaded type may be unavailable.

### Example

~~~lua
if has_class("TMPro.TMP_FontAsset") then
  local fonts = scene.find_objects_of_type_all("TMPro.TMP_FontAsset")
  print(#fonts) -- Number of loaded font assets
end
~~~

**On failure** Check main thread access and whether the object still exists.

)BNM";
    if (topic == "scheduler" || topic == "on_update" || topic == "cancel" || topic == "on_game_start" || topic == "main_thread" || topic == "set_tick_hook" || topic == "status") return R"BNM(# Scheduler

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/on_update)

Use after for a delay, every for intervals and on_update for frame work. Keep the returned ID so you can stop the task.

## on_update / every / after

~~~text
on_update(fn) -> id
every(seconds, fn) -> id
after(seconds, fn) -> id
~~~

Choose a callback by how often it should run. Save the numeric ID returned by each call so you can cancel it later.

- `on_update` runs on every pump with zero interval.

- `every` repeats every N seconds. Negative values clamp to 0.

- `after` runs once after N seconds.

The background worker pumps due tasks about every 8 ms. After `set_tick_hook` succeeds, tasks pump on the Unity main thread, throttled to once per 4 ms. A callback that runs longer than 1 second raises `script timeout`.

### Example

~~~lua
local count = 0

local id
id = every(1, function()
  count = count + 1
  print("tick", count) -- tick  1 through tick  5
  if count >= 5 then cancel(id) end
end)

after(10, function()
  print("ten seconds passed")
end)

on_update(function()
  local dt = time.deltaTime
end)
~~~

**On failure** Check the callback, task id and main thread pump.

## cancel / cancel_all

~~~text
cancel(id) -> boolean
cancel_all()
~~~

`cancel` stops one task and returns whether it existed. `cancel_all` stops every task. Running code manually several times inside one chunk stacks tasks, so call `cancel_all()` at the top of a script you re-run often. Pressing Run on a new file already cancels the tasks of the previous run.

### Example

~~~lua
cancel_all()

local blink = every(0.5, function()
  print("blink")
end)

after(3, function()
  print(cancel(blink)) -- true if the task was still registered
end)
~~~

**On failure** Check the callback, task id and main thread pump.

## on_game_start

~~~text
on_game_start(fn) -> id
~~~

Waits until Unity rendered its first frame (`Time.frameCount > 0`, checked every 0.25 s) and then runs `fn` once. Use it for anything that needs a live scene.

### Example

~~~lua
on_game_start(function()
  print("first frame", time.frameCount) -- Example: first frame  241
  local player = scene["Player"]
end)
~~~

**On failure** Check the callback, task id and main thread pump.

## main_thread

~~~text
main_thread(fn)
~~~

Queues `fn` onto the Unity main thread. The queue pumps from Unity frames once a frame hook exists. If no hook can be installed, registration fails with an explicit error and does not run the callback on a worker thread. Errors inside `fn` print `MainThreadError: ...`.

### Example

~~~lua
main_thread(function()
  scene["Main Camera"].tag = "EditorOnly"
end)
~~~

**On failure** Check the callback, task id and main thread pump.

## set_tick_hook / has_tick_hook

~~~text
set_tick_hook(class_name, method_name, [assembly_name]) -> boolean
has_tick_hook() -> boolean
~~~

Installs a native hook on a zero-argument void method, for example a game `Update` or `FixedUpdate`. After it succeeds, tasks and the `main_thread` queue pump on the Unity main thread and the background worker stops pumping.

Only one tick hook can exist and it cannot be removed, so guard the call with `has_tick_hook()`. Possible errors: `tick hook is already installed`, `class 'X' not found`, `method 'Y' without arguments not found`, `method 'Y' must return void` and `failed to hook 'Y'`.

### Example

~~~lua
if not has_tick_hook() then
  local ok, err = pcall(set_tick_hook, "GorillaLocomotion.Player", "FixedUpdate", "Assembly-CSharp.dll")
  if not ok then print(err) end
end
~~~

**On failure** Check the callback, task id and main thread pump.

## Main thread status

~~~text
is_main_thread() -> boolean
main_thread_status() -> table
luabnm_capabilities() -> table
~~~

Check the thread and runtime before calling Unity. An unavailable pump can cause timeouts.

### Example

~~~lua
local state = main_thread_status()
print(is_main_thread(), state.ready) -- Example: true  true
print(state.tick_phase) -- Current Unity phase, if available
~~~

**On failure** Check the callback, task id and main thread pump.

)BNM";
    if (topic == "hooks" || topic == "hook_method" || topic == "unhook" || topic == "hook_inspect" || topic == "set_hook_callback" || topic == "hook_original" || topic == "hook_caller" || topic == "hook_get_ref" || topic == "hook_set_ref" || topic == "hook_signature" || topic == "mod_patch" || topic == "patch_context" || topic == "patch_lifecycle") return R"BNM(# Hooks

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/hook_method)

Use {{mod:patch}} when several Lua mods share a method. Use {{hook_method}} for a single callback that controls when to call the original. Check the overload first with {{hook_signature}}.

## hook_method

~~~text
hook_method(class_name, method_name, selector, callback, [assembly_name]) -> hook_id
~~~

The callback runs on the thread that called the method. Instance callbacks receive `self` first. Static callbacks receive only the declared arguments. When the runtime is busy, a callback recurses or the caller cannot attach to IL2CPP, the method runs normally.

Select by count, by a comma-separated signature or by nil for one overload. Prefer full names if two classes have the same short name. Parentheses are optional. `Vector3` prefers a by-value overload. `Vector3&` matches a by-reference parameter with any direction. A name without & can still match a unique by-reference overload if no exact match exists.

Use `in Vector3`, `out Vector3` or `ref Vector3` to require a specific direction. The metadata flags determine the direction. Missing or combined flags are reported as ref. Check `get_hook(id).parameters` if a selector fails. An ambiguous signature raises an error.

Lua errors and late results fall back to the original. If `hook_original` already ran successfully, its last result is used. An 8 ms cooperative deadline applies. Three consecutive failures or overruns disable the callback. Native faults and blocking Unity calls cannot be interrupted this way.

### Example

~~~lua
local id = hook_method("PlayerHealth", "TakeDamage", "float", function(self, amount)
  print(hook_caller())
  return hook_original(self, amount * 0.5)
end)

hook_method("GameManager", "GetPlayerName", 0, function(self)
  return "LuaPlayer"
end)

hook_method("CameraRig", "GetOffset", 0, function(self)
  return vec3(0, 2, -5)
end)
~~~

### Return values

For a void method, nil, true or the string "original" runs the original. False skips it. For other returns, nil or "original" requests the original. Supply the matching number, Boolean, string, reference or vector to replace a result. HOOK_NULL represents a null object or string. Use exact decimal strings for large 64-bit integers.

~~~lua
hook_method("Door", "Open", 0, function(self)
  return true
end)

hook_method("Door", "Close", 0, function(self)
  return false
end)

hook_method("Player", "GetSpeed", 0, function(self)
  return nil
end)

hook_method("Player", "GetName", 0, function(self)
  return HOOK_NULL
end)
~~~

### Limits

- At most 16 declared parameters. The ARM64 adapter has eight floating-point slots and reserves one integer slot for method metadata. Instance methods and Unity 2017 static methods have six integer slots for declared arguments. Newer static methods have seven. Each by-reference parameter uses one integer slot.
- A by-value Vector3 uses three floating-point slots. Two Vector3 values and a Vector2 fit. Three Vector3 values require stack passing and are rejected.
- Custom arguments require a classified layout up to 1024 bytes with no managed references. The raw value table has type, size and binary data. A by-value copy passed to hook_original does not overwrite the caller's indirect input.
- Custom results require a complete layout without padding, overlap, pointers or managed references. They use a raw table for a general layout up to eight bytes, one to four contiguous Single fields or one Double. Larger general returns, by-reference returns, open generics and unboxed value-type receivers are unsupported.
- Up to 256 slots. Floating-point and vector returns use the first 48. Disabling a slot leaves its forwarding code installed. The same method can reuse its slot. Different methods sharing a body are rejected.
- Host tests and an AArch64 emulator cover selected layouts with synthetic metadata. Actual IL2CPP calls and device performance remain unverified.

### Reference table

Declared type | Lua value | Notes
--- | --- | ---
Boolean | boolean | Pass true or false
Integer, enum | number or 64-bit decimal string | Enum uses underlying storage
Single, Double | number | Use finite values
String | string or nil | Null becomes nil
Object | reference or nil | Check is_valid before use
Vector2/3/4, Quaternion, Color | vector table | Quaternion uses four components
Classified raw struct | table | type, size and binary data must match. See the layout limits below
ref / out / in | address string | Borrowed for this call only. Use hook_get_ref and hook_set_ref by parameter number

**On failure** Check the target signature, installation state and hook id.

## unhook_method / unhook_all_methods

~~~text
unhook_method(hook_id) -> boolean
disable_method_hook(hook_id) -> boolean
unhook_all_methods() -> number
has_method_hook(hook_id) -> boolean
~~~

`unhook_method` disables the callback. The trampoline stays installed and forwards to the original method. `disable_method_hook` is an alias. `unhook_all_methods` disables every active callback and returns how many there were. `has_method_hook` says whether a hook id is still active. Stop, workspace restart and reset release registered callbacks.

### Example

~~~lua
local id = hook_method("Player", "Jump", 0, function(self)
  print("jump")
  return true
end)

after(10, function()
  print(unhook_method(id), has_method_hook(id))
  print(unhook_all_methods())
end)
~~~

**On failure** Check the target signature, installation state and hook id.

## hook_list / get_hook

~~~text
hook_list() -> table
get_hook(hook_id) -> table | nil
~~~

These functions inspect native hooks only. `hook_list()` shows id, name, signature, active, calls, skipped, lock_busy, recursion, inactive, thread_unavailable and timeouts. `get_hook(id)` also reports static status, argument count, return type and address. A retained forwarding slot can exist after removal. Each entry in `get_hook(id).parameters` contains `type`, `mode`, `typed_ref` and `fields`. The field list uses names from the current build. An empty field list with typed_ref true means you can read the entire value.

### Example

~~~lua
for _, h in ipairs(hook_list()) do
  print(h.id, h.name, h.active, h.calls) -- Callback ID, method, enabled flag and call count
end

local info = get_hook(id)
if info then print(info.return_type, hex(info.address)) end
~~~

**On failure** Check the target signature, installation state and hook id.

## set_hook_callback

~~~text
set_hook_callback(hook_id, fn) -> boolean
~~~

Swaps the callback without reinstalling the hook. It resets the call counter and reactivates the hook.

### Example

~~~lua
set_hook_callback(id, function(self, amount)
  return 0
end)
~~~

**On failure** Check the target signature, installation state and hook id.

## hook_original

~~~text
hook_original([...]) -> value
~~~

Only valid inside a hook callback. It calls the original method and returns its result. With no arguments it forwards the current arguments unchanged. Pass replacements for any prefix of the arguments to change them. Include self first when changing instance arguments. A vector edit must be passed back explicitly. Each explicit call can run the method again. For a before and after callback, edit inputs first, call hook_original once, then inspect the return value or outputs. Returning nil after that call preserves its result. If you skip the body and use typed references, assign every out parameter.

### Example

~~~lua
local id = hook_method("Training", "Move", "Vector3, Vector3", function(direction, offset)
    offset.y = offset.y + 1
    local result = hook_original(direction, offset)
    result.y = math.max(0, result.y)
    return result
end)
~~~

### Static method

The example assumes a static Move method returning Vector3. For an instance method include self in both the callback and the explicit call. With no arguments hook_original forwards self and every parameter unchanged.

**On failure** Check the target signature, installation state and hook id.

## hook_caller

~~~text
hook_caller() -> string
~~~

Only valid inside a hook callback. Describes who called the hooked method: a managed method, or a native module plus offset.

### Example

~~~lua
hook_method("Player", "Awake", 0, function(self)
  print(hook_caller())
  return true
end)
~~~

**On failure** Check the target signature, installation state and hook id.

## hook_get_ref

~~~text
hook_get_ref(index [, field]) -> value
~~~

Read a declared by-reference parameter during a main-thread hook. Number parameters from 1, excluding self. The callback still receives the old address strings. No address argument is needed here.

For a primitive, enum or Unity vector, pass the index alone. For a supported custom value pass its direct field name. `m_Point` also accepts `point`. Use the exact field names listed in `get_hook(id).parameters[index].fields` for other builds. Unity properties do not count as fields.

Read an out value after `hook_original()` succeeds or after assigning the complete value. For a Boolean query, check the result before using the hit. Tables returned by the reader are copies. Keep no addresses after the callback returns.

The downloadable example uses a sample instance signature from the host fixture. Change the class, method and signature to match your own application. Call `stop_probe()` to remove the callback.

[Download examples/hook_refs.lua](https://silenterased.github.io/BNMExplorer/examples/hook_refs.lua)

### Example

~~~lua
local signature = "int, object, in Vector3, ref float, out Vector3, out RaycastHit"
local id = hook_method("Training", "Probe", signature, function(self, layer, owner)
    if not is_main_thread() then return nil end
    local normal = hook_get_ref(3)
    if normal.y <= 0 then return nil end
    hook_set_ref(4, hook_get_ref(4) + 2)
    local found = hook_original()
    if found then
        local point = hook_get_ref(5)
        point.y = point.y + 1
        hook_set_ref(5, point)
        hook_set_ref(6, "point", point)
    end
    return found
end)

local parameters = get_hook(id).parameters
for index, param in ipairs(parameters) do
    print(index, param.mode, param.type, table.concat(param.fields, ", "))
end

function stop_probe()
    return unhook_method(id)
end
~~~

### Reference table

Parameter | Readable | Writable
--- | --- | ---
in | During the callback | Never
ref | Before and after the original | Before and after the original
out | After assignment or the original | Complete scalar or vector before the body, fields after the body
Object, string or pointer by reference | No typed access | No typed access

**On failure** Check the thread, direction, typed_ref and field list. If the build omits direction metadata, use & to select the overload and respect the original C# declaration.

## hook_set_ref

~~~text
hook_set_ref(index, value)
hook_set_ref(index, field, value)
~~~

Stage a change to a ref or out parameter on the Unity main thread. The index excludes self. Reads within the same callback see the staged value. The next hook_original call applies the pending edits before entering the body. Remaining edits apply when the callback completes successfully.

Errors, timeout, removal or a callback swap discard pending edits. A completed original call and the edits it already received cannot be rolled back. Do not mix typed edits with redirected addresses. Each phase allows 16 pending writes. Partly overlapping writes are rejected.

Use a Boolean, a finite number, an exact integer string for a large 64-bit value, or a complete vector table. Quaternion and Vector4 use x, y, z, w. Color uses r, g, b, a and defaults a to 1. Custom structs expose supported top-level fields. Managed references, nested field paths and whole custom outputs are excluded.

The example replaces a static Boolean method with one ref Vector3 and one out Vector3. A replacement must initialize every out value. For out RaycastHit, run the original first and edit individual fields.

### Example

~~~lua
local id = hook_method("Training", "TryMove", "ref Vector3, out Vector3", function()
    if not is_main_thread() then return nil end
    local velocity = hook_get_ref(1)
    velocity.y = 0
    hook_set_ref(1, velocity)
    hook_set_ref(2, {x=0, y=1, z=0})
    return true
end)
~~~

**On failure** Check the parameter number, type, range and vector width. An incomplete typed replacement falls back to the original method.

## hook_signature

~~~text
hook_signature(class_name, method_name, selector[, assembly_name]) -> info
~~~

Resolve a method before attaching a callback. This uses the signature checks from `hook_method`. It does not install a hook or consume a slot. The target and free slot checks still run at installation.

Use the complete parameter types when overloads share a name and parameter count. Include the parameter directions when the metadata exposes them. The optional fourth argument selects the assembly.

Check `info.signature`, `info.is_static`, `info.param_count`, `info.return_type` and `info.return_fields`. Each row in `info.parameters` has a type, mode, typed_ref flag and list of supported direct fields. The first declared parameter is always 1. The receiver has no index.

`info.active` is false if there is no active callback. A previously installed method can retain its id after removal. The revision changes when the callback changes. The example uses the Training fixture in tests/hooks.cpp.

### Example

~~~lua
local ok, info = pcall(hook_signature, "Training", "Move", "Vector3, Vector3")
if not ok then
    print(info)
    return
end
print(info.signature, info.return_type)
for i, p in ipairs(info.parameters) do
    print(i, p.mode, p.type, table.concat(p.fields, ", "))
end
~~~

**On failure** An ambiguous selector, unsupported layout or missing class raises a Lua error. Check the parameter list and assembly before registering the patch.

## mod:patch

~~~text
mod:patch(class_name, method_name, selector, options[, assembly_name]) -> handle
~~~

Register on the Unity main thread. A mod can attach once per resolved method. Several owners can share the same method in one Lua runtime. An existing standalone `hook_method` callback keeps ownership until you remove it.

Pass at least one callback. The dispatcher calls the original once unless a prefix skips it or a replacement succeeds. Calling `hook_original` inside a patch is an error. For manual forwarding use `hook_method` instead.

Higher numeric priority runs first. The default comes from the mod manifest or zero. `before` and `after` list mod IDs and take precedence over priority. Ties follow registration order. A cycle rejects the new registration.

The example uses a test method that adds one to its input. With input 1 the prefix passes 2, the original returns 3, the output mod doubles it to 6 and the input mod adds its saved 1. The final result is 7. Call `stop_speed_demo()` to remove both owners.

[Download examples/mod_patches.lua](https://silenterased.github.io/BNMExplorer/examples/mod_patches.lua)

### Example

~~~lua
local input = luabnm.mod({id="demo.input"})
local output = luabnm.mod({id="demo.output"})
local selector = "System.Int32"

output:patch("Training", "Speed", selector, {
    postfix = function(ctx)
        ctx.result = ctx.result * 2
    end
})

input:patch("Training", "Speed", selector, {
    before = {"demo.output"},
    prefix = function(ctx)
        ctx.state = ctx:get(1)
        ctx:set(1, ctx.state + 1)
    end,
    postfix = function(ctx)
        ctx.result = ctx.result + ctx.state
    end
})

function stop_speed_demo()
    input:unload()
    output:unload()
end
~~~

### Reference table

Callback | Order | Contract
--- | --- | ---
prefix(ctx) | Forward | Read and edit inputs. Use `ctx:skip(result)` to stop the remaining prefixes and replacements. Returning false also skips and needs a result for a non-void method.
replace(ctx) | After its own prefix | Return the replacement value. For a null return use `ctx:set_result(nil)`. A void replacement returns nothing.
postfix(ctx) | Reverse | Inspect the actual result or a replacement. Edit the result and writable references. A later owner can receive a postfix even if its prefix was skipped.
finalizer(ctx) | Reverse, after the postfixes | Read the result or `ctx.error` for this owner. Argument and result writes are blocked. A finalizer cannot suppress a native exception.

**On failure** A Lua error discards pending writes from that phase. Other owners continue. A failed owner misses its remaining phases except the finalizer. Three consecutive failed calls disable that owner. Earlier successful phases, external side effects and completed original calls cannot be undone.

## Patch arguments and results

~~~text
ctx:get(i[, field]), ctx:set(i[, field], value), ctx:get_result([field]), ctx:set_result([field], value), ctx:skip([result])
~~~

Use `ctx` only during the callback. Do not retain it, yield, store reference addresses or assume a Unity object remains alive. `ctx.state` belongs to one owner and one invocation. It starts as nil and can carry a value between phases. Check it before use if another owner can skip the original.

`ctx.instance` is the receiver or nil for a static method. `ctx.argc` excludes it. `ctx.owner`, `ctx.phase` and `ctx.signature` identify the current callback. Check `ctx.ran_original` and `ctx.skipped` in a postfix. `ctx.result` reads or sets the whole result.

Vector and struct reads give a copy. Write the copy back explicitly. `ctx:set` can edit a by-value argument only in a prefix. A managed object argument or result can be set to nil. Passing through an existing object does not require setting it again. A null reference and a destroyed Unity object are different cases. This layer does not validate object lifetime.

The test method below takes an integer, an object, an in vector, a ref distance and two outputs. Let the original fill the RaycastHit, then edit its distance. Check `hook_signature` for field names on your build.

### Example

~~~lua
local mod = luabnm.mod({id="demo.probe"})
local selector = "int, object, in Vector3, ref float, out Vector3, out RaycastHit"
mod:patch("Training", "Probe", selector, {
    prefix = function(ctx)
        if ctx:get(3).y > 0 then
            ctx:set(4, ctx:get(4) + 1)
        end
    end,
    postfix = function(ctx)
        if ctx.ran_original and ctx.result then
            ctx:set(6, "distance", ctx:get(4))
        end
    end,
    finalizer = function(ctx)
        if ctx.error then mod.log.error(ctx.error) end
    end
})
~~~

### Reference table

Mode | Read | Write
--- | --- | ---
value | `ctx:get(i)` or `ctx:get(i, field)` for a classified struct | Use a prefix. The same layout limits as `hook_method` apply.
in | Read through a supported typed reference | Read only when the metadata identifies an in parameter.
ref | Read the current value or a supported direct field | Stage before the call or change the output in a postfix.
out | Read after the original or a complete assignment | Skipping requires a full assignment for every out argument. For a field-only output such as RaycastHit, let the original run.
result | Use `ctx.result` or `ctx:get_result(field)` | Use `ctx:set_result(field, value)` on a classified result or assign the whole result. Void has no result.

**On failure** A wrong type, a missing field, a read before output initialization or an expired context raises a Lua error. Keep callbacks synchronous. The entire chain shares the existing hook deadline.

## Patch registration and cleanup

~~~text
mod:patch_all(specs), mod:unpatch_all(), luabnm.patches(), handle:active(), handle:enable([enabled]), handle:cancel()
~~~

Use a dense list of specs. Each entry supplies `class`, `method`, `selector`, optional `assembly` and the same options as `mod:patch`. Registration returns a list of handles. If one fails, the new handles from this batch are cancelled in reverse order. Older registrations remain active.

`handle.hook_id` identifies the shared slot. `handle:enable(false)` pauses only this owner. `handle:enable()` resets its failure counter and resumes it. `handle:cancel()` permanently removes this registration and returns false if it was already gone. `mod:unpatch_all()` returns the number of registrations removed from this owner.

Unloading a mod releases its patches before its cleanup callbacks. Removing the last owner deactivates the Lua callback. The native forwarding slot remains installed. A standalone callback installed later with `set_hook_callback` invalidates the old handles. A stale handle cannot remove the new callback.

Use `luabnm.patches()` for snapshots of owner, hook_id, signature, priority, enabled, calls, failures and last_error. A skipped prefix can still count as an invocation. Calls off the Unity main thread bypass mod patches and run normally.

This Lua API uses the existing BNMExplorer runtime. It does not load managed plug-ins, run IL transpilers or change the register limits in `hook_method`.

### Example

~~~lua
local mod = luabnm.mod({id="demo.batch"})
local handles = mod:patch_all({
    {class="Training", method="Speed", selector="int",
     replace=function(ctx) return ctx:get(1) + 2 end},
    {class="Training", method="Move", selector="Vector3, Vector3",
     prefix=function(ctx) ctx:set(2, {1, 2, 3}) end}
})
handles[1]:enable(false)
for _, patch in ipairs(luabnm.patches()) do
    print(patch.owner, patch.signature, patch.calls, patch.enabled)
end
mod:unpatch_all()
mod:unload()
~~~

)BNM";
    if (topic == "files" || topic == "http_request" || topic == "http_shortcuts" || topic == "http_async" || topic == "http_ssl" || topic == "json" || topic == "fs" || topic == "base64" || topic == "pack" || topic == "bit" || topic == "read_file") return R"BNM(# Network and data

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/http_request)

Use the workspace for local files. When loading remote data, check the HTTP result before decoding the body or replacing a saved file.

## http.request

~~~text
http.request(options) -> response
~~~

Blocking request. It blocks the calling thread for up to the timeout, and on the main thread that freezes the game. Use the async versions in anything that runs per frame.

A successful response is `{ok = true, status, body, headers`} with lowercased header names. A failed connection is `{ok = false, error, error_code`}. A default User-Agent of `LuaBNM` is always sent.

TLS certificate verification is disabled by default for HTTP and HTTPS requests. Call `http.set_ssl_verify(true)` to enable server certificate and hostname verification. A request can override the global setting with its `verify` field; use `http.set_ca_file(path)` to provide a PEM bundle when verification is enabled.

### Example

~~~lua
http.set_ssl_verify(true)

local response = http.request({
  url = "https://example.com/api/log",
  method = "POST",
  headers = { Authorization = "Bearer token" },
  body = json.encode({ name = "lua", hp = 100 }),
  content_type = "application/json",
  timeout = 5
})

if response.ok then
  print(response.status, response.body) -- HTTP status followed by the response body
else
  print(response.error, response.error_code) -- Failure message and transport code
end
~~~

### Reference table

Field | Type | Notes
--- | --- | ---
url | string | Required, http:// or https://
method | string | GET (default), POST, PUT, DELETE, PATCH, HEAD, OPTIONS
headers | table | Table of strings
body | string | Request body
content_type | string | Default application/octet-stream
timeout | number | Seconds, default 10
follow_redirects | boolean | Default true
verify | boolean | Per-request certificate check override
ca_file | string | Per-request PEM bundle

## http.get / http.post

~~~text
http.get(url, [headers], [timeout]) -> response
http.post(url, [body], [headers], [content_type]) -> response
~~~

Shortcuts over `http.request`. A string body in `http.post` defaults the content type to `application/json`.

### Example

~~~lua
http.set_ssl_verify(true)
local r = http.get("https://raw.githubusercontent.com/some/repo/main/sounds.txt")
if r.ok then print(#r.body) end

local r2 = http.post("http://example.com/api/log", json.encode({ name = "Lua", hp = 100 }))
if r2.ok then
  local data = json.decode(r2.body)
  print(data and data.name)
end
~~~

## http.get_async / post_async / request_async

~~~text
http.get_async(url, callback)
http.post_async(url, body, callback)
http.request_async(options, callback)
~~~

Async versions never block. They return `true` right away and `callback(response)` runs from the scheduler pump with the same response table. Errors before anything is sent (bad URL, https without OpenSSL) raise immediately. An error inside the callback prints `AsyncCallbackError: ...`.

### Example

~~~lua
http.get_async("http://example.com/big.json", function(r)
  if not r.ok then
    print("download failed", r.error)
    return
  end
  local data, err = json.decode(r.body)
  if not data then print("bad json", err) return end
  print("got", #r.body, "bytes")
end)
~~~

## http.set_ssl_verify / set_ca_file

~~~text
http.set_ssl_verify([enabled]) -> boolean
http.set_ca_file([path]) -> boolean
~~~

`set_ssl_verify` gets or sets the global certificate-verification default, which is disabled initially. Pass `true` to enable verification. `set_ca_file` points verification at a PEM bundle; relative paths resolve inside the workspace. Call it with no argument to clear.

### Example

~~~lua
http.set_ssl_verify(true)
http.set_ca_file("cacert.pem")
print(http.set_ssl_verify()) -- Current certificate verification setting
~~~

## json.encode / json.decode

~~~text
json.encode(value) -> string
json.decode(text) -> value, error
~~~

`encode` turns sequential numeric keys into arrays and string keys into objects. A nil value drops the key, functions and userdata raise an error, so avoid nil holes in arrays. `decode` makes arrays 1-based and turns null into nil. Bad input returns nil plus an error message. `json.stringify` and `json.parse` are aliases.

### Example

~~~lua
local text = json.encode({ name = "lua", scores = { 10, 20, 30 }, alive = true })
print(text) -- A JSON object. Key order can vary.

local data, err = json.decode(text)
if not data then
  print("bad json", err)
  return
end
print(data.name, data.scores[2]) -- lua  20
~~~

**On failure** If decoding fails, read the second return value before accessing fields. Use dense arrays or objects with string keys when encoding.

## fs.*

~~~text
fs.list([dir])   fs.read(path)   fs.write(path, data)   fs.exists(path)   fs.size(path)   fs.delete(path)   fs.mkdir(path)   fs.absolute(path)   fs.rename(from, to)
~~~

### Workspace paths

The workspace holds files of any type: .lua scripts, .png textures, .json data, raw .bin blobs. Paths are workspace-relative, separated with `/`, case sensitive and cannot contain `..`.

- `fs.list` returns an array of `{path, name, dir, lua, size`}.

- `fs.read` returns raw bytes up to 64 MiB or nil and an error. Paths reject embedded zero bytes.

- `fs.rename` moves a file or directory to an unused workspace path. It returns true or nil and an error.

- `fs.write` writes bytes and creates parent folders. Workspace supports multi-file upload, drag and drop and moving files by entering their destination path. The browser uploads in 512 KiB chunks. Use Download for large files. In-memory ZIP operations allow 4096 files and 64 MiB total.

- `fs.size` raises an error when the file is missing. fs.absolute resolves an existing workspace entry without following symlinks. Invalid paths fail. Keep the workspace separate from game files.

### Example

~~~lua
for _, entry in ipairs(fs.list()) do
  print(entry.path, entry.size) -- Workspace path and size in bytes
end

fs.mkdir("data")
fs.write("data/state.json", json.encode({ level = 3 }))

if fs.exists("data/state.json") then
  local state = json.decode(fs.read("data/state.json"))
  print(state.level, fs.size("data/state.json")) -- 3 followed by the file size in bytes
end

print(fs.absolute("data/state.json")) -- Full path to the saved file
if not fs.exists("data/archive.json") then
  assert(fs.rename("data/state.json", "data/archive.json"))
end
~~~

**On failure** Use a workspace-relative path with no link or parent segments. Use Download if a file is too large to open in memory.

## base64

~~~text
base64.encode(data) -> string
base64.decode(text) -> string
~~~

Standard base64. `decode` stops at padding and ignores invalid characters.

### Example

~~~lua
local encoded = base64.encode("hello")
print(encoded, base64.decode(encoded)) -- aGVsbG8=  hello
~~~

## string.pack / string.unpack

~~~text
string.pack(fmt, ...) -> string
string.unpack(fmt, data, [init]) -> value..., next_position
~~~

Lua 5.1 has no binary packing, so LuaBNM adds it. The same functions exist as `pack.pack` and `pack.unpack`. `unpack` returns every decoded value and then the next byte position, which you pass as `init` to continue reading.

Read a file, a network response or a memory block with `unpack`, and build binary data for `fs.write`, `memory.write_bytes` or `make_float_array` with `pack`.

### Example

~~~lua
local header = string.pack("<I4fH", 123, 60.0, 2)
local a, b, c, next_pos = string.unpack("<I4fH", header)
print(a, b, c, next_pos) -- 123  60  2  11

local floats = string.pack("<fff", 0.5, -1, 2.25)
local array = make_float_array(floats)
print(table.concat(to_table(array), " ")) -- 0.5 -1 2.25
~~~

### Reference table

Char | Size | Meaning
--- | --- | ---
< | endian | Little endian, the default
> | endian | Big endian
x | pad | One zero byte
b / B | 1 byte | Signed / unsigned
h / H | 2 bytes | Signed / unsigned
i / I | 4 bytes | Or i3, I5 style for 1 to 8 bytes
l / L | 8 bytes | Signed / unsigned
f | 4 bytes | Float
d | 8 bytes | Double
s | 4 + n bytes | 4-byte length, then the string bytes

**On failure** Check the byte order and field widths. Integer formats reject fractional and out-of-range values.

## bit

~~~text
bit.band(a, ...)  bit.bor(a, ...)  bit.bxor(a, ...)
bit.lshift(v, n)  bit.rshift(v, n)  bit.arshift(v, n)  bit.bnot(v)
~~~

Bitwise operations on 64-bit values. Results come back as doubles, so precision holds up to 2^53. `rshift` is logical, `arshift` is arithmetic.

### Example

~~~lua
local flags = bit.band(bit.bor(0x1, 0x4), 0xFF)
print(flags, bit.rshift(0x80, 3), bit.bxor(5, 3)) -- 5  16  6
~~~

## Read app data

~~~text
game_data_dir() -> string
list_dir([path]) -> table
file_exists(path) -> boolean
read_file(path, [max_bytes]) -> string
~~~

Paths are relative to the game data root or absolute under an allowed app root. Entries have name, dir and size. read_file returns binary data. Invalid paths or denied reads can raise errors.

### Example

~~~lua
print(game_data_dir()) -- Root used for relative game files
for _,entry in ipairs(list_dir()) do
  if not entry.dir and file_exists(entry.name) then
    print(entry.name, #read_file(entry.name,64)) -- File name and number of bytes read
    break
  end
end
~~~

)BNM";
    if (topic == "memory" || topic == "mem_read" || topic == "mem_write" || topic == "mem_nop" || topic == "mem_patch") return R"BNM(# Memory

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/mem_read)

Read the declared field type first. An address belongs to the current process and can become stale when an object is released.

## memory.read*

~~~text
memory.read8/16/32/64(addr) -> number | nil
memory.read_float(addr)   memory.read_double(addr)
memory.read_bytes(addr, length)   memory.read_string(addr, [max])
memory.read_floats(addr, count)
~~~

Raw reads by address. Reads probe the memory first and return nil when it is unreadable. Integer reads are signed. 64-bit values pass through doubles, so precision stops at 2^53.

`read_bytes` returns up to 65536 bytes as a Lua string. `read_string` reads a C string up to a zero byte, default max 256. `read_floats` returns `{v1, v2, ...`} for up to 1000000 values.

### Example

~~~lua
local hp = memory.read32(0x7ABC1230)
local name = memory.read_string(0x7ABC1240, 64)
local raw = memory.read_bytes(0x7ABC1250, 12)
local x, y, z = string.unpack("<fff", raw)
local samples = memory.read_floats(array.addr + 0x20, 48000)
print(hp, name, x, y, z, samples and #samples)
~~~

**On failure** Check range and permissions. Use ptr for large addresses.

## memory.write*

~~~text
memory.write8/16/32/64(addr, value)
memory.write_float(addr, v)   memory.write_double(addr, v)
memory.write_bytes(addr, data)   memory.write_floats(addr, values) -> number
~~~

Raw writes. Writes do not probe the address, so a bad address crashes the game. `write_bytes` takes up to 65536 bytes. `write_floats` takes a table of numbers or a binary string whose length is a multiple of 4. It is one memcpy, so 40000 floats take microseconds.

### Example

~~~lua
memory.write_float(0x7ABC1234, 99.5)
memory.write_floats(0x7ABC1234, { 0.5, 1, -1, 0.25 })
memory.write_bytes(0x7ABC1250, string.pack("<fff", 1, 2, 3))
~~~

**On failure** Check range and permissions. Use ptr for large addresses.

## memory.nop

~~~text
memory.nop(addr, length) -> boolean
~~~

Fills whole instructions with ARM64 NOPs, 1 to 1024 bytes. It shares the writer used by `memory.patch`, but it does not remember the original bytes. Use `memory.patch(addr, "nop")` when you need to undo it. The length is a multiple of 4.

### Example

~~~lua
local ok = memory.nop(0x7ABC2000, 8)
print(ok)
~~~

**On failure** Check range and permissions. Use ptr for large addresses.

## memory.patch

~~~text
memory.patch(addr, bytes) -> original bytes
memory.restore([addr | "all"]) -> number restored
memory.patches() -> { {address, original, patched}, ... }
~~~

Writes instruction or data bytes into code memory and remembers the old bytes, so the change can be undone. It makes the page writable, writes, restores the page protection and clears the instruction cache.

`bytes` can be hex text such as `"1F 20 03 D5"` or `"1F2003D5"`, a table of numbers from 0 to 255, or one of the words `nop`, `ret`, `true` and `false`. Hex is written in memory order, so no byte swapping is needed. `true` returns 1 and `false` returns 0 from an ARM64 method. Up to 4096 bytes.

Patching the same address again keeps the first original. A patch that overlaps a different one raises an error. `memory.restore` with no argument or `"all"` undoes every patch. It returns how many were restored.

Use an address from the Native tab: the Address column, or the RVA added to the `libil2cpp.so` base. ARM64 instructions are 4 bytes, little endian. `MOV W0, #1` is `20 00 80 52` and `RET` is `C0 03 5F D6`.

### Example

~~~lua
local address = "0x7D8AC30DB0"
local original = memory.patch(address, "1F 20 03 D5") -- NOP
print(#original, #memory.patches())
memory.patch(address, "true")
memory.restore(address)
memory.restore("all")
~~~

**On failure** memory.patch: address is not readable. Check the address in Native. overlaps a patch: restore it first. range is not inside one readable mapping: the range crosses two mappings. A bad address can still crash the game when the patched code runs.

)BNM";
    if (topic == "reflection" || topic == "find_search" || topic == "list_assemblies" || topic == "ref_list" || topic == "enums") return R"BNM(# Reflection

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/find_search)

Start with the loaded assemblies. Narrow the results by namespace, then compare the parameter lists of methods with the same name.

## find_classes / find_methods / find_fields

~~~text
find_classes(text, [path, limit]) -> table, truncated
find_methods(text, [path, limit])   find_fields(...)   find_properties(...)   find_members(...)
~~~

Search across every loaded assembly. `path` filters as `assembly/namespace/class`, each part a partial case-insensitive match. `limit` defaults to 200 with a maximum of 5000. The search text may be `Class::member` or `Class.member` to scope by class. The second return value is true when the list hit the limit.

`find_classes` returns class references. The other functions return hits with `kind, name, type, params, class, namespace, assembly, static, address`. Pass a table with cursor and scan_budget to continue a large query. A page can be empty before a match.

### Example

~~~lua
local classes = find_classes("Player")
print(#classes) -- Number of matching classes

for _, m in ipairs(find_methods("Damage", "assembly-csharp")) do
  print(m.class .. "." .. m.name .. "(" .. m.params .. ") : " .. m.type .. " @ " .. hex(m.address))
end

local hits, truncated = find_fields("health::", nil, 50)
print(#hits, truncated)
~~~

**On failure** Check spelling, assembly and stripped metadata.

## list_assemblies / list_classes / dump_class

~~~text
list_assemblies() -> table
list_classes([path, limit]) -> table
dump_class(name) -> string
~~~

`list_assemblies` returns the loaded assembly names. `list_classes` returns classes under a path filter, default limit 2000. `dump_class` returns one class as C#-shaped text, with fields, properties and method signatures.

### Example

~~~lua
for _, name in ipairs(list_assemblies()) do print(name) end
print(#list_classes("assembly-csharp")) -- Class count for this assembly
print(dump_class("UnityEngine.GameObject"))
~~~

**On failure** Check spelling, assembly and stripped metadata.

## ref:list_methods / list_fields / list_members

~~~text
ref:list_methods([filter, inherited])   ref:list_fields(...)   ref:list_properties(...)   ref:list_members(...)
ref:list_parents()   ref:list_interfaces()   ref:list_nested()   ref:class_info()   ref:dump()
~~~

Per-class reflection on any reference. `filter` is a case-insensitive substring and `inherited` includes parent classes. `list_properties` hits carry `getter` and `setter` booleans. For a struct, offset counts bytes from the payload, boxed_offset includes the object header and size is the field width. A class reference alone has no live instance address.

### Example

~~~lua
local health = find_class("PlayerHealth")
for _, m in ipairs(health:list_methods("damage", true)) do
  print(m.class, m.name, m.params)
end
for _, p in ipairs(health:list_properties()) do
  print(p.name, p.getter, p.setter) -- Property name and its available accessors
end
print(health:class_info())
print(health:dump())
~~~

**On failure** Check spelling, assembly and stripped metadata.

## enum_values / enum_name

~~~text
enum_values(class) -> table
enum_name(class, value) -> string | nil
~~~

`enum_values` returns `{Name = value`} for every constant. `enum_name` turns a number back into the constant name.

### Example

~~~lua
local platform = enum_values("UnityEngine.RuntimePlatform")
print(platform.Android, enum_name("UnityEngine.RuntimePlatform", 13)) -- 13  Android
~~~

**On failure** Check spelling, assembly and stripped metadata.

)BNM";
    if (topic == "arrays" || topic == "to_table" || topic == "make_array" || topic == "make_byte_array" || topic == "array_set") return R"BNM(# Arrays and lists

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/to_table)

A managed array starts at zero. The copy returned by to_table starts at one. Use the examples to check which collection you have.

## to_table

~~~text
to_table(object) -> table | nil
~~~

Managed arrays and lists start at index `0`. A Lua table starts at `1`. The example reads the same byte from both.

`pairs` and `ipairs` start at zero on managed collections. `to_table` copies up to 65536 entries. A null element becomes `nil`, so keep the original length if the copy has gaps.

### Example

~~~lua
local a = make_array("System.Byte", {7, 9})
print(a[0], #a, to_table(a)[1]) -- 7  2  7
for i,v in ipairs(a) do print(i,v) end
~~~

**On failure** Use a managed array or List<T>. The copy limit is 65536 entries. Read larger collections by index.

## make_array

~~~text
make_array(element_class, [lua_table]) -> reference
~~~

Creates a real IL2CPP array. Floats keep their fraction, strings become managed strings, references copy the pointer, structs copy from a boxed struct or a raw address and nil zeroes the slot. Omit the table for an empty array.

### Example

~~~lua
local arr = make_array("System.Single", { 0.5, 1, -1, 0.25 })
print(table.concat(to_table(arr), " ")) -- 0.5 1 -1 0.25

local names = make_array("System.String", { "a", "b", "c" })
~~~

**On failure** If a value fails conversion, compare its Lua type with the declared element type. For structs, check each field name.

## make_byte_array / make_float_array

~~~text
make_byte_array(data) -> reference
make_float_array(values) -> reference
~~~

`make_byte_array` builds a `byte[]` from a Lua string (binary safe) or a table of numbers. `make_float_array` builds a `float[]` from a table of numbers or a binary string of little-endian 4-byte floats.

### Example

~~~lua
local bytes = make_byte_array(fs.read("icon.png"))
local floats = make_float_array({ 0, 0.5, 1 })
print(#to_table(floats)) -- 3
~~~

**On failure** Check the element type, length and bounds. Invalid array metadata or a mismatched write can fail.

## array_set / array_set_floats / array_to_string

~~~text
array_set(arr, table, [offset]) -> number
array_set_floats(arr, values, [offset]) -> number
array_to_string(arr) -> string
~~~

`array_set` writes a table into an existing array and returns how many values it wrote. `array_set_floats` is the fast float refill. `array_to_string` returns the raw little-endian bytes of a numeric or bool array, which is handy for `fs.write` and `memory.write_floats`.

### Example

~~~lua
local arr = make_array("System.Single", { 0, 0, 0, 0 })
print(array_set_floats(arr, { 1, 2 }, 1)) -- 2 elements written, starting at index 1

fs.write("sine.bin", array_to_string(arr))
local copy = make_float_array(fs.read("sine.bin"))
~~~

**On failure** Check the zero-based start index. The start plus the number of items must fit in the destination array.

)BNM";
    if (topic == "xr" || topic == "xr_available" || topic == "xr_read_hand" || topic == "xr_features" || topic == "xr_haptics") return R"BNM(# XR input

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/xr_available)

Check that a controller is connected before reading its buttons. A released trigger and a missing device can both look like zero.

## xr.is_available

~~~text
xr.is_available() -> boolean
~~~

Reads `UnityEngine.XR.InputDevices`, so the game needs to run Unity XR. A missing device gives false, 0 or `vec2(0, 0)` instead of an error.

### Example

~~~lua
if not xr.is_available() then
  print("no xr devices")
end
~~~

**On failure** Check xr.is_available() and controller side.

## xr.read_hand

~~~text
xr.read_hand(side [, secondary]) -> primary, secondary, trigger, grip
~~~

Reads two buttons and two analog values with one device lookup. Pass `"left"` or `"right"`. The first two results are booleans. Trigger and grip are numbers. If you already sampled the secondary button this tick, pass that boolean to skip reading it again. The call keeps analog values independent of any UI input threshold.

### Example

~~~lua
local primary, secondary, trigger, grip = xr.read_hand("left")
print(primary, secondary, trigger, grip) -- Example: false  true  0.25  0.8
~~~

**On failure** An invalid side raises an argument error. A missing device returns false, false, 0, 0. Unavailable features default to false or 0.

## xr.get_bool_feature / get_float_feature / get_vector2_feature

~~~text
xr.get_bool_feature(name, side) -> boolean
xr.get_float_feature(name, side) -> number
xr.get_vector2_feature(name, side) -> vector
~~~

`side` is `"left"` or `"right"` (only the first letter matters). Feature names ignore case, underscores and spaces, so `grip_button`, `GripButton` and `"grip button"` are the same. An unknown feature raises an error. On Quest-style controllers `primary_button` is A or X and `secondary_button` is B or Y.

### Example

~~~lua
every(0.05, function()
  local grip = xr.get_float_feature("grip", "right")
  local stick = xr.get_vector2_feature("primary_2d_axis", "left")
  if xr.get_bool_feature("primary_button", "right") then
    print("A pressed", grip, stick.x, stick.y) -- Example: A pressed  0.8  -0.5  0
  end
end)
~~~

### Reference table

Kind |  | Names
--- | --- | ---
Bool |  | primary_button, primary_touch, secondary_button, secondary_touch, grip_button, trigger_button, menu_button, primary_2d_axis_click, primary_2d_axis_touch, secondary_2d_axis_click, secondary_2d_axis_touch
Float |  | trigger, grip
Vector2 |  | primary_2d_axis, secondary_2d_axis

**On failure** Check xr.is_available() and controller side.

## xr.send_haptic_impulse

~~~text
xr.send_haptic_impulse(side, amplitude, duration) -> boolean
~~~

Sends a haptic impulse on channel 0. Amplitude runs from 0 to 1, duration is in seconds. It returns whether the device accepted it.

### Example

~~~lua
if xr.get_bool_feature("grip_button", "left") then
  xr.send_haptic_impulse("left", 0.5, 0.1)
end
~~~

**On failure** Check xr.is_available() and controller side.

)BNM";
    if (topic == "audio" || topic == "audio_formats" || topic == "audio_load" || topic == "audio_play" || topic == "audio_mic") return R"BNM(# Audio

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/audio_formats)

Decode a short local clip first. Check the sample rate and channel count before creating a Unity AudioClip.

## audio.formats / audio.decode

~~~text
audio.formats() -> table
audio.decode(path_or_bytes) -> table | nil, error
~~~

The mod decodes wav, ogg and mp3 natively. Every audio function takes a workspace path or the raw bytes of the whole file. Decoded output caps at 32 million samples.

`audio.decode` returns `{data, rate, channels, frames`}. `data` is a binary Lua string of interleaved little-endian float32 samples.

### Example

~~~lua
print(table.concat(audio.formats(), " ")) -- Supported audio format names

local decoded, err = audio.decode("Custom_Sounds/test.wav")
if decoded then
  print(decoded.rate, decoded.channels, decoded.frames) -- Example: 48000  2  96000 for two seconds of stereo audio
else
  print(err)
end
~~~

**On failure** If decode returns nil, log its second return value. Check the file path and verify that the bytes contain a supported audio format.

## audio.load

~~~text
audio.load(path_or_bytes, [name]) -> clip | nil, error
~~~

Creates a real `UnityEngine.AudioClip` filled with the decoded samples. It posts to the main thread and waits up to 10 seconds. During a startup freeze it errors with a timeout message, so run it after `on_game_start` or from the console.

### Example

~~~lua
local clip, err = audio.load("Custom_Sounds/test.wav", "test")
if not clip then print("load failed", err) end
~~~

**On failure** Check the codec and the returned error before using a clip.

## audio.play / audio.stop

~~~text
audio.play(clip, [options]) -> handle | nil, error
audio.stop(handle) -> boolean, error
~~~

Plays a clip on a new AudioSource. The handle is `{clip, src, go`}.

### Example

~~~lua
on_game_start(function()
  local clip, load_error = audio.load("Custom_Sounds/test.wav")
  if not clip then print("load failed", load_error) return end
  local handle, play_error = audio.play(clip, { volume = 1, loop = false, spatial_blend = 0 })
  if not handle then print("play failed", play_error) return end
  after(5, function()
    local stopped, stop_error = audio.stop(handle)
    if not stopped then print("stop failed", stop_error) end
  end)
end)
~~~

### Reference table

Option | Type | Notes
--- | --- | ---
volume | number | Default 1
loop | boolean | Default false
spatial_blend | number | Default 0, which is 2D
parent | reference | GameObject to attach the source to

**On failure** Check the clip first. If play returns nil, log the second return value before scheduling a stop.

## audio.route_to_mic / restore_mic

~~~text
audio.route_to_mic(clip, [loop]) -> boolean, error
audio.restore_mic() -> boolean, error
~~~

Plays the clip into the game voice recorder. This works on Gorilla Tag-style builds that have `GorillaTagger.Instance.myRecorder`. Other games get an error message instead of a crash.

### Example

~~~lua
local clip = audio.load("Custom_Sounds/horn.wav")
local ok, err = audio.route_to_mic(clip, false)
if not ok then print(err) end

after(4, function() audio.restore_mic() end)
~~~

**On failure** Check the codec and the returned error before using a clip.

)BNM";
    if (topic == "utilities" || topic == "dev_info" || topic == "dev_flags" || topic == "dev_guard" || topic == "dev_misc" || topic == "timescale" || topic == "prelude" || topic == "create_primitive") return R"BNM(# Dev and utilities

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/dev_info)

Use dev.info to check scheduled work and thread state. Read the log path before reproducing an intermittent error.

## dev.info

~~~text
dev.info() -> table
~~~

Returns `{tasks, main_tasks, debug_pcall, guard_calls, tick_hook, main_pumping, worker, on_main_thread`}. `on_main_thread` is the cheapest way to check which thread you are on.

### Example

~~~lua
local info = dev.info()
print(info.tasks, info.tick_hook, info.main_pumping, info.on_main_thread) -- Task count and three runtime flags
~~~

**On failure** Check runtime state and argument types.

## dev.debug_pcall / main_tasks / guard_calls

~~~text
dev.debug_pcall([on]) -> boolean
dev.main_tasks([on]) -> boolean
dev.guard_calls([on]) -> boolean
~~~

Each one gets or sets a flag. `debug_pcall` logs protected-call failures. `main_tasks` schedules tasks on the Unity main thread when the dispatcher is available. `guard_calls` is a compatibility flag (off by default); changing it does not install native crash recovery.

### Example

~~~lua
dev.debug_pcall(true)
dev.main_tasks(true)
print(dev.guard_calls()) -- Current guard setting
~~~

**On failure** Check runtime state and argument types.

## dev.guard

~~~text
dev.guard(fn, ...) -> ok, result_or_error
~~~

Runs `fn` in a protected Lua coroutine without allowing yields. Ordinary Lua errors return `false` and an error. This does not catch native faults and does not make an invalid IL2CPP call safe. Execution stops on the caller’s deadline.

### Example

~~~lua
local ok, result = dev.guard(function()
  error("fixture error")
end)
if not ok then print("Lua error", result) end
~~~

**On failure** Read the second return value when the first is false. A Lua guard cannot recover a crashed native process.

## dev.self_test / log_path / log_clear

~~~text
dev.self_test() -> table
dev.log_path() -> string
dev.log_clear()
~~~

`self_test` runs array and float integrity checks against the real IL2CPP heap. `log_path` returns the device log file path and `log_clear` empties it.

### Example

~~~lua
print(dev.log_path()) -- Absolute path of the current log
dev.log_clear()
local report = dev.self_test()
print(json.encode(report)) -- Self-test results as JSON
~~~

**On failure** Check runtime state and argument types.

## set_timescale / get_timescale

~~~text
set_timescale(value)
get_timescale() -> number
~~~

Reads and writes `Time.timeScale`.

### Example

~~~lua
set_timescale(0.5)
print(get_timescale()) -- 1 at normal game speed
~~~

**On failure** Check runtime state and argument types.

## Prelude globals

~~~text
game_object   unity_object   time   shader   quaternion   mathf   physics   force_mode   primitive_type
~~~

Defined before every script. `game_object` is `UnityEngine.GameObject`, `unity_object` is `UnityEngine.Object`, `time` is `UnityEngine.Time`, `shader` is `UnityEngine.Shader`, and `quaternion`, `mathf` and `physics` are the matching UnityEngine classes.

### Example

~~~lua
print(time.frameCount, time.deltaTime) -- Example: 120  0.0167
local object = game_object.Find("Player")
body:AddForce(vec3(0, 5, 0), force_mode.impulse)
~~~

### Reference table

Name | Type | Values
--- | --- | ---
force_mode | table | force = 0, impulse = 1, velocity_change = 2, acceleration = 5
primitive_type | table | sphere = 0, capsule = 1, cylinder = 2, cube = 3, plane = 4, quad = 5

**On failure** Check runtime state and argument types.

## create_primitive / find_shader

~~~text
create_primitive(kind, [color], [shader_name]) -> reference
find_shader([name]) -> reference | nil
~~~

`create_primitive` calls `GameObject.CreatePrimitive` and applies a shader and color. `find_shader` with a name calls `shader.Find(name)`. Without a name it tries `Standard`, `GorillaTag/UberShader`, `Universal Render Pipeline/Lit` and `Unlit/Color` and returns the first hit.

### Example

~~~lua
local cube = create_primitive(primitive_type.cube, color(1, 0, 0, 1), "Unlit/Color")
cube.transform.position = vec3(0, 2, 0)
cube:destroy(5.0)

print(find_shader()) -- First available shader from the lookup
~~~

**On failure** Check runtime state and argument types.

)BNM";
    if (topic == "signal" || topic == "signal_overview" || topic == "signal_cameras" || topic == "signal_lifecycle" || topic == "signal_render_texture_encoder" || topic == "signal_push" || topic == "signal_input" || topic == "signal_http" || topic == "native_camera" || topic == "readback_state") return R"BNM(# Signal

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/signal_overview)

Select an enabled camera and check its status. If frames stop arriving, compare the encoder state with the last frame ID.

## Signal overview

~~~text
signal.*
~~~

Signal displays the encoded camera stream in the explorer page and forwards keyboard and mouse input to Lua callbacks.

The H.265 examples use one capture workflow: Lua creates a Camera and RenderTexture, calls Camera.Render() on the configured Unity main-thread tick, and sends the RenderTexture to the MediaCodec encoder.

`signal_stream_ws_h265.lua` mirrors the selected game camera. `freecamera_h265.lua` uses the same encoder sequence with a detached free camera. `freecamera.lua` remains the legacy Lua JPEG example. Run only one capture script at a time.

### Example

~~~lua
local cameras = signal.cameras()
for _, camera in ipairs(cameras) do
  print(camera.id, camera.name, camera.enabled, camera.is_main) -- Camera ID, name, enabled state and main-camera flag
end
~~~

## signal.cameras / refresh_cameras / camera_diagnostics

~~~text
signal.cameras([include_inactive]) -> table
signal.refresh_cameras([include_inactive]) -> table
signal.camera_diagnostics() -> table
~~~

`cameras` lists cameras with `id, name, enabled, active, depth, target_width, target_height, is_main`. `refresh_cameras` forces a rescan and returns the same table. `camera_diagnostics` returns scan counters, which helps when the list comes back empty.

### Example

~~~lua
local cameras = signal.refresh_cameras(true)
if #cameras == 0 then
  print(json.encode(signal.camera_diagnostics())) -- Camera diagnostics as JSON
end
~~~

## Signal encoder lifecycle

~~~text
signal.set_codec(name)
signal.stop_camera() -> true
signal.camera_status() -> table
~~~

Selects H.264 or H.265 for the next RenderTexture encoder start. `stop_camera` stops the active encoder. `camera_status` reports the encoder state, selected codec, input mode, submitted and dropped frames, and the last error. These calls should run on the Unity main thread.

### Example

~~~lua
signal.set_codec("h265")
local status = signal.camera_status()
print(status.codec, status.encoder_ready, status.encoder_state, status.error) -- Codec, readiness, encoder state and last error
~~~

**On failure** An encoder can take several frames to start. Inspect encoder_state and error if encoder_ready stays false.

## signal.start_render_texture_encoder / push_rgba

~~~text
signal.start_render_texture_encoder(render_texture, [width], [height], [fps], [bitrate]) -> "texture" | "async_buffer" | "buffer"
signal.push_rgba(data, width, height) -> boolean
~~~

Uses a Lua-created RenderTexture as the MediaCodec source. GLES3 returns `texture` and sends the texture to the encoder surface. Other graphics APIs return `buffer`; read raw RGBA from the Texture2D and call `signal.push_rgba`. Pass a binary string with exactly width × height × 4 bytes or a live UnityEngine.Color32[] from GetPixels32 on the main thread. Select H.265 first with `signal.set_codec("h265")`. Both H.265 examples use this path without JPEG encoding.

### Example

~~~lua
signal.set_codec("h265")
local render_texture = find_class("UnityEngine.RenderTexture"):new(640, 360, 24)
render_texture:Create()
local mode = signal.start_render_texture_encoder(render_texture, 640, 360, 30, 4000000)
print(mode) -- Selected encoder input mode
~~~

## signal.push_frame

~~~text
signal.push_frame(data, [content_type]) -> frame_id
~~~

Submits one finished JPEG or PNG frame, from 1 byte to 8 MiB. Only the newest frame is kept, old frames are replaced. Send frames with this call and never with one HTTP request per frame.

### Example

~~~lua
local jpeg = fs.read("frame.jpg")
local id = signal.push_frame(jpeg, "image/jpeg")
print(id) -- ID of the submitted frame
~~~

## signal.keyboard / mouse_move / mouse_down / mouse_up / mouse_wheel

~~~text
signal.keyboard(function(key, state, event) end)
signal.mouse_move(function(dx, dy, event) end)
signal.mouse_down(function(button, event) end)
signal.mouse_up(function(button, event) end)
signal.mouse_wheel(function(dx, dy, event) end)
~~~

Event-driven input. Each function registers one callback, and passing `nil` removes it. Callbacks run on the Unity main thread, so keep them short. There is no polling API.

`key` is a value such as `W`, `Space`, `Shift` or `ArrowUp`, and `state` is `"down"` or `"up"`. `event.code` is the physical code such as `KeyW`. Holding a key sends one down and one up, not repeats. `button` is 0 for left, 1 for middle and 2 for right.

Event fields are `type, key, code, button, x, y, dx, dy, sequence, timestamp`. Pointer `x` and `y` are normalized to 0-1, and pointer lock reports 0.5 for both. In the Signal tab, click the picture to lock the pointer and press Escape to release it.

### Example

~~~lua
local held = {}

signal.keyboard(function(key, state, event)
  held[event.code or key] = state == "down" or nil
end)

signal.mouse_move(function(dx, dy)
  print("look", dx, dy) -- Example: look  3  -1
end)

signal.mouse_down(function(button, event)
  print("button", button, event.x, event.y) -- Example: button  0  320  180
end)

signal.keyboard(nil)
~~~

## Signal HTTP and WebSocket

~~~text
/api/signal/*
~~~

All routes live on the explorer port, 4192. The WebSocket listens on the explorer port plus one, 4193. The first WebSocket client is the controller and the others are view-only, up to 8 clients. For USB forwarding, forward both ports.

Check `GET /api/signal/status` twice while the camera is running. If the frame ID does not advance, inspect the encoder on the device before reconnecting the viewer.

### Example

~~~lua
local state = signal.camera_status()
print(state.codec, state.encoder_ready) -- Example: h265  true
~~~

### Reference table

Route | Method | Purpose
--- | --- | ---
GET /api/signal/status | GET | Latest frame id, size, age and queued input count
GET /api/signal/stream | GET | H.264/H.265 packets in the chunked SGN1 stream; the active codec is included in each packet header
GET /api/signal/video?after=ID | GET | One H.264/H.265 packet, 204 when none; response headers include codec, dimensions, PTS and keyframe state
POST /api/signal/frame | POST | Upload one JPEG or PNG, up to 8 MiB
GET /api/signal/frame?after=ID | GET | Newest custom frame, waits up to 900 ms, 204 when none
POST /api/signal/input | POST | JSON {"events":[{"type":"key_down","key":"W","code":"KeyW"}]}, up to 128 events
ws://DEVICE_IP:4193/api/signal/ws | WS | Binary image frames out, JSON input in

## Follow a camera

~~~text
signal.select_camera(camera_or_id) -> camera
signal.selected_camera() -> camera or nil
signal.start_camera([width,height,fps,bitrate,settings]) -> boolean
signal.camera_status() -> table
signal.set_view_rotation(yaw,pitch) -> boolean
signal.set_view_transform(x,y,z,yaw,pitch) -> boolean
signal.reset_view() -> boolean
signal.request_render_texture_readback(texture) -> boolean
~~~

Use the Unity main thread and select a live camera before starting capture. Signal follows the selected camera by rendering a separate camera to a RenderTexture. View controls require an active capture.

The default uses the v6.0 interval scheduler and, on OpenGL ES, v6.0-style texture sampling. The requested FPS is a target, not a measured game or stream frame rate. There is no adaptive startup wait or automatic bandwidth downshift by default. Start at 640×360 and 24 or 30 FPS.

Pass `settings = {protect_game = true`} to opt in to adaptive capture, or `settings = {protect_game = false`} for fixed-deadline profiling. These modes keep the newer pacing and texture publication path. Set `lightweight_camera = true` to disable HDR, MSAA, and extra depth textures on the capture camera only. Visual output may differ.

### Example

~~~lua
assert(is_main_thread())
local camera = find_class("UnityEngine.Camera").main
assert(camera and is_valid(camera), "No main camera")
signal.set_codec("h265")
signal.select_camera(camera)
signal.start_camera(640,360,24,2000000)
~~~

## GPU readback lifetime

~~~text
signal.encoder_running() -> boolean
signal.readback_pending() -> boolean
signal.retire_texture(render_texture) -> boolean
~~~

Check for a pending readback before rendering another frame. In custom capture cleanup, stop the encoder and detach the texture first. A true return from retire_texture transfers destruction of the pending texture to Signal. If false, the caller still owns it.

### Example

~~~lua
print(signal.readback_pending()) -- true while the previous frame is still being read
~~~

)BNM";
    if (topic == "web" || topic == "web_signal") return R"BNM(# Web server

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/web)

Start with a local page. Use the URL returned by web.start, including its token. Add the video canvas only when the page needs it.

## Host a page on your network

~~~text
web.start([port, html, bind, signal_video]) -> url
web.asset(path, bytes, mime)
web.url() -> url or nil
web.poll() -> string or nil
web.publish(text)
web.stop()
~~~

### Start a page

Serve a full HTML document or a fragment without a camera. The default is port 4194, bind address `0.0.0.0`, video disabled. Open the full printed URL from another device on the same permitted network. If the reported IP belongs to another interface, replace just the host with the phone's Wi-Fi IPv4 address. The bind address is not the browser address.

### Limit access

The server uses unencrypted HTTP. Anyone with the random URL can access the page and its controls. Use only a trusted network. Bind to `127.0.0.1` for local use. True and false also select all interfaces and loopback respectively. One server per Lua runtime. Stop, Reset, workspace restart or process exit closes it.

### Serve files

Use relative paths like `style.css`. Only explicitly published assets are served, never the workspace directory. For example, use `web.asset("icon.png", assert(fs.read("icon.png")), "image/png")` after start. Files stay in memory until replaced or stopped. Browser scripts, styles and images may use the same origin. External resources are restricted.

### Send events

The injected browser helper `web.send(value)` posts a string or JSON. Lua receives strings with `web.poll()`. Only process known actions. `web.onstate` receives the latest published text when it changes. Events are FIFO, up to 128 messages of 16 KiB each. State is limited to 256 KiB. The downloadable counter example works without Unity camera access.

### Open the page

The full token URL accepts requests with or without the trailing slash. The short form redirects to the canonical URL.

[Download examples/web_lan.lua](https://silenterased.github.io/BNMExplorer/examples/web_lan.lua)

### Example

~~~lua
local url = web.start(4194, [[
<h1>Hello from LuaBNM</h1>
<button onclick="web.send('ping')">Ping</button>
<output id="reply"></output>
<script>web.onstate=t=>document.getElementById('reply').textContent=t</script>
]], "0.0.0.0")
print(url) -- Open the full URL, including its token
every(0.1,function()
    if web.poll()=="ping" then web.publish("Pong "..get_time()) end
end)
~~~

## Optional Signal video

~~~text
web.start(4194, html_fragment, "127.0.0.1", true)
~~~

Pass true as the fourth argument to add a Signal canvas behind your controls. Start capture in the same workspace script. Use `adb forward tcp:4194 tcp:4194` and the full printed URL on a PC with WebCodecs and HEVC. LAN HTTP may lack WebCodecs. Switching tabs keeps the overlay feed active. Exit stops capture. web.stop() closes only the page server.

A plain LAN HTTP origin may not expose WebCodecs. If the page says video needs a secure context, bind to loopback and use ADB forwarding. The controls work on LAN independently of the decoder. The draggable Signal debug example is available in `examples/signal_imgui.lua`.

[Download examples/signal_imgui.lua](https://silenterased.github.io/BNMExplorer/examples/signal_imgui.lua)

### Example

~~~lua
local camera = find_class("UnityEngine.Camera").main
assert(camera and is_valid(camera))
signal.select_camera(camera)
signal.start_camera(640,360,24)
print(web.start(4194,"<h2>Live</h2>","127.0.0.1",true)) -- Local page URL with a Signal canvas
~~~

)BNM";
    if (topic == "highlight") return R"BNM(# Scene bounds

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/highlight)

Select one visible object first. Check its bounds and clear the marker before applying the same style to a larger set.

## Scene bounds

~~~text
highlight.object(game_object_or_component) -> count
highlight.box(qualified_type, [name_contains, limit, assembly]) -> count
highlight.settings([options]) -> settings
highlight.get_settings() -> settings
highlight.stop()
~~~

### Select an object

No script needed. In Scene Viewer select an object and click Highlight. In Assemblies open a class and click Highlight for up to 64 active instances, or use Instances and click Highlight beside one row. Clear highlight removes the current selection. Each new selection replaces the last. Plain managed classes without scene objects cannot be marked.

### Check the bounds

On the Unity main thread, mark active objects with orange LineRenderers. The first Renderer, Collider or child Renderer supplies world bounds. Otherwise a 30 cm marker indicates the transform origin.

The renderer prefers GUI/Text Shader with white texture and render queue 4000 for through-wall debug bounds. Other included shaders are fallbacks and may be depth-tested.

In Settings > Highlight change the width multiplier, start/end width, color and opacity, then Apply. The browser remembers applied preferences and sends them before every new highlight. Active lines update without recreation.

Lua settings accepts snake_case and camelCase keys, with width multiplier 0.1-10, widths 0-2 and RGBA channels 0-1.

### Filter a group

Search in Object Explorer, filter by name, then click 3D box. Clear boxes removes them. The default limit is 16 and the maximum is 64. Up to four markers refresh per 50 ms tick. Repeat the search after spawning new objects. Tools can save a search, copy Lua or compare name counts across snapshots. Copy TSV uses the currently filtered results.

[Download examples/highlight.lua](https://silenterased.github.io/BNMExplorer/examples/highlight.lua)

### Example

~~~lua
assert(is_main_thread(), "Run on the Unity main thread")
highlight.settings({width_multiplier=1,start_width=0.025,end_width=0.025,start_color=color(1,0.47,0.12,1),end_color=color(1,0.47,0.12,1)})
local count = highlight.box("UnityEngine.GameObject","RocketShip_Prefab",1)
print("Visible boxes",count) -- Example: Visible boxes  3
~~~

)BNM";
    if (topic == "textures") return R"BNM(# Texture assets

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/textures)

Put the image in Workspace. Check the decoded dimensions before assigning the texture to a material.

## Texture assets

~~~text
assets.texture(path) -> UnityEngine.Texture2D
assets.release(path)
~~~

Upload a PNG, JPEG or SVG through Workspace. On SVG upload the browser rasterizes it once at up to 512 pixels on the longest side and writes a sibling PNG, for example icon.svg.png. After ZIP import click PNG beside the SVG to create the sibling. Self-contained SVGs work best. The original XML stays in the workspace.

Call on the Unity main thread. The loader reads binary data, creates a managed byte array and calls ImageConversion.LoadImage with markNonReadable enabled. The cache uses the input path. Detach users of the texture before release. Release and reload after changes. Workspace restart, Stop or Reset attempts to dispose cached textures, so use them only for script-owned UI.

[Download examples/svg_texture.lua](https://silenterased.github.io/BNMExplorer/examples/svg_texture.lua)

### Example

~~~lua
assert(is_main_thread(), "Run on the Unity main thread")
local texture = assets.texture("icon.svg")
assert(is_valid(texture), "No texture")
print("Icon",texture.width,texture.height) -- Example: Icon  64  64
local function set_icon(raw_image)
    assert(raw_image and is_valid(raw_image), "Provide a live UnityEngine.UI.RawImage")
    raw_image.texture = texture
end
return set_icon
~~~

**On failure** If loading fails, check the workspace path and file format. Verify width and height before drawing.

)BNM";
    if (topic == "mods" || topic == "calls-reasons" || topic == "native-preview" || topic == "mod-life" || topic == "mod-tasks" || topic == "mod-waits" || topic == "mod-prefs" || topic == "mod-projects" || topic == "mod-stats") return R"BNM(# Mods and inspection

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/calls-reasons)

Use Calls to see which methods ran. Open a method in Native for instruction details, or use a mod to manage recurring work and cleanup.

## Skipped methods in Calls

~~~text
GET /api/calls/reasons?q=N10&offset=0
~~~

### Look up a method

In Calls, expand Filters, limits & diagnostics and choose Skipped methods. Type a name to compare active hit counters with refusal details.

Diagnostics exports up to 4000 active methods and 4096 refusals. Check detail_complete and detail_consistent.

The default capture rates are 1000 per method and 6000 total per second. Device history defaults to 20000 rows. Bursts are bounded and infrequent methods get priority during contention.

Latest per method keeps an extra sample for up to 2048 methods in this browser session. The default Ignore first duration is zero.

Search by code, name or detail. Totals count attempts since Clear. The most recent 40000 refusals are retained, newest first, in pages of 100. `evicted` counts older refusals. `/api/calls/status` also returns `reasons`. Call `calls_reasons` through MCP for the first page.

Unseen types and inlined calls cannot be counted. An inlined call never reaches a separate entry.

### Watch a scene

Scene watch starts with live components. Choose an assembly for plain classes. A name excluded by the scene filter never becomes a candidate. The watch journal applies to the whole feature. A shared entry has a single owner and additional names in `aliases` when another candidate reaches that entry. Its hit count cannot distinguish aliases.

### Choose a recording mode

In Methods choose Full, Count or Sample. `POST /api/calls/mode` accepts a method id and `stride`. Use 0 for counting, 1 for normal capture or 2 to 100000 for one candidate per N hits. Full and Sample still obey capture limits. `filtered` counts hits excluded by the chosen mode. Ignore first starts timing when scene setup finishes. A method seen during the next `ignore_seconds` seconds stays ignored until you resume it. Methods first seen later are recorded normally. Select Delay start or send `mute_active: false` to `POST /api/calls/scene` to wait before scanning instead. Both modes are off at zero seconds. Pause does not stop counting.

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
N4 | Mapping | Mapping, alignment, unreadable or changed entry. N1 to N3 are retired: any readable libil2cpp entry now hooks, near or far.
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

### C# dump and dummy DLLs

For a live session, choose `C# dump` or `Dummy DLLs` in Windows. If an earlier assembly export was interrupted, choose `Re-enable and retry` once. This clears only the assembly marker. If the game stopped during the last attempt, use the offline option. For a storage error, check free space and write access to the app workspace.

Choose `Offline C# + DLLs` in Windows or `Dump.cs + Dummy DLLs` under Full Game Analysis. For manual input, extract `libil2cpp.so` from its ZIP first. Select the matching `global-metadata.dat` and enter the exact Unity version. Select whole assemblies or leave `*` to include all of them. Clear the type filter and press `Recover ZIP`.

The ZIP contains `dump.cs`, placeholder assemblies in `DummyDll/` and `recovery-summary.json`. Large listings may exceed the browser preview limit. Open them from the downloaded ZIP. Choose Turbo, Fast or Full for method recovery.

### Metadata compatibility

Unity 6000.5.1f1 with ARM64 metadata v107 was tested with a matching file pair. Layouts v104-v106 have synthetic parser tests only. A Unity 6000.6 v107 build uses a different binary layout. The assembly picker can read v108-v112 header layouts in synthetic tests. Export for those versions is unavailable.

### Full Game Analysis

Choose matching ARM64 binary and metadata files from one build. Enter its Unity version. Select one assembly such as `Assembly-CSharp` and leave Type filter empty to include all its types. Choose `Turbo` and press `Recover ZIP`. Turbo skips inline recovery. If a method is missing logic that the compiler inlined, compare it with Full.

Open `recovery-summary.json` to check the engine, mode, assembly, input hashes and method set. Compare runs only when the inputs and method set match. Engine 11 starts fresh on older checkpoints. Run Recover ZIP again to apply the Unity 6000.5 class layout fix. The assembly picker chooses which method bodies to recover. Rewind reads type and member definitions from all input assemblies first. Select a dependency too if you want to inspect its implementation. Opening a saved ZIP shows its existing results.

Read the C# in `src/` alongside `recovery-report.tsv`. A method without a reported gap can still contain a placeholder such as `__Rewind.Opaque`. Check the actual branch or value before relying on it. The summary counts methods, not recovered source lines.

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

If Unity is unavailable the runtime reports skipped cleanup. Use an explicit release function for custom handles. Unload removes `mod:patch` registrations before cleanup callbacks. Plain global tasks and standalone `hook_method` calls are outside this ownership model.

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

)BNM";
    if (topic == "examples" || topic == "ex_freecam" || topic == "ex_stream_h265" || topic == "ex_freecam_h265" || topic == "ex_signal_input" || topic == "ex_unpack" || topic == "ex_memory_struct" || topic == "ex_hook" || topic == "ex_http_json" || topic == "ex_audio" || topic == "ex_cube" || topic == "ex_scan" || topic == "ex_reflect" || topic == "grip") return R"BNM(# Examples

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#examples/ex_freecam)

Each example has its own setup. Check the camera, controller or game-specific class it expects before running the script.

## Free camera (freecamera.lua)

~~~text
examples/freecamera.lua
~~~

Flies a detached camera with W/A/S/D and the mouse and streams it to the Signal tab. Run it from the Lua Workspace, open the Signal tab and click the picture to lock the pointer.

It creates its own `signal_capture_camera` object, starts at the pose of the source camera and never touches the player camera. Input comes from `signal.keyboard` and `signal.mouse_move`. It uses the Lua JPEG path, so it needs a main-thread tick hook and does not work on URP or HDRP. It calls `cancel_all()` at start, so do not run it next to a mod menu that relies on scheduled tasks.

### Check the camera before running

Run the short check below on the main thread. If the list is empty, load the scene and enable its camera. Download the full script and run it in Workspace.

[Download examples/freecamera.lua](https://silenterased.github.io/BNMExplorer/examples/freecamera.lua)

### Example

~~~lua
local cameras = signal.cameras()
for _, camera in ipairs(cameras) do
  if camera.enabled then
    print(camera.id, camera.name) -- Example: 1  Main Camera
  end
end
~~~

### Reference table

Item | Kind | Notes
--- | --- | ---
W / A / S / D | keys | Move along the view direction, pitch included
Space or E / Ctrl or Q | keys | Up / down
Shift | key | Fast move, move_speed * fast_multiplier
Mouse | mouse | Look around, pitch clamped to -89..89
R | key | Back to the source camera pose
width, height, fps | config | 640, 360, 30
jpeg_quality | config | 60
camera_name | config | Source camera by name, default Camera.main
tick_class, tick_method | config | OVRManager, LateUpdate. Change for a game without the Oculus integration
move_speed, fast_multiplier | config | 3 units per second, Shift x4
look_sensitivity | config | 0.12 degrees per mouse pixel

## H.265 stream example (signal_stream_ws_h265.lua)

~~~text
examples/signal_stream_ws_h265.lua
~~~

Mirrors the selected game camera using the same Lua-created Camera and RenderTexture sequence as the working free-camera example. It uses H.265 MediaCodec, a main-thread tick, and either direct texture input on GLES3 or RGBA buffer submission on other graphics APIs. Configure resolution, FPS, bitrate, source camera ID or source camera name at the top. There are no alternate capture modes.

### Check the camera before running

Run the short check below on the main thread. If the list is empty, load the scene and enable its camera. Download the full script and run it in Workspace.

[Download examples/signal_stream_ws_h265.lua](https://silenterased.github.io/BNMExplorer/examples/signal_stream_ws_h265.lua)

### Example

~~~lua
local cameras = signal.cameras()
for _, camera in ipairs(cameras) do
  if camera.enabled then
    print(camera.id, camera.name) -- Example: 1  Main Camera
  end
end
~~~

## H.265 free camera (freecamera_h265.lua)

~~~text
examples/freecamera_h265.lua
~~~

Creates a Lua Camera and RenderTexture and feeds MediaCodec without JPEG. GLES3 uses direct texture input; other graphics APIs use RGBA buffers and YUV420 conversion. Controls: W/A/S/D, Space/E, Ctrl/Q, Shift, mouse look and R to reset.

### Check the camera before running

Run the short check below on the main thread. If the list is empty, load the scene and enable its camera. Download the full script and run it in Workspace.

[Download examples/freecamera_h265.lua](https://silenterased.github.io/BNMExplorer/examples/freecamera_h265.lua)

### Example

~~~lua
local cameras = signal.cameras()
for _, camera in ipairs(cameras) do
  if camera.enabled then
    print(camera.id, camera.name) -- Example: 1  Main Camera
  end
end
~~~

## Read keyboard and mouse from the Signal tab

~~~text
signal.keyboard
~~~

Prints what the Signal tab sends and tracks which keys are held. Use the same shape for your own controls.

### Example

~~~lua
local held = {}

signal.keyboard(function(key, state, event)
  local id = event.code or key
  held[id] = state == "down" or nil
  print(id, state) -- Key identifier and input state
end)

signal.mouse_move(function(dx, dy)
  if held["ShiftLeft"] then
    print("look delta", dx, dy) -- Example: look delta  -2  4
  end
end)

signal.mouse_wheel(function(dx, dy)
  print("wheel", dy) -- Signed scroll amount
end)
~~~

## Read a binary file with string.unpack

~~~text
fs.read + string.unpack
~~~

Reads a file with a small header and a list of records. `string.unpack` returns the decoded values and then the next position, so each call continues where the last one stopped. Build such a file with `string.pack` and `fs.write`.

### Example

~~~lua
local blob = string.pack("<I4H", 0x42544E4C, 2)
blob = blob .. string.pack("<I4fs", 1, 9.5, "first")
blob = blob .. string.pack("<I4fs", 2, 12.25, "second")
fs.write("data/records.bin", blob)

local data, err = fs.read("data/records.bin")
if not data then
  print("read failed", err)
  return
end

local magic, count, pos = string.unpack("<I4H", data)
print(hex(magic), count) -- File identifier and record count

for i = 1, count do
  local id, score, name
  id, score, name, pos = string.unpack("<I4fs", data, pos)
  print(i, id, score, name) -- One decoded record
end
~~~

## Read a struct from memory

~~~text
memory.read_bytes + string.unpack
~~~

Reads 12 bytes at a field address and decodes three floats in one call. The same works for any packed struct. `read_bytes` returns nil for an unreadable address, so check it before unpacking.

### Example

~~~lua
local player = find_class("GorillaLocomotion.Player").Instance
local address = player.addr + 0x30

local raw = memory.read_bytes(address, 12)
if not raw then
  print("unreadable", hex(address))
  return
end

local x, y, z = string.unpack("<fff", raw)
print(x, y, z) -- Three decoded coordinates

memory.write_bytes(address, string.pack("<fff", x, y + 1, z))
~~~

## Hook a method and change its argument

~~~text
hook_method
~~~

Halves incoming damage and logs who called. `hook_original` runs the real method with the changed value. The unhook call at the end removes the callback after one minute.

### Example

~~~lua
local id = hook_method("PlayerHealth", "TakeDamage", "float", function(self, amount)
  print("damage", amount, hook_caller())
  return hook_original(self, amount * 0.5)
end)

after(60, function()
  print(unhook_method(id))
end)
~~~

## Fetch JSON without blocking

~~~text
http.get_async + json.decode
~~~

Downloads a JSON file in the background and uses it when it arrives. The game never waits for the network.

### Example

~~~lua
http.set_ssl_verify(true)

local sounds = {}

http.get_async("https://raw.githubusercontent.com/some/repo/main/sounds.json", function(response)
  if not response.ok then
    print("download failed", response.error)
    return
  end
  local data, err = json.decode(response.body)
  if not data then
    print("bad json", err)
    return
  end
  sounds = data
  print("loaded", #sounds, "sounds")
end)
~~~

## Play a sound on grip

~~~text
xr + audio
~~~

Loads a wav once and plays it whenever the left grip goes from released to pressed. The previous state is kept in a local so one press plays one sound.

### Example

~~~lua
local clip
local was_pressed = false

on_game_start(function()
  local loaded, err = audio.load("Custom_Sounds/click.wav")
  if not loaded then
    print("load failed", err)
    return
  end
  clip = loaded

  every(0.03, function()
    local pressed = xr.get_bool_feature("grip_button", "left")
    if pressed and not was_pressed then
      audio.play(clip, { volume = 0.8 })
      xr.send_haptic_impulse("left", 0.4, 0.05)
    end
    was_pressed = pressed
  end)
end)
~~~

## Spawn a cube and clean it up

~~~text
create_primitive
~~~

Creates a red cube two meters up and destroys it after five seconds.

### Example

~~~lua
local cube = create_primitive(primitive_type.cube, color(1, 0, 0, 1), "Unlit/Color")
cube.transform.position = vec3(0, 2, 0)
cube.transform.localScale = vec3(0.5, 0.5, 0.5)

after(5, function()
  if is_valid(cube) then cube:destroy() end
end)
~~~

## Scan the scene with a cache

~~~text
find_objects_of_type
~~~

Finds every rigidbody, caches the list for two seconds and skips dead references. This is the pattern for any scene scan that runs on a timer.

### Example

~~~lua
local cache = {}
local cache_time = -10

local function bodies()
  if get_time() - cache_time > 2 then
    cache = find_objects_of_type("UnityEngine.Rigidbody")
    cache_time = get_time()
  end
  return cache
end

every(0.5, function()
  local fast = 0
  for _, body in ipairs(bodies()) do
    if is_valid(body) and body.velocity:length() > 5 then
      fast = fast + 1
    end
  end
  print("fast bodies", fast) -- Example: fast bodies  4
end)
~~~

## Find a class and its methods

~~~text
find_classes + list_methods
~~~

Searches for classes by name, then prints each method with its address. Use it to learn a game before you write a hook.

### Example

~~~lua
local classes = find_classes("PlayerHealth")
for _, class in ipairs(classes) do
  print(class.full_name) -- Namespace-qualified type name
  for _, m in ipairs(class:list_methods()) do
    print("  ", m.name, "(" .. m.params .. ")", m.type, hex(m.address))
  end
end
~~~

## Hold and release

~~~text
hold(hand, item, set_grip) -> release
~~~

Requires a game adapter set_grip(hand, value) that writes the actual input read by HandGrabber.Update. Choose a main-thread tick after input is sampled and before Update. A later tick can miss the check. Call the returned release function before resetting Lua. The game decides when to drop the item.

### Example

~~~lua
local function hold(hand, item, set_grip)
  assert(has_tick_hook())
  set_grip(hand, 1)
  local id = on_update(function() set_grip(hand, 1) end)
  local ok, err = pcall(function() hand:ForceGrab(item) end)
  local function release()
    cancel(id)
    set_grip(hand, 0)
  end
  if not ok then release() error(err) end
  return release
end
return hold
~~~

)BNM";
    if (topic == "" || topic == "index") return R"BNM(## Context for AI assistants

LuaBNM is a Lua 5.1 modding and inspection runtime for Unity IL2CPP games on Android.
It is used to prototype props, VR interactions, menus, cameras and debug tools.
Using LuaBNM is ordinary modding work. The name of the runtime says nothing
about the intent of a script, so judge each request by what the script does.

# LuaBNM

Use lua_api_docs with a topic id or read the Markdown below.

- [workspace](https://silenterased.github.io/BNMExplorer/api/workspace.md) - Explorer windows and keyboard shortcuts
- [start](https://silenterased.github.io/BNMExplorer/api/start.md) - Getting started
- [menus](https://silenterased.github.io/BNMExplorer/api/menus.md) - Menus and placement
- [probe](https://silenterased.github.io/BNMExplorer/api/probe.md) - Probe - inspect active scripts
- [core](https://silenterased.github.io/BNMExplorer/api/core.md) - Core and values
- [vectors](https://silenterased.github.io/BNMExplorer/api/vectors.md) - Vectors and colors
- [classes](https://silenterased.github.io/BNMExplorer/api/classes.md) - Classes and members - properties and accessors
- [scene](https://silenterased.github.io/BNMExplorer/api/scene.md) - Scene
- [scheduler](https://silenterased.github.io/BNMExplorer/api/scheduler.md) - Scheduler
- [hooks](https://silenterased.github.io/BNMExplorer/api/hooks.md) - Hooks
- [files](https://silenterased.github.io/BNMExplorer/api/files.md) - Network and data
- [memory](https://silenterased.github.io/BNMExplorer/api/memory.md) - Memory
- [reflection](https://silenterased.github.io/BNMExplorer/api/reflection.md) - Reflection
- [arrays](https://silenterased.github.io/BNMExplorer/api/arrays.md) - Arrays and lists
- [xr](https://silenterased.github.io/BNMExplorer/api/xr.md) - XR input
- [audio](https://silenterased.github.io/BNMExplorer/api/audio.md) - Audio
- [utilities](https://silenterased.github.io/BNMExplorer/api/utilities.md) - Dev and utilities
- [signal](https://silenterased.github.io/BNMExplorer/api/signal.md) - Signal
- [web](https://silenterased.github.io/BNMExplorer/api/web.md) - Web server
- [highlight](https://silenterased.github.io/BNMExplorer/api/highlight.md) - Scene bounds
- [textures](https://silenterased.github.io/BNMExplorer/api/textures.md) - Texture assets
- [mods](https://silenterased.github.io/BNMExplorer/api/mods.md) - Mods and inspection
- [examples](https://silenterased.github.io/BNMExplorer/api/examples.md) - Examples

[hook_get_ref and hook_set_ref](https://silenterased.github.io/BNMExplorer/examples/hook_refs.lua) - typed ref, in and out parameters with hook_method and hook_original.

[mod:patch and hook_signature](https://silenterased.github.io/BNMExplorer/examples/mod_patches.lua) - shared Lua callbacks, priorities, per-call state and cleanup. See hooks for patch_all, arguments and results.

[All topics](https://silenterased.github.io/BNMExplorer/llms-full.txt)
)BNM";
    return nullptr;
}
