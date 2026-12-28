# Core and values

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

