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
    if (topic == "start" || topic == "module" || topic == "runtime" || topic == "threads" || topic == "crashes" || topic == "conversion" || topic == "refs" || topic == "stripped" || topic == "mcp" || topic == "limits" || topic == "inspection") return R"BNM(# Getting started

## Quick start

~~~text
main.lua
~~~

Load BNMExplorer in your ARM64 Android debug build. Keep the device on an isolated network. The server can execute scripts and change game state. Open `http://127.0.0.1:4192` on the device or forward the port over USB. Open Lua, paste this check and press Run.

### Example

~~~lua
print(_VERSION, il2cpp_loaded())
print(find_class("UnityEngine.Camera"):is_valid())
~~~

## Modules and require

~~~text
require(module_name) -> value
~~~

`require` loads Lua files from the workspace. The module runs once per Run and its return value is cached. A module that returns nothing is cached as `true`. A circular require raises an error.

Each Run clears the module cache, so edits apply the next time you press Run.

Call | Kind | Result
--- | --- | ---
require("movements.lua") | file | Name ending in .lua is used as is
require("lib.utils") | dotted | Dots become folders, loads lib/utils.lua
require("lib/init.lua") | path | Slashes work too
require("lib") | folder | A folder name loads lib/init.lua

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

{{main.lua}} only calls the module. It does not hold logic.

### Using a module

~~~lua
local movements = require("mods/movements.lua")

on_game_start(function()
  movements.enable()
  every(0.1, movements.update)
end)
~~~

## Runtime facts

~~~text
Lua 5.1
~~~

One persistent Lua state serves everything. Globals and closures survive between Runs until you press Reset. Numbers are doubles, there is no integer type, no `goto` and no bitwise operators (use `bit`).

Running a new file stops all tasks of the previous run, disables hook callbacks (the trampolines stay and forward to the original methods) and clears the module cache.

Output also goes to a log file on the device that survives a game crash. The async output buffer holds 65536 characters and drops the oldest lines first. GET /api/lua/tasks can initialize the Lua state on the Unity main thread. A 503 reply means initialization or locking could not finish. Check the error before retrying.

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

### Example

~~~lua
dev.debug_pcall(true)
print(dev.log_path())

local ok, err = pcall(function()
  error("something broke")
end)
print(ok, err)
~~~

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

print(dev.info().on_main_thread)
print(dev.info().tick_hook, dev.info().main_pumping)
~~~

## Crash rules

~~~text
read before writing
~~~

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

### Example

~~~lua
local t = some_object.transform
local p = t.localPosition
p.y = p.y + 1
t.localPosition = p

local bounds = some_collider.bounds
print(bounds.center.x, bounds.size.y)

player.ID = "28973212732379415"
~~~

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
print(pos.x, pos.y, pos.z)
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
  print(p.name, p.getter, p.setter)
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

Lua numbers use doubles. Use ptr for full addresses. Method hooks require a compiled, supported register signature. A timeout cannot stop a blocking native call. Stripped builds can omit classes or methods. A hook can miss a frame while Lua is busy.

Scene opens loaded scene roots on demand. Full hierarchy includes persistent objects and may stall. A dump skips complex fields and caps depth, time, size and preview. Recovery markers indicate interrupted operations, including forced app exits. Re-enable a feature only after checking the cause. Freeze covers intercepted calls only.

Use a trusted debug device. Port 4192 can change memory and run code. Keep it off shared networks. Camera and game-specific samples need matching components. Device checks are pending.

## Read class and instance data

~~~text
GET /api/allclasses?q=Camera&a=UnityEngine.CoreModule&limit=50&cursor=0
~~~

Use a private debug connection to port 4192. The items array contains a, ns, name and t. Pass the next_cursor string unchanged until it is null. A limit can be 1 to 500. Use path for an assembly/namespace/class filter. A request without parameters retains the legacy full array.

GET /api/class accepts a, ns and n. Omit .dll or include it. The static flag is independent of the property setter flag s. val reads initialized static storage and auto-property backing fields. A null result can also mean unavailable or unsupported storage. Set values=0 to skip these reads. For a computed property, explicitly call its getter with invoke_method on the main thread. A getter can change game state.

GET /api/object/info?addr=HEX&fields=1 adds bounded fields and props. Check truncated. The inspector can request live property values. Dictionary inspection skips unused and deleted entries. POST /api/invoke needs the declared argument types. Enum results use decimal text.

)BNM";
    if (topic == "menus" || topic == "panel_layout" || topic == "facing_player" || topic == "point_in_front" || topic == "hit_test" || topic == "read_game") return R"BNM(# Menus and placement

## Panel layout

~~~text
localPosition grid
~~~

Most broken menus mix world space and local space. Parent every button, label and icon to one `panel_root` object, set their positions with `localPosition`, and move or rotate only `panel_root` in world space. The distance from the panel to a button is then a fixed local offset.

A face that reads correctly looks along local +Z, so put children at negative local Z (-0.005 and smaller) to sit between the panel and the viewer. A world-space canvas with scale 0.001 makes one canvas unit equal one millimeter, so a 300 x 80 button is 0.3 m x 0.08 m. Do sizes and gaps in the same unit.

Name | Type | Formula
--- | --- | ---
pitch_x | number | button_width + gap
pitch_y | number | button_height + gap
panel height | number | rows * pitch_y + 2 * padding
panel width | number | cols * pitch_x + 2 * padding
top_y | number | panel_height / 2 - padding - button_height / 2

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
  print(field.name, field.type)
end

local instance = player_class.Instance
if is_valid(instance) then
  print(instance.maxJumpSpeed)
end
~~~

)BNM";
    if (topic == "probe") return R"BNM(# Active scripts

## probe

~~~text
probe.scan(value, type, limit)   probe.scan_signature(bytes, limit)
~~~

Use the main thread. The scanner inspects numeric instance fields on active MonoBehaviours. It skips static fields and non-finite numbers. Use the string type for exact managed strings up to 128 UTF-8 bytes without embedded NUL. It does not search arbitrary memory or native instructions.

The default type is int. Other choices are long, byte, float, double and any. Use a decimal string for a long above Lua's exact integer range. Call probe.scan(nil, "any") to list all numeric values. A snapshot holds at most 4096 hits by default. Pass a third argument from 1 through 50000. Check r.truncated. Enumeration stops at 8192 scripts and each object has a 128-member, 2 ms budget.

For large scenes, create a job with probe.begin(value, type, limit). Call job:step() once per update until it returns true. Call job:cancel() to keep partial results. The initial script enumeration is synchronous. probe.scan runs all steps immediately and can stall a frame.

Use #r, ipairs(r) or r:to_list(). Each entry includes object, address, offset, previous, value, field_name and class_name. entry:inspect() returns the object. Assigning r[i] = value writes through the existing managed field setter. The snapshot stays unchanged until r:next(value), r:changed() or r:unchanged(). Each filter replaces the result set.

probe.signature(r[i]) captures the current snapshot bytes. A unique numeric field may also be selected by its full Class.field path. Use sig.text, sig:save("sample"), probe.signature_load("sample") and sig:find(). probe.scan_signature("FC E0 ?? 00") compares one to eight bytes within each field. Patterns describe a value and may match unrelated fields. They expire when the value changes. In Assemblies, choose Generate Signature on a class or field, select an instance, then Copy or Send to scanner.

probe.find("Fixture.health") returns a managed member. Use field:get(instance), field:set(instance, value) or field:address(instance). Use method:call(instance, ...) with an unambiguous method. Pass nil for static calls. Use get_method with explicit parameter types for overloads.

Compatibility notes

JSON now preserves embedded NUL in keys and values. Encode dense arrays or string-keyed objects. Sparse and mixed tables raise an error. Pass data explicitly to fs.write. Pass an empty string to truncate a file. Byte array entries must be integers from 0 to 255. Integer pack formats reject fractional and out-of-range values. Big-endian float packing now agrees with unpack. Negative unpack positions count from the end. Lua numbers still round some 64-bit values.

An ambiguous count-only get_method or get_generic_method now raises an error. For MCP search_symbols, follow next_cursor until null, even after an empty page. Android runtime verification depends on the Unity version and device.

### Example

~~~lua
local r = probe.scan(123132)
for i, hit in ipairs(r) do
  print(i, hit.class_name, hit.field_name, hit.value, hit.offset)
