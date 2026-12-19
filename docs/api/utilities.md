# Dev and utilities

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

Each one gets or sets a flag. `debug_pcall` logs every `pcall` failure. `main_tasks` runs scheduler tasks on the main thread. `guard_calls` (on by default) wraps IL2CPP method calls in a signal checkpoint, so a segfault inside a call becomes the Lua error `native crash (signal) inside 'Name'; the call was aborted` instead of killing the game. It costs time, so turn it off in hot paths after testing.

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

Runs `fn` in a crash sandbox one level deep. A native segfault inside becomes `ok = false` with a text error. After a caught fault the process is alive but may be unstable, so restart the game before you trust it again.

**On failure** Check runtime state and argument types.

### Example

~~~lua
local ok, result = dev.guard(function()
  return risky_ref:SomeNativeCall()
end)
if not ok then print("survived", result) end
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

