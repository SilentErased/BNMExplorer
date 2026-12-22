# Getting started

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