end
r:changed()
~~~

)BNM";
    if (topic == "core" || topic == "print" || topic == "is_valid" || topic == "wrap" || topic == "get_time" || topic == "hex" || topic == "il2cpp_loaded" || topic == "ptr") return R"BNM(# Core and values

## print / log_info

~~~text
print(...)   log_info(...)   log_warn(...)   log_error(...)
~~~

`print` joins its arguments with tabs and writes them to the output panel and the device log file. `log_info`, `log_warn` and `log_error` do the same and also write to the Android logcat with the matching priority, so you can see them with `adb logcat`.

**On failure** Check types and validate references before use.

### Example

~~~lua
print("hp", 100, true)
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

**On failure** Check types and validate references before use.

### Example

~~~lua
local player = scene.find_object("Player")
if is_valid(player) then
  print(type_name(player))
end

print(type_name(vec3(0, 0, 0)))
print(type_name(42))
~~~

## wrap

~~~text
wrap(address) -> reference | nil
~~~

Casts a numeric address into a reference after plausibility checks on the pointer and its class pointer. It returns nil when the address looks invalid. Use it when you got a pointer from `memory.read64` or from a hook argument.

**On failure** Check types and validate references before use.

### Example

~~~lua
local address = memory.read64(base + 0x18)
local ref = wrap(address)
if ref then
  print(ref.class_name, hex(ref.addr))
end
~~~

## get_time

~~~text
get_time() -> number
~~~

Monotonic seconds. Only differences between two calls mean anything. Use it for cooldowns and for measuring how long something took.

**On failure** Check types and validate references before use.

### Example

~~~lua
local last_toggle = 0

local function can_toggle()
  if get_time() - last_toggle < 0.5 then return false end
  last_toggle = get_time()
  return true
end
~~~

## hex / parse_hex

~~~text
hex(address) -> string   parse_hex(text) -> number
~~~

Use hex for unsigned 64-bit addresses. parse_hex converts to a Lua number and may round large values. Use ptr to keep all bits.

**On failure** Check types and validate references before use.

### Example

~~~lua
print(hex(ptr("18446744073709551615")), parse_hex("0x24"))
~~~

## il2cpp_loaded

~~~text
il2cpp_loaded() -> boolean
~~~

True once the IL2CPP runtime is ready. Scripts that run very early can check it before touching any class.

**On failure** Check types and validate references before use.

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

**On failure** Pass a decimal or hex string when an address exceeds the exact Lua number range.

### Example

~~~lua
local p = ptr("0xB400001234567890")
print(hex(p + 4), p < p + 4)
~~~

)BNM";
    if (topic == "vectors" || topic == "vec_ctor" || topic == "quat" || topic == "color") return R"BNM(# Vectors and colors

## vec2 / vec3 / vec4

~~~text
vec2(x, y)   vec3(x, y, z)   vec4(x, y, z, w)
~~~

Constructors for vector tables. The fields are `x`, `y`, `z`, `w` and the tables are mutable. Any table with number fields named `x`, `y`, `z` or `w` is accepted wherever a vector is expected.

Operators work component-wise and the shorter operand decides the result length: `a + b`, `a - b`, `a * b`, `a / b`, `vector * number`, `number * vector`, `vector / number`, `-a` and `a == b`. Division by zero gives 0. `tostring(v)` gives `(x, y, z)`.

Method | Returns | Notes
--- | --- | ---
v:length() | number | Length of the vector
v:normalized() | vector | A zero vector stays zero
v:dot(other) | number | Dot product
v:distance(other) | number | Distance between two points

**On failure** Pass numeric components in the order shown.

### Example

~~~lua
local a = vec3(1, 2, 3)
local b = vec3(0, 1, 0)
print(a + b, a * 2, -a)
print(a == vec3(1, 2, 3))
print(tostring(a))
~~~

### Direction and distance

~~~lua
local hand_pos = vec3(0, 1, 0)
local target_pos = vec3(2, 1, 4)
local dir = (target_pos - hand_pos):normalized()
print(dir, hand_pos:distance(target_pos), dir:dot(vec3(0, 0, 1)))
~~~

## quat

~~~text
quat(x, y, z, w) -> quaternion
~~~

Creates a quaternion table. Missing values default to 0 except `w`, which defaults to 1, so `quat()` is the identity rotation.

**On failure** Pass numeric components in the order shown.

### Example

~~~lua
local identity = quat()
local rot = quat(0, 0.7071, 0, 0.7071)
some_transform.rotation = rot
~~~

## color

~~~text
color(r, g, b, a) -> color
~~~

Creates a color table with `r`, `g`, `b`, `a` from 0 to 1. Missing values default to 0 except `a`, which defaults to 1. A color with three components gets alpha 1 when returned from a hook.

**On failure** Pass numeric components in the order shown.

### Example

~~~lua
local red = color(1, 0, 0)
local half_red = color(1, 0, 0, 0.5)
renderer.material.color = half_red
~~~

)BNM";
    if (topic == "classes" || topic == "find_class" || topic == "has_class" || topic == "assembly" || topic == "ref_basic" || topic == "get_set_field" || topic == "get_method" || topic == "ref_new" || topic == "components" || topic == "ref_misc" || topic == "builtin_resource" || topic == "generic" || topic == "new_struct") return R"BNM(# Classes and members

## find_class

~~~text
find_class(full_name, [assembly_name]) -> class reference
~~~

Looks up a class by its namespace-qualified name. The text after the last dot is the class name and the rest is the namespace. The optional assembly name restricts the lookup, for example `"Assembly-CSharp.dll"`. Results are cached.

A missing class does not raise. The returned reference is invalid, so check it with `is_valid` or `has_class`. Unqualified names can resolve a unique match. Qualify names when assemblies collide.

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

### Example

~~~lua
local photon = find_class("Photon.Pun.PhotonNetwork")
if is_valid(photon) then
  photon.Disconnect()
end

local player = find_class("Player", "Assembly-CSharp.dll")
print(player.full_name)
~~~

## has_class

~~~text
has_class(full_name, [assembly_name]) -> boolean
~~~

True when the class exists in this build right now. Use it up front instead of assuming a class survived stripping.

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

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

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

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

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

### Example

~~~lua
local cam = scene["Main Camera"]
print(cam.class_name, cam.full_name, hex(cam.addr))
print(cam:get_class().full_name)
~~~

## get_field / set_field

~~~text
ref:get_field(name) -> value   ref:set_field(name, value)
~~~

Explicit field access. Fields and properties also read and write as `ref.name`, which is shorter and usually what you want. Use `get_field` and `set_field` when the name collides with a method or a Lua keyword.

A property without a getter falls back to a `get_name` method, and a missing setter falls back to `set_name`. A property that only has a setter raises `property 'X' has no getter` on read. get_field also checks properties and compiler backing fields. Check suggested names when lookup fails.

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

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

### Example

~~~lua
local method = player:get_method("Awake", 0)
if method:is_valid() then
  method()
end

local set_active = scene["Menu"]:get_method("SetActive", 1)
set_active(false)
print(set_active:get_name(), set_active:get_param_count(), set_active:get_return_type())
~~~

### Rebinding one handle to many objects

~~~lua
local get_name = find_class("UnityEngine.Object"):get_method("get_name", 0)
for _, body in ipairs(find_objects_of_type("UnityEngine.Rigidbody")) do
  get_name:set_instance(body)
  print(get_name())
end
~~~

## ref:new

~~~text
ref:new(...) -> reference
~~~

Constructs an instance of the class and picks the `.ctor` overload by argument count, then by types.

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

### Example

~~~lua
local texture = find_class("UnityEngine.Texture2D"):new(2, 2, 4, false)
local obj = find_class("UnityEngine.GameObject"):new("my_object")
print(texture.width, obj.name)
~~~

## get_component / add_component

~~~text
ref:get_component(type)   ref:add_component(type)   ref:get_component_in_children(type)
~~~

Component lookups on a GameObject or Component reference. The `type` is a full class name string such as `"UnityEngine.Rigidbody"` or a class reference. They return a reference or nil.

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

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

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

### Example

