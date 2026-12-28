# Dev and utilities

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

