# Hooks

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