~~~lua
local cubes = find_class("UnityEngine.BoxCollider"):find_objects()
print(#cubes)
cubes[1]:destroy(2.0)
print(cubes[1]:debug_info())
~~~

## get_builtin_resource

~~~text
get_builtin_resource(type, path) -> reference | nil
~~~

Loads a built-in Unity resource through `UnityEngine.Resources.GetBuiltinResource`. Common font paths are `"Arial.ttf"` and `"LegacyRuntime.ttf"`.

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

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

**On failure** Check is_valid and the declared member type. A mismatched signature can raise a Lua error.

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

**On failure** Check the field list and type size. A class reference alone has no payload to unbox.

### Example

~~~lua
local v = box("UnityEngine.Vector3", {x=2,y=3,z=4})
print(unbox(v).x)
print(find_class("UnityEngine.Vector3"):Dot(v, v))
~~~

)BNM";
    if (topic == "scene" || topic == "scene_get_objects" || topic == "scene_find_object" || topic == "find_objects_of_type" || topic == "destroy" || topic == "assets") return R"BNM(# Scene

## scene.get_objects

~~~text
scene.get_objects() -> table
~~~

Every live `UnityEngine.GameObject`. It can be thousands of objects, so cache the result and refresh it at most every 2 seconds. Never call it per frame.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
local all = scene.get_objects()
print(#all)

for _, go in ipairs(all) do
  if go.activeInHierarchy and go.name:find("Button") then
    print(go.name)
  end
end
~~~

## scene.find_object

~~~text
scene.find_object(name) -> reference | nil
scene.Name   scene["Some Name"]
find_object(name)
~~~

Wraps `GameObject.Find`, so it only sees active objects. `scene.Name` and `scene["Some Name"]` are shorthand for the same call, and `find_object` exists as a global.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
local camera = scene["Main Camera"]
local menu = scene.find_object("Menu Root")
if is_valid(menu) then
  menu:SetActive(false)
end
~~~

## find_objects_of_type

~~~text
scene.find_objects_of_type(type) -> table
find_objects_of_type(type) -> table
~~~

All live objects of one class, returned as references. Cache the result, do not call it every frame.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
local bodies = find_objects_of_type("UnityEngine.Rigidbody")
for _, body in ipairs(bodies) do
  print(body.gameObject.name, body.mass)
end
~~~

## destroy

~~~text
destroy(object_or_address, [delay_seconds])
~~~

`UnityEngine.Object.Destroy` with an optional delay. It accepts a reference or a raw address. The reference form `ref:destroy([delay])` does the same.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
destroy(panel_root, 0.5)
panel_root:destroy()
~~~

## Loaded assets

~~~text
scene.find_objects_of_type_all(type) -> managed array
~~~

On the Unity main thread, query Resources.FindObjectsOfTypeAll for inactive objects and loaded assets. This can be expensive. A stripped or unloaded type may be unavailable.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
if has_class("TMPro.TMP_FontAsset") then
  local fonts = scene.find_objects_of_type_all("TMPro.TMP_FontAsset")
  print(#fonts)
end
~~~

)BNM";
    if (topic == "scheduler" || topic == "on_update" || topic == "cancel" || topic == "on_game_start" || topic == "main_thread" || topic == "set_tick_hook" || topic == "status") return R"BNM(# Scheduler

## on_update / every / after

~~~text
on_update(fn) -> id
every(seconds, fn) -> id
after(seconds, fn) -> id
~~~

All timed callbacks share one task list and every task has a numeric id.

- `on_update` runs on every pump with zero interval.

- `every` repeats every N seconds. Negative values clamp to 0.

- `after` runs once after N seconds.

The background worker pumps due tasks about every 8 ms. After `set_tick_hook` succeeds, tasks pump on the Unity main thread, throttled to once per 4 ms. A callback that runs longer than 1 second raises `script timeout`.

**On failure** Check the callback, task id and main thread pump.

### Example

~~~lua
local count = 0

local id
id = every(1, function()
  count = count + 1
  print("tick", count)
  if count >= 5 then cancel(id) end
end)

after(10, function()
  print("ten seconds passed")
end)

on_update(function()
  local dt = time.deltaTime
end)
~~~

## cancel / cancel_all

~~~text
cancel(id) -> boolean
cancel_all()
~~~

`cancel` stops one task and returns whether it existed. `cancel_all` stops every task. Running code manually several times inside one chunk stacks tasks, so call `cancel_all()` at the top of a script you re-run often. Pressing Run on a new file already cancels the tasks of the previous run.

**On failure** Check the callback, task id and main thread pump.

### Example

~~~lua
cancel_all()

local blink = every(0.5, function()
  print("blink")
end)

after(3, function()
  print(cancel(blink))
end)
~~~

## on_game_start

~~~text
on_game_start(fn) -> id
~~~

Waits until Unity rendered its first frame (`Time.frameCount > 0`, checked every 0.25 s) and then runs `fn` once. Use it for anything that needs a live scene.

**On failure** Check the callback, task id and main thread pump.

### Example

~~~lua
on_game_start(function()
  print("first frame", time.frameCount)
  local player = scene["Player"]
end)
~~~

## main_thread

~~~text
main_thread(fn)
~~~

Queues `fn` onto the Unity main thread. The queue pumps from Unity frames once a frame hook exists. If no hook can be installed, registration fails with an explicit error and does not run the callback on a worker thread. Errors inside `fn` print `MainThreadError: ...`.

**On failure** Check the callback, task id and main thread pump.

### Example

~~~lua
main_thread(function()
  scene["Main Camera"].tag = "EditorOnly"
end)
~~~

## set_tick_hook / has_tick_hook

~~~text
set_tick_hook(class_name, method_name, [assembly_name]) -> boolean
has_tick_hook() -> boolean
~~~

Installs a native hook on a zero-argument void method, for example a game `Update` or `FixedUpdate`. After it succeeds, tasks and the `main_thread` queue pump on the Unity main thread and the background worker stops pumping.

Only one tick hook can exist and it cannot be removed, so guard the call with `has_tick_hook()`. Possible errors: `tick hook is already installed`, `class 'X' not found`, `method 'Y' without arguments not found`, `method 'Y' must return void` and `failed to hook 'Y'`.

**On failure** Check the callback, task id and main thread pump.

### Example

~~~lua
if not has_tick_hook() then
  local ok, err = pcall(set_tick_hook, "GorillaLocomotion.Player", "FixedUpdate", "Assembly-CSharp.dll")
  if not ok then print(err) end
end
~~~

## Main thread status

~~~text
is_main_thread() -> boolean
main_thread_status() -> table
luabnm_capabilities() -> table
~~~

Check the thread and runtime before calling Unity. An unavailable pump can cause timeouts.

**On failure** Check the callback, task id and main thread pump.

### Example

~~~lua
print(is_main_thread(), main_thread_status(), luabnm_capabilities())
~~~

)BNM";
    if (topic == "hooks" || topic == "hook_method" || topic == "unhook" || topic == "hook_inspect" || topic == "set_hook_callback" || topic == "hook_original" || topic == "hook_caller") return R"BNM(# Hooks

## hook_method

~~~text
hook_method(class_name, method_name, selector, callback, [assembly_name]) -> hook_id
~~~

Installs a native hook on a compiled IL2CPP method. The Lua callback runs synchronously on the thread that calls the hooked method. Lua state access is serialized with a mutex, so hooks and the console never run at the same time. A Lua error inside a callback prints `[Hook N Class::Method] text` and the original method runs.

The selector picks the overload: a number is the exact parameter count (not counting self), a string is a signature such as `"float,string"` with short type names, and nil is only valid when exactly one overload exists. When several overloads match, the error lists every candidate.

Instance methods get `self` first and then the declared parameters. Statics get only their parameters. Re-entry and lock contention skip Lua and forward to the original. Inspect hook counters. Repeated errors or overruns can disable callbacks. The 8 ms Lua budget is cooperative.

Declared type | Lua value | Notes
--- | --- | ---
Boolean, integer, enum | number | Callback receives numbers
String | string | Lua string
Object | reference | nil for null
float, double | number | 
Vector2/3/4, Color | vec table | 
ref / out | address | Use memory.read* and memory.write*

**On failure** Check the target signature, installation state and hook id.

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

For a void method, return {{true}} or {{"original"}} to also run the original, and {{false}} or nil to skip it. For a non-void method, return nil or {{"original"}} to run the original, or a compatible value to replace the result: numbers for numeric and enum returns, strings for string returns, references or strings for object returns, vec tables for Vector and Color returns. {{HOOK_NULL}} is a null reference for string and object returns.

