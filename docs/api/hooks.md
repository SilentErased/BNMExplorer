# Hooks

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/hook_method)

Check callback lifetime and cleanup in your own debug build. A missing method or unsupported signature can prevent registration.

## hook_method

~~~text
hook_method(class_name, method_name, selector, callback, [assembly_name]) -> hook_id
~~~

Installs a native hook on a compiled IL2CPP method. The Lua callback runs synchronously on the thread that calls the hooked method. Lua state access is serialized with a mutex, so hooks and the console never run at the same time. A Lua error inside a callback prints `[Hook N Class::Method] text` and the original method runs.

The selector picks the overload: a number is the exact parameter count (not counting self), a string is a signature such as `"float,string"` with short type names, and nil is only valid when exactly one overload exists. When several overloads match, the error lists every candidate.

Instance methods get `self` first and then the declared parameters. Statics get only their parameters. Re-entry and lock contention skip Lua and forward to the original. Inspect hook counters. Repeated errors or overruns can disable callbacks. The 8 ms Lua budget is cooperative.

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

For a void method, return `true` or `"original"` to also run the original, and `false` or nil to skip it. For a non-void method, return nil or `"original"` to run the original, or a compatible value to replace the result: numbers for numeric and enum returns, strings for string returns, references or strings for object returns, vec tables for Vector and Color returns. `HOOK_NULL` is a null reference for string and object returns.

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

- At most 16 parameters, and everything must fit the ARM64 calling convention registers (8 integer including self, 8 float). Stack arguments are rejected.
- Struct parameters by value, generic methods and abstract bodies are rejected.
- Slot budget: 256 hooks for word-sized returns (numbers, bools, enums, strings, objects, void), 48 hooks for float, double, Vector2/3/4 and Color returns.
- Hooking the same address again replaces the callback and resets its call counter.

### Reference table

Declared type | Lua value | Notes
--- | --- | ---
Boolean, integer, enum | number | Callback receives numbers
String | string | Lua string
Object | reference | nil for null
float, double | number |
Vector2/3/4, Color | vec table |
ref / out | address | Use memory.read* and memory.write*

**On failure** Check the target signature, installation state and hook id.

## unhook_method / unhook_all_methods

~~~text
unhook_method(hook_id) -> boolean
disable_method_hook(hook_id) -> boolean
unhook_all_methods() -> number
has_method_hook(hook_id) -> boolean
~~~

`unhook_method` disables the callback. The trampoline stays installed and forwards to the original method. `disable_method_hook` is an alias. `unhook_all_methods` disables every active callback and returns how many there were. `has_method_hook` says whether a hook id is still active.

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

`hook_list` returns an array of `{id, name, active, calls`}. `get_hook` returns `{id, name, active, calls, is_static, param_count, return_type, address`} for one hook, or nil. Check skipped for callbacks that could not run. Re-entry and a busy runtime can cause skips.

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

Only valid inside a hook callback. It calls the original method and returns its result. With no arguments it forwards the current arguments unchanged. Pass replacements for any prefix of the arguments to change them.

### Example

~~~lua
hook_method("PlayerHealth", "TakeDamage", "float", function(self, amount)
  local result = hook_original(self, amount * 0.5)
  print("original returned", result)
  return result
end)
~~~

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

