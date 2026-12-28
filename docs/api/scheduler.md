# Scheduler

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