### Return values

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

- At most 16 parameters, and everything must fit the ARM64 calling convention registers (8 integer including self, 8 float). Stack arguments are rejected.
- Struct parameters by value, generic methods and abstract bodies are rejected.
- Slot budget: 256 hooks for word-sized returns (numbers, bools, enums, strings, objects, void), 48 hooks for float, double, Vector2/3/4 and Color returns.
- Hooking the same address again replaces the callback and resets its call counter.

## unhook_method / unhook_all_methods

~~~text
unhook_method(hook_id) -> boolean
disable_method_hook(hook_id) -> boolean
unhook_all_methods() -> number
has_method_hook(hook_id) -> boolean
~~~

`unhook_method` disables the callback. The trampoline stays installed and forwards to the original method. `disable_method_hook` is an alias. `unhook_all_methods` disables every active callback and returns how many there were. `has_method_hook` says whether a hook id is still active.

**On failure** Check the target signature, installation state and hook id.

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

## hook_list / get_hook

~~~text
hook_list() -> table
get_hook(hook_id) -> table | nil
~~~

`hook_list` returns an array of `{id, name, active, calls`}. `get_hook` returns `{id, name, active, calls, is_static, param_count, return_type, address`} for one hook, or nil. Check skipped for callbacks that could not run. Re-entry and a busy runtime can cause skips.

**On failure** Check the target signature, installation state and hook id.

### Example

~~~lua
for _, h in ipairs(hook_list()) do
  print(h.id, h.name, h.active, h.calls)
end

local info = get_hook(id)
if info then print(info.return_type, hex(info.address)) end
~~~

## set_hook_callback

~~~text
set_hook_callback(hook_id, fn) -> boolean
~~~

Swaps the callback without reinstalling the hook. It resets the call counter and reactivates the hook.

**On failure** Check the target signature, installation state and hook id.

### Example

~~~lua
set_hook_callback(id, function(self, amount)
  return 0
end)
~~~

## hook_original

~~~text
hook_original([...]) -> value
~~~

Only valid inside a hook callback. It calls the original method and returns its result. With no arguments it forwards the current arguments unchanged. Pass replacements for any prefix of the arguments to change them.

**On failure** Check the target signature, installation state and hook id.

### Example

~~~lua
hook_method("PlayerHealth", "TakeDamage", "float", function(self, amount)
  local result = hook_original(self, amount * 0.5)
  print("original returned", result)
  return result
end)
~~~

## hook_caller

~~~text
hook_caller() -> string
~~~

Only valid inside a hook callback. Describes who called the hooked method: a managed method, or a native module plus offset.

**On failure** Check the target signature, installation state and hook id.

### Example

~~~lua
hook_method("Player", "Awake", 0, function(self)
  print(hook_caller())
  return true
end)
~~~

)BNM";
    if (topic == "files" || topic == "http_request" || topic == "http_shortcuts" || topic == "http_async" || topic == "http_ssl" || topic == "json" || topic == "fs" || topic == "base64" || topic == "pack" || topic == "bit" || topic == "read_file") return R"BNM(# Network and data

## http.request

~~~text
http.request(options) -> response
~~~

Blocking request. It blocks the calling thread for up to the timeout, and on the main thread that freezes the game. Use the async versions in anything that runs per frame.

A successful response is `{ok = true, status, body, headers`} with lowercased header names. A failed connection is `{ok = false, error, error_code`}. A default User-Agent of `LuaBNM` is always sent.

TLS certificate verification is disabled by default for HTTP and HTTPS requests. Call `http.set_ssl_verify(true)` to enable server certificate and hostname verification. A request can override the global setting with its `verify` field; use `http.set_ca_file(path)` to provide a PEM bundle when verification is enabled.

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

**On failure** Check the path, format or response before consuming the result.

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
  print(response.status, response.body)
else
  print(response.error, response.error_code)
end
~~~

## http.get / http.post

~~~text
http.get(url, [headers], [timeout]) -> response
http.post(url, [body], [headers], [content_type]) -> response
~~~

Shortcuts over `http.request`. A string body in `http.post` defaults the content type to `application/json`.

**On failure** Check the path, format or response before consuming the result.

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

**On failure** Check the path, format or response before consuming the result.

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

**On failure** Check the path, format or response before consuming the result.

### Example

~~~lua
http.set_ssl_verify(true)
http.set_ca_file("cacert.pem")
print(http.set_ssl_verify())
~~~

## json.encode / json.decode

~~~text
json.encode(value) -> string
json.decode(text) -> value, error
~~~

`encode` turns sequential numeric keys into arrays and string keys into objects. A nil value drops the key, functions and userdata raise an error, so avoid nil holes in arrays. `decode` makes arrays 1-based and turns null into nil. Bad input returns nil plus an error message. `json.stringify` and `json.parse` are aliases.

**On failure** Check the path, format or response before consuming the result.

### Example

~~~lua
local text = json.encode({ name = "lua", scores = { 10, 20, 30 }, alive = true })
print(text)

local data, err = json.decode(text)
if not data then
  print("bad json", err)
  return
end
print(data.name, data.scores[2])
~~~

## fs.*

~~~text
fs.list([dir])   fs.read(path)   fs.write(path, data)   fs.exists(path)   fs.size(path)   fs.delete(path)   fs.mkdir(path)   fs.absolute(path)   fs.rename(from, to)
~~~

The workspace holds files of any type: .lua scripts, .png textures, .json data, raw .bin blobs. Paths are workspace-relative, separated with `/`, case sensitive and cannot contain `..`.

- `fs.list` returns an array of `{path, name, dir, lua, size`}.

- `fs.read` returns raw bytes up to 64 MiB or nil and an error. Paths reject embedded zero bytes.

- `fs.rename` moves a file or directory to an unused workspace path. It returns true or nil and an error.

- `fs.write` writes bytes and creates parent folders. Workspace supports multi-file upload, drag and drop and moving files by entering their destination path. The browser uploads in 512 KiB chunks. Use Download for large files. In-memory ZIP operations allow 4096 files and 64 MiB total.

- `fs.size` raises an error when the file is missing. fs.absolute resolves an existing workspace entry without following symlinks. Invalid paths fail. Keep the workspace separate from game files.

**On failure** Use a workspace-relative path with no link or parent segments. Use Download if a file is too large to open in memory.

### Example

~~~lua
for _, entry in ipairs(fs.list()) do
  print(entry.path, entry.size)
end

fs.mkdir("data")
fs.write("data/state.json", json.encode({ level = 3 }))

if fs.exists("data/state.json") then
  local state = json.decode(fs.read("data/state.json"))
  print(state.level, fs.size("data/state.json"))
end

print(fs.absolute("data/state.json"))
if not fs.exists("data/archive.json") then
  assert(fs.rename("data/state.json", "data/archive.json"))
end
~~~

## base64

~~~text
base64.encode(data) -> string
base64.decode(text) -> string
~~~

Standard base64. `decode` stops at padding and ignores invalid characters.

**On failure** Check the path, format or response before consuming the result.

### Example

~~~lua
local encoded = base64.encode("hello")
print(encoded, base64.decode(encoded))
~~~

## string.pack / string.unpack

~~~text
string.pack(fmt, ...) -> string
string.unpack(fmt, data, [init]) -> value..., next_position
~~~

Lua 5.1 has no binary packing, so LuaBNM adds it. The same functions exist as `pack.pack` and `pack.unpack`. `unpack` returns every decoded value and then the next byte position, which you pass as `init` to continue reading.

Read a file, a network response or a memory block with `unpack`, and build binary data for `fs.write`, `memory.write_bytes` or `make_float_array` with `pack`.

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

**On failure** Check the path, format or response before consuming the result.

### Example

~~~lua
local header = string.pack("<I4fH", 123, 60.0, 2)
local a, b, c, next_pos = string.unpack("<I4fH", header)
print(a, b, c, next_pos)

local floats = string.pack("<fff", 0.5, -1, 2.25)
local array = make_float_array(floats)
print(table.concat(to_table(array), " "))
~~~

## bit

