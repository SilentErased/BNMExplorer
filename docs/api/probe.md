# Probe - inspect active scripts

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

