# Active scripts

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