~~~text
bit.band(a, ...)  bit.bor(a, ...)  bit.bxor(a, ...)
bit.lshift(v, n)  bit.rshift(v, n)  bit.arshift(v, n)  bit.bnot(v)
~~~

Bitwise operations on 64-bit values. Results come back as doubles, so precision holds up to 2^53. `rshift` is logical, `arshift` is arithmetic.

**On failure** Check the path, format or response before consuming the result.

### Example

~~~lua
local flags = bit.band(bit.bor(0x1, 0x4), 0xFF)
print(flags, bit.rshift(0x80, 3), bit.bxor(5, 3))
~~~

## Read app data

~~~text
game_data_dir() -> string
list_dir([path]) -> table
file_exists(path) -> boolean
read_file(path, [max_bytes]) -> string
~~~

Paths are relative to the game data root or absolute under an allowed app root. Entries have name, dir and size. read_file returns binary data. Invalid paths or denied reads can raise errors.

**On failure** Check the path, format or response before consuming the result.

### Example

~~~lua
print(game_data_dir())
for _,entry in ipairs(list_dir()) do
  if not entry.dir and file_exists(entry.name) then
    print(entry.name, #read_file(entry.name,64))
    break
  end
end
~~~

)BNM";
    if (topic == "memory" || topic == "mem_read" || topic == "mem_write" || topic == "mem_nop") return R"BNM(# Memory

## memory.read*

~~~text
memory.read8/16/32/64(addr) -> number | nil
memory.read_float(addr)   memory.read_double(addr)
memory.read_bytes(addr, length)   memory.read_string(addr, [max])
memory.read_floats(addr, count)
~~~

Raw reads by address. Reads probe the memory first and return nil when it is unreadable. Integer reads are signed. 64-bit values pass through doubles, so precision stops at 2^53.

`read_bytes` returns up to 65536 bytes as a Lua string. `read_string` reads a C string up to a zero byte, default max 256. `read_floats` returns `{v1, v2, ...`} for up to 1000000 values.

**On failure** Check range and permissions. Use ptr for large addresses.

### Example

~~~lua
local hp = memory.read32(0x7ABC1230)
local name = memory.read_string(0x7ABC1240, 64)
local raw = memory.read_bytes(0x7ABC1250, 12)
local x, y, z = string.unpack("<fff", raw)
local samples = memory.read_floats(array.addr + 0x20, 48000)
print(hp, name, x, y, z, samples and #samples)
~~~

## memory.write*

~~~text
memory.write8/16/32/64(addr, value)
memory.write_float(addr, v)   memory.write_double(addr, v)
memory.write_bytes(addr, data)   memory.write_floats(addr, values) -> number
~~~

Raw writes. Writes do not probe the address, so a bad address crashes the game. `write_bytes` takes up to 65536 bytes. `write_floats` takes a table of numbers or a binary string whose length is a multiple of 4. It is one memcpy, so 40000 floats take microseconds.

**On failure** Check range and permissions. Use ptr for large addresses.

### Example

~~~lua
memory.write_float(0x7ABC1234, 99.5)
memory.write_floats(0x7ABC1234, { 0.5, 1, -1, 0.25 })
memory.write_bytes(0x7ABC1250, string.pack("<fff", 1, 2, 3))
~~~

## memory.nop

~~~text
memory.nop(addr, length) -> boolean
~~~

Fills whole instructions with ARM64 NOPs, 1 to 1024 bytes. It makes the page writable and clears the instruction cache. The length is a multiple of 4.

**On failure** Check range and permissions. Use ptr for large addresses.

### Example

~~~lua
local ok = memory.nop(0x7ABC2000, 8)
print(ok)
~~~

)BNM";
    if (topic == "reflection" || topic == "find_search" || topic == "list_assemblies" || topic == "ref_list" || topic == "enums") return R"BNM(# Reflection

## find_classes / find_methods / find_fields

~~~text
find_classes(text, [path, limit]) -> table, truncated
find_methods(text, [path, limit])   find_fields(...)   find_properties(...)   find_members(...)
~~~

Search across every loaded assembly. `path` filters as `assembly/namespace/class`, each part a partial case-insensitive match. `limit` defaults to 200 with a maximum of 5000. The search text may be `Class::member` or `Class.member` to scope by class. The second return value is true when the list hit the limit.

`find_classes` returns class references. The other functions return hits with `kind, name, type, params, class, namespace, assembly, static, address`. Pass a table with cursor and scan_budget to continue a large query. A page can be empty before a match.

**On failure** Check spelling, assembly and stripped metadata.

### Example

~~~lua
local classes = find_classes("Player")
print(#classes)

for _, m in ipairs(find_methods("Damage", "assembly-csharp")) do
  print(m.class .. "." .. m.name .. "(" .. m.params .. ") : " .. m.type .. " @ " .. hex(m.address))
end

local hits, truncated = find_fields("health::", nil, 50)
print(#hits, truncated)
~~~

## list_assemblies / list_classes / dump_class

~~~text
list_assemblies() -> table
list_classes([path, limit]) -> table
dump_class(name) -> string
~~~

`list_assemblies` returns the loaded assembly names. `list_classes` returns classes under a path filter, default limit 2000. `dump_class` returns one class as C#-shaped text, with fields, properties and method signatures.

**On failure** Check spelling, assembly and stripped metadata.

### Example

~~~lua
for _, name in ipairs(list_assemblies()) do print(name) end
print(#list_classes("assembly-csharp"))
print(dump_class("UnityEngine.GameObject"))
~~~

## ref:list_methods / list_fields / list_members

~~~text
ref:list_methods([filter, inherited])   ref:list_fields(...)   ref:list_properties(...)   ref:list_members(...)
ref:list_parents()   ref:list_interfaces()   ref:list_nested()   ref:class_info()   ref:dump()
~~~

Per-class reflection on any reference. `filter` is a case-insensitive substring and `inherited` includes parent classes. `list_properties` hits carry `getter` and `setter` booleans. For a struct, offset counts bytes from the payload, boxed_offset includes the object header and size is the field width. A class reference alone has no live instance address.

**On failure** Check spelling, assembly and stripped metadata.

### Example

~~~lua
local health = find_class("PlayerHealth")
for _, m in ipairs(health:list_methods("damage", true)) do
  print(m.class, m.name, m.params)
end
for _, p in ipairs(health:list_properties()) do
  print(p.name, p.getter, p.setter)
end
print(health:class_info())
print(health:dump())
~~~

## enum_values / enum_name

~~~text
enum_values(class) -> table
enum_name(class, value) -> string | nil
~~~

`enum_values` returns `{Name = value`} for every constant. `enum_name` turns a number back into the constant name.

**On failure** Check spelling, assembly and stripped metadata.

### Example

~~~lua
local platform = enum_values("UnityEngine.RuntimePlatform")
print(platform.Android, enum_name("UnityEngine.RuntimePlatform", 13))
~~~

)BNM";
    if (topic == "arrays" || topic == "to_table" || topic == "make_array" || topic == "make_byte_array" || topic == "array_set") return R"BNM(# Arrays and lists

## to_table

~~~text
to_table(object) -> table | nil
~~~

Index a managed array or List<T> from 0. Use # for length. pairs and ipairs yield keys from 0. to_table copies up to 65536 entries to a 1-based Lua table. A null element becomes nil. Use the original length when a table has holes.

**On failure** Use a managed array or List<T>. The copy limit is 65536 entries. Read larger collections by index.

### Example

~~~lua
local a = make_array("System.Byte", {7, 9})
print(a[0], #a, to_table(a)[1])
for i,v in ipairs(a) do print(i,v) end
~~~

## make_array

~~~text
make_array(element_class, [lua_table]) -> reference
~~~

Creates a real IL2CPP array. Floats keep their fraction, strings become managed strings, references copy the pointer, structs copy from a boxed struct or a raw address and nil zeroes the slot. Omit the table for an empty array.

**On failure** Check the element class and each value. Table input supports up to 1,000,000 elements. make_byte_array accepts binary strings up to 16 MiB. General array helpers are limited to 1,000,000 elements and 16 MiB of payload.

### Example

~~~lua
local arr = make_array("System.Single", { 0.5, 1, -1, 0.25 })
print(table.concat(to_table(arr), " "))

local names = make_array("System.String", { "a", "b", "c" })
~~~

## make_byte_array / make_float_array

~~~text
make_byte_array(data) -> reference
make_float_array(values) -> reference
~~~

`make_byte_array` builds a `byte[]` from a Lua string (binary safe) or a table of numbers. `make_float_array` builds a `float[]` from a table of numbers or a binary string of little-endian 4-byte floats.

**On failure** Check the element type, length and bounds. Invalid array metadata or a mismatched write can fail.

### Example

~~~lua
local bytes = make_byte_array(fs.read("icon.png"))
local floats = make_float_array({ 0, 0.5, 1 })
print(#to_table(floats))
~~~

## array_set / array_set_floats / array_to_string

~~~text
array_set(arr, table, [offset]) -> number
array_set_floats(arr, values, [offset]) -> number
array_to_string(arr) -> string
~~~

`array_set` writes a table into an existing array and returns how many values it wrote. `array_set_floats` is the fast float refill. `array_to_string` returns the raw little-endian bytes of a numeric or bool array, which is handy for `fs.write` and `memory.write_floats`.

**On failure** Check the element type, length and bounds. Invalid array metadata or a mismatched write can fail.

### Example

~~~lua
local arr = make_array("System.Single", { 0, 0, 0, 0 })
print(array_set_floats(arr, { 1, 2 }, 1))

fs.write("sine.bin", array_to_string(arr))
local copy = make_float_array(fs.read("sine.bin"))
~~~

)BNM";
    if (topic == "xr" || topic == "xr_available" || topic == "xr_features" || topic == "xr_haptics") return R"BNM(# XR input

## xr.is_available

~~~text
xr.is_available() -> boolean
~~~

Reads `UnityEngine.XR.InputDevices`, so the game needs to run Unity XR. A missing device gives false, 0 or `vec2(0, 0)` instead of an error.

**On failure** Check xr.is_available() and controller side.

### Example

~~~lua
if not xr.is_available() then
  print("no xr devices")
end
~~~

## xr.get_bool_feature / get_float_feature / get_vector2_feature

~~~text
xr.get_bool_feature(name, side) -> boolean
xr.get_float_feature(name, side) -> number
xr.get_vector2_feature(name, side) -> vector
~~~

`side` is `"left"` or `"right"` (only the first letter matters). Feature names ignore case, underscores and spaces, so `grip_button`, `GripButton` and `"grip button"` are the same. An unknown feature raises an error. On Quest-style controllers `primary_button` is A or X and `secondary_button` is B or Y.

Kind |  | Names
--- | --- | ---
Bool |  | primary_button, primary_touch, secondary_button, secondary_touch, grip_button, trigger_button, menu_button, primary_2d_axis_click, primary_2d_axis_touch, secondary_2d_axis_click, secondary_2d_axis_touch
Float |  | trigger, grip
Vector2 |  | primary_2d_axis, secondary_2d_axis

**On failure** Check xr.is_available() and controller side.

### Example

~~~lua
every(0.05, function()
  local grip = xr.get_float_feature("grip", "right")
  local stick = xr.get_vector2_feature("primary_2d_axis", "left")
  if xr.get_bool_feature("primary_button", "right") then
    print("A pressed", grip, stick.x, stick.y)
  end
end)
~~~

## xr.send_haptic_impulse

~~~text
xr.send_haptic_impulse(side, amplitude, duration) -> boolean
~~~

Sends a haptic impulse on channel 0. Amplitude runs from 0 to 1, duration is in seconds. It returns whether the device accepted it.

**On failure** Check xr.is_available() and controller side.

### Example

~~~lua
if xr.get_bool_feature("grip_button", "left") then
  xr.send_haptic_impulse("left", 0.5, 0.1)
end
~~~

)BNM";
    if (topic == "audio" || topic == "audio_formats" || topic == "audio_load" || topic == "audio_play" || topic == "audio_mic") return R"BNM(# Audio

## audio.formats / audio.decode

~~~text
audio.formats() -> table
audio.decode(path_or_bytes) -> table | nil, error
~~~

The mod decodes wav, ogg and mp3 natively. Every audio function takes a workspace path or the raw bytes of the whole file. Decoded output caps at 32 million samples.

`audio.decode` returns `{data, rate, channels, frames`}. `data` is a binary Lua string of interleaved little-endian float32 samples.

**On failure** Check the codec and the returned error before using a clip.

### Example

~~~lua
print(table.concat(audio.formats(), " "))

local decoded, err = audio.decode("Custom_Sounds/test.wav")
if decoded then
  print(decoded.rate, decoded.channels, decoded.frames)
else
  print(err)
end
~~~

## audio.load

~~~text
audio.load(path_or_bytes, [name]) -> clip | nil, error
~~~

Creates a real `UnityEngine.AudioClip` filled with the decoded samples. It posts to the main thread and waits up to 10 seconds. During a startup freeze it errors with a timeout message, so run it after `on_game_start` or from the console.

**On failure** Check the codec and the returned error before using a clip.

### Example

~~~lua
local clip, err = audio.load("Custom_Sounds/test.wav", "test")
if not clip then print("load failed", err) end
~~~

## audio.play / audio.stop

~~~text
audio.play(clip, [options]) -> handle | nil, error
audio.stop(handle) -> boolean, error
~~~

Plays a clip on a new AudioSource. The handle is `{clip, src, go`}.

Option | Type | Notes
--- | --- | ---
volume | number | Default 1
loop | boolean | Default false
spatial_blend | number | Default 0, which is 2D
parent | reference | GameObject to attach the source to

**On failure** Check the codec and the returned error before using a clip.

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

## audio.route_to_mic / restore_mic

~~~text
audio.route_to_mic(clip, [loop]) -> boolean, error
audio.restore_mic() -> boolean, error
~~~

Plays the clip into the game voice recorder. This works on Gorilla Tag-style builds that have `GorillaTagger.Instance.myRecorder`. Other games get an error message instead of a crash.

**On failure** Check the codec and the returned error before using a clip.

### Example

~~~lua
local clip = audio.load("Custom_Sounds/horn.wav")
local ok, err = audio.route_to_mic(clip, false)
if not ok then print(err) end

after(4, function() audio.restore_mic() end)
~~~

)BNM";
    if (topic == "utilities" || topic == "dev_info" || topic == "dev_flags" || topic == "dev_guard" || topic == "dev_misc" || topic == "timescale" || topic == "prelude" || topic == "create_primitive") return R"BNM(# Dev and utilities

## dev.info

~~~text
dev.info() -> table
~~~

Returns `{tasks, main_tasks, debug_pcall, guard_calls, tick_hook, main_pumping, worker, on_main_thread`}. `on_main_thread` is the cheapest way to check which thread you are on.

**On failure** Check runtime state and argument types.

### Example

~~~lua
local info = dev.info()
print(info.tasks, info.tick_hook, info.main_pumping, info.on_main_thread)
~~~

## dev.debug_pcall / main_tasks / guard_calls

~~~text
dev.debug_pcall([on]) -> boolean
dev.main_tasks([on]) -> boolean
dev.guard_calls([on]) -> boolean
~~~

Each one gets or sets a flag. `debug_pcall` logs protected-call failures. `main_tasks` schedules tasks on the Unity main thread when the dispatcher is available. `guard_calls` is a compatibility flag (off by default); changing it does not install native crash recovery.

**On failure** Check runtime state and argument types.

### Example

~~~lua
dev.debug_pcall(true)
dev.main_tasks(true)
print(dev.guard_calls())
~~~

## dev.guard

~~~text
dev.guard(fn, ...) -> ok, result_or_error
~~~

Runs `fn` in a protected Lua coroutine without allowing yields. Ordinary Lua errors return `false` and an error. This does not catch native faults and does not make an invalid IL2CPP call safe. Execution stops on the caller’s deadline.

**On failure** Check runtime state and argument types.

### Example

~~~lua
local ok, result = dev.guard(function()
  error("fixture error")
end)
if not ok then print("Lua error", result) end
~~~

## dev.self_test / log_path / log_clear

~~~text
dev.self_test() -> table
dev.log_path() -> string
dev.log_clear()
~~~

`self_test` runs array and float integrity checks against the real IL2CPP heap. `log_path` returns the device log file path and `log_clear` empties it.

**On failure** Check runtime state and argument types.

### Example

~~~lua
print(dev.log_path())
dev.log_clear()
local report = dev.self_test()
print(json.encode(report))
~~~

## set_timescale / get_timescale

~~~text
set_timescale(value)
get_timescale() -> number
~~~

Reads and writes `Time.timeScale`.

**On failure** Check runtime state and argument types.

### Example

~~~lua
set_timescale(0.5)
print(get_timescale())
~~~

## Prelude globals

~~~text
game_object   unity_object   time   shader   quaternion   mathf   physics   force_mode   primitive_type
~~~

Defined before every script. `game_object` is `UnityEngine.GameObject`, `unity_object` is `UnityEngine.Object`, `time` is `UnityEngine.Time`, `shader` is `UnityEngine.Shader`, and `quaternion`, `mathf` and `physics` are the matching UnityEngine classes.

Name | Type | Values
--- | --- | ---
force_mode | table | force = 0, impulse = 1, velocity_change = 2, acceleration = 5
primitive_type | table | sphere = 0, capsule = 1, cylinder = 2, cube = 3, plane = 4, quad = 5

**On failure** Check runtime state and argument types.

### Example

~~~lua
print(time.frameCount, time.deltaTime)
local object = game_object.Find("Player")
body:AddForce(vec3(0, 5, 0), force_mode.impulse)
~~~

## create_primitive / find_shader

~~~text
create_primitive(kind, [color], [shader_name]) -> reference
find_shader([name]) -> reference | nil
~~~

`create_primitive` calls `GameObject.CreatePrimitive` and applies a shader and color. `find_shader` with a name calls `shader.Find(name)`. Without a name it tries `Standard`, `GorillaTag/UberShader`, `Universal Render Pipeline/Lit` and `Unlit/Color` and returns the first hit.

**On failure** Check runtime state and argument types.

### Example

~~~lua
local cube = create_primitive(primitive_type.cube, color(1, 0, 0, 1), "Unlit/Color")
cube.transform.position = vec3(0, 2, 0)
cube:destroy(5.0)

print(find_shader())
~~~

)BNM";
    if (topic == "signal" || topic == "signal_overview" || topic == "signal_cameras" || topic == "signal_lifecycle" || topic == "signal_render_texture_encoder" || topic == "signal_push" || topic == "signal_input" || topic == "signal_http" || topic == "native_camera" || topic == "readback_state") return R"BNM(# Signal

## Signal overview

~~~text
signal.*
~~~

Signal displays the encoded camera stream in the explorer page and forwards keyboard and mouse input to Lua callbacks. The H.265 examples use one capture workflow: Lua creates a Camera and RenderTexture, calls Camera.Render() on the configured Unity main-thread tick, and sends the RenderTexture to the MediaCodec encoder. `signal_stream_ws_h265.lua` mirrors the selected game camera. `freecamera_h265.lua` uses the same encoder sequence with a detached free camera. `freecamera.lua` remains the legacy Lua JPEG example. Run one capture script at a time. See the Examples tab.

**On failure** Check the main thread, selected camera and camera_status().

### Example

~~~lua
local cameras = signal.cameras()
for _, camera in ipairs(cameras) do
  print(camera.id, camera.name, camera.enabled, camera.is_main)
end
~~~

## signal.cameras / refresh_cameras / camera_diagnostics

~~~text
signal.cameras([include_inactive]) -> table
signal.refresh_cameras([include_inactive]) -> table
signal.camera_diagnostics() -> table
~~~

`cameras` lists cameras with `id, name, enabled, active, depth, target_width, target_height, is_main`. `refresh_cameras` forces a rescan and returns the same table. `camera_diagnostics` returns scan counters, which helps when the list comes back empty.

**On failure** Check the main thread, selected camera and camera_status().

### Example

~~~lua
local cameras = signal.refresh_cameras(true)
if #cameras == 0 then
  print(json.encode(signal.camera_diagnostics()))
end
~~~

## Signal encoder lifecycle

~~~text
signal.set_codec(name)
signal.stop_camera() -> true
signal.camera_status() -> table
~~~

Selects H.264 or H.265 for the next RenderTexture encoder start. `stop_camera` stops the active encoder. `camera_status` reports the encoder state, selected codec, input mode, submitted and dropped frames, and the last error. These calls should run on the Unity main thread.

**On failure** Check the main thread, selected camera and camera_status().

### Example

~~~lua
signal.set_codec("h265")
local status = signal.camera_status()
print(status.codec, status.encoder_ready, status.encoder_state, status.error)
~~~

## signal.start_render_texture_encoder / push_rgba

~~~text
signal.start_render_texture_encoder(render_texture, [width], [height], [fps], [bitrate]) -> "texture" | "async_buffer" | "buffer"
signal.push_rgba(data, width, height) -> boolean
~~~

Uses a Lua-created RenderTexture as the MediaCodec source. GLES3 returns `texture` and sends the texture to the encoder surface. Other graphics APIs return `buffer`; read raw RGBA from the Texture2D and call `signal.push_rgba`. Pass a binary string with exactly width × height × 4 bytes or a live UnityEngine.Color32[] from GetPixels32 on the main thread. Select H.265 first with `signal.set_codec("h265")`. Both H.265 examples use this path without JPEG encoding.

**On failure** Check the main thread, selected camera and camera_status().

### Example

~~~lua
signal.set_codec("h265")
local render_texture = find_class("UnityEngine.RenderTexture"):new(640, 360, 24)
render_texture:Create()
local mode = signal.start_render_texture_encoder(render_texture, 640, 360, 30, 4000000)
print(mode)
~~~

## signal.push_frame

~~~text
signal.push_frame(data, [content_type]) -> frame_id
~~~

Submits one finished JPEG or PNG frame, from 1 byte to 8 MiB. Only the newest frame is kept, old frames are replaced. Send frames with this call and never with one HTTP request per frame.

**On failure** Check the main thread, selected camera and camera_status().

### Example

~~~lua
local jpeg = fs.read("frame.jpg")
local id = signal.push_frame(jpeg, "image/jpeg")
print(id)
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

**On failure** Check the main thread, selected camera and camera_status().

### Example

~~~lua
local held = {}

signal.keyboard(function(key, state, event)
  held[event.code or key] = state == "down" or nil
end)

signal.mouse_move(function(dx, dy)
  print("look", dx, dy)
end)

signal.mouse_down(function(button, event)
  print("button", button, event.x, event.y)
end)

signal.keyboard(nil)
~~~

## Signal HTTP and WebSocket

~~~text
/api/signal/*
~~~

All routes live on the explorer port, 4192. The WebSocket listens on the explorer port plus one, 4193. The first WebSocket client is the controller and the others are view-only, up to 8 clients. For USB forwarding, forward both ports.

Route | Method | Purpose
--- | --- | ---
GET /api/signal/status | GET | Latest frame id, size, age and queued input count
GET /api/signal/stream | GET | H.264/H.265 packets in the chunked SGN1 stream; the active codec is included in each packet header
GET /api/signal/video?after=ID | GET | One H.264/H.265 packet, 204 when none; response headers include codec, dimensions, PTS and keyframe state
POST /api/signal/frame | POST | Upload one JPEG or PNG, up to 8 MiB
GET /api/signal/frame?after=ID | GET | Newest custom frame, waits up to 900 ms, 204 when none
POST /api/signal/input | POST | JSON {"events":[{"type":"key_down","key":"W","code":"KeyW"}]}, up to 128 events
ws://DEVICE_IP:4193/api/signal/ws | WS | Binary image frames out, JSON input in

**On failure** Check the main thread, selected camera and camera_status().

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

**On failure** Check the main thread, selected camera and camera_status().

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
print(signal.readback_pending())
~~~

)BNM";
    if (topic == "web" || topic == "web_signal") return R"BNM(# Web server

## Host a page on your network

~~~text
web.start([port, html, bind, signal_video]) -> url
web.asset(path, bytes, mime)
web.url() -> url or nil
web.poll() -> string or nil
web.publish(text)
web.stop()
~~~

Serve a full HTML document or a fragment without a camera. The default is port 4194, bind address `0.0.0.0`, video disabled. Open the full printed URL from another device on the same permitted network. If the reported IP belongs to another interface, replace just the host with the phone's Wi-Fi IPv4 address. The bind address is not the browser address.

The server uses unencrypted HTTP. Anyone with the random URL can access the page and its controls. Use only a trusted network. Bind to `127.0.0.1` for local use. True and false also select all interfaces and loopback respectively. One server per Lua runtime. Stop, Reset, workspace restart or process exit closes it.

Use relative paths like `style.css`. Only explicitly published assets are served, never the workspace directory. For example, use `web.asset("icon.png", assert(fs.read("icon.png")), "image/png")` after start. Files stay in memory until replaced or stopped. Browser scripts, styles and images may use the same origin. External resources are restricted.

The injected browser helper `web.send(value)` posts a string or JSON. Lua receives strings with `web.poll()`. Only process known actions. `web.onstate` receives the latest published text when it changes. Events are FIFO, up to 128 messages of 16 KiB each. State is limited to 256 KiB. The downloadable counter example works without Unity camera access.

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
print(url)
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
print(web.start(4194,"<h2>Live</h2>","127.0.0.1",true))
~~~

)BNM";
    if (topic == "highlight") return R"BNM(# Scene bounds

## Scene bounds

~~~text
highlight.object(game_object_or_component) -> count
highlight.box(qualified_type, [name_contains, limit, assembly]) -> count
highlight.settings([options]) -> settings
highlight.get_settings() -> settings
highlight.stop()
~~~

No script needed. In Scene Viewer select an object and click Highlight. In Assemblies open a class and click Highlight for up to 64 active instances, or use Instances and click Highlight beside one row. Clear highlight removes the current selection. Each new selection replaces the last. Plain managed classes without scene objects cannot be marked.

On the Unity main thread, mark active objects with orange LineRenderers. The first Renderer, Collider or child Renderer supplies world bounds. Otherwise a 30 cm marker indicates the transform origin. The renderer prefers GUI/Text Shader with white texture and render queue 4000 for through-wall debug bounds. Other included shaders are fallbacks and may be depth-tested. In Settings > Highlight change the width multiplier, start/end width, color and opacity, then Apply. The browser remembers applied preferences and sends them before every new highlight. Active lines update without recreation. Lua settings accepts snake_case and camelCase keys, with width multiplier 0.1–10, widths 0–2 and RGBA channels 0–1.

Search in Object Explorer, filter by name, then click 3D box. Clear boxes removes them. The default limit is 16 and the maximum is 64. Up to four markers refresh per 50 ms tick. Repeat the search after spawning new objects. Tools can save a search, copy Lua or compare name counts across snapshots. Copy TSV uses the currently filtered results.

[Download examples/highlight.lua](https://silenterased.github.io/BNMExplorer/examples/highlight.lua)

### Example

~~~lua
assert(is_main_thread(), "Run on the Unity main thread")
highlight.settings({width_multiplier=1,start_width=0.025,end_width=0.025,start_color=color(1,0.47,0.12,1),end_color=color(1,0.47,0.12,1)})
local count = highlight.box("UnityEngine.GameObject","RocketShip_Prefab",1)
print("Visible boxes",count)
~~~

)BNM";
    if (topic == "textures") return R"BNM(# Texture assets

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
print("Icon",texture.width,texture.height)
local function set_icon(raw_image)
    assert(raw_image and is_valid(raw_image), "Provide a live UnityEngine.UI.RawImage")
    raw_image.texture = texture
end
return set_icon
~~~

)BNM";
    if (topic == "examples" || topic == "ex_freecam" || topic == "ex_stream_h265" || topic == "ex_freecam_h265" || topic == "ex_signal_input" || topic == "ex_unpack" || topic == "ex_memory_struct" || topic == "ex_hook" || topic == "ex_http_json" || topic == "ex_audio" || topic == "ex_cube" || topic == "ex_scan" || topic == "ex_reflect" || topic == "grip") return R"BNM(# Examples

## Free camera (freecamera.lua)

~~~text
examples/freecamera.lua
~~~

Flies a detached camera with W/A/S/D and the mouse and streams it to the Signal tab. Run it from the Lua Workspace, open the Signal tab and click the picture to lock the pointer.

It creates its own `signal_capture_camera` object, starts at the pose of the source camera and never touches the player camera. Input comes from `signal.keyboard` and `signal.mouse_move`. It uses the Lua JPEG path, so it needs a main-thread tick hook and does not work on URP or HDRP. It calls `cancel_all()` at start, so do not run it next to a mod menu that relies on scheduled tasks.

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

[Download examples/freecamera.lua](https://silenterased.github.io/BNMExplorer/examples/freecamera.lua)

## H.265 stream example (signal_stream_ws_h265.lua)

~~~text
examples/signal_stream_ws_h265.lua
~~~

Mirrors the selected game camera using the same Lua-created Camera and RenderTexture sequence as the working free-camera example. It uses H.265 MediaCodec, a main-thread tick, and either direct texture input on GLES3 or RGBA buffer submission on other graphics APIs. Configure resolution, FPS, bitrate, source camera ID or source camera name at the top. There are no alternate capture modes.

[Download examples/signal_stream_ws_h265.lua](https://silenterased.github.io/BNMExplorer/examples/signal_stream_ws_h265.lua)

## H.265 free camera (freecamera_h265.lua)

~~~text
examples/freecamera_h265.lua
~~~

Creates a Lua Camera and RenderTexture and feeds MediaCodec without JPEG. GLES3 uses direct texture input; other graphics APIs use RGBA buffers and YUV420 conversion. Controls: W/A/S/D, Space/E, Ctrl/Q, Shift, mouse look and R to reset.

[Download examples/freecamera_h265.lua](https://silenterased.github.io/BNMExplorer/examples/freecamera_h265.lua)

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
  print(id, state)
end)

signal.mouse_move(function(dx, dy)
  if held["ShiftLeft"] then
    print("look delta", dx, dy)
  end
end)

signal.mouse_wheel(function(dx, dy)
  print("wheel", dy)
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
print(hex(magic), count)

for i = 1, count do
  local id, score, name
  id, score, name, pos = string.unpack("<I4fs", data, pos)
  print(i, id, score, name)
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
print(x, y, z)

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
  print("fast bodies", fast)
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
  print(class.full_name)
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
    if (topic == "" || topic == "index") return R"BNM(# LuaBNM

Use lua_api_docs with a topic id or read the Markdown below.

- [start](https://silenterased.github.io/BNMExplorer/api/start.md) — Getting started
- [menus](https://silenterased.github.io/BNMExplorer/api/menus.md) — Menus and placement
- [probe](https://silenterased.github.io/BNMExplorer/api/probe.md) — Active scripts
- [core](https://silenterased.github.io/BNMExplorer/api/core.md) — Core and values
- [vectors](https://silenterased.github.io/BNMExplorer/api/vectors.md) — Vectors and colors
- [classes](https://silenterased.github.io/BNMExplorer/api/classes.md) — Classes and members
- [scene](https://silenterased.github.io/BNMExplorer/api/scene.md) — Scene
- [scheduler](https://silenterased.github.io/BNMExplorer/api/scheduler.md) — Scheduler
- [hooks](https://silenterased.github.io/BNMExplorer/api/hooks.md) — Hooks
- [files](https://silenterased.github.io/BNMExplorer/api/files.md) — Network and data
- [memory](https://silenterased.github.io/BNMExplorer/api/memory.md) — Memory
- [reflection](https://silenterased.github.io/BNMExplorer/api/reflection.md) — Reflection
- [arrays](https://silenterased.github.io/BNMExplorer/api/arrays.md) — Arrays and lists
- [xr](https://silenterased.github.io/BNMExplorer/api/xr.md) — XR input
- [audio](https://silenterased.github.io/BNMExplorer/api/audio.md) — Audio
- [utilities](https://silenterased.github.io/BNMExplorer/api/utilities.md) — Dev and utilities
- [signal](https://silenterased.github.io/BNMExplorer/api/signal.md) — Signal
- [web](https://silenterased.github.io/BNMExplorer/api/web.md) — Web server
- [highlight](https://silenterased.github.io/BNMExplorer/api/highlight.md) — Scene bounds
- [textures](https://silenterased.github.io/BNMExplorer/api/textures.md) — Texture assets
- [examples](https://silenterased.github.io/BNMExplorer/api/examples.md) — Examples

[All topics](https://silenterased.github.io/BNMExplorer/llms-full.txt)
)BNM";
    return nullptr;
}
