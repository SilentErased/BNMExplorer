# Reflection

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/find_search)

Start with the loaded assemblies. Narrow the results by namespace, then compare the parameter lists of methods with the same name.

## find_classes / find_methods / find_fields

~~~text
find_classes(text, [path, limit]) -> table, truncated
find_methods(text, [path, limit])   find_fields(...)   find_properties(...)   find_members(...)
~~~

Search across every loaded assembly. `path` filters as `assembly/namespace/class`, each part a partial case-insensitive match. `limit` defaults to 200 with a maximum of 5000. The search text may be `Class::member` or `Class.member` to scope by class. The second return value is true when the list hit the limit.

`find_classes` returns class references. The other functions return hits with `kind, name, type, params, class, namespace, assembly, static, address`. Pass a table with cursor and scan_budget to continue a large query. A page can be empty before a match.

### Example

~~~lua
local classes = find_classes("Player")
print(#classes) -- Number of matching classes

for _, m in ipairs(find_methods("Damage", "assembly-csharp")) do
  print(m.class .. "." .. m.name .. "(" .. m.params .. ") : " .. m.type .. " @ " .. hex(m.address))
end

local hits, truncated = find_fields("health::", nil, 50)
print(#hits, truncated)
~~~

**On failure** Check spelling, assembly and stripped metadata.

## list_assemblies / list_classes / dump_class

~~~text
list_assemblies() -> table
list_classes([path, limit]) -> table
dump_class(name) -> string
~~~

`list_assemblies` returns the loaded assembly names. `list_classes` returns classes under a path filter, default limit 2000. `dump_class` returns one class as C#-shaped text, with fields, properties and method signatures.

### Example

~~~lua
for _, name in ipairs(list_assemblies()) do print(name) end
print(#list_classes("assembly-csharp")) -- Class count for this assembly
print(dump_class("UnityEngine.GameObject"))
~~~

**On failure** Check spelling, assembly and stripped metadata.

## ref:list_methods / list_fields / list_members

~~~text
ref:list_methods([filter, inherited])   ref:list_fields(...)   ref:list_properties(...)   ref:list_members(...)
ref:list_parents()   ref:list_interfaces()   ref:list_nested()   ref:class_info()   ref:dump()
~~~

Per-class reflection on any reference. `filter` is a case-insensitive substring and `inherited` includes parent classes. `list_properties` hits carry `getter` and `setter` booleans. For a struct, offset counts bytes from the payload, boxed_offset includes the object header and size is the field width. A class reference alone has no live instance address.

### Example

~~~lua
local health = find_class("PlayerHealth")
for _, m in ipairs(health:list_methods("damage", true)) do
  print(m.class, m.name, m.params)
end
for _, p in ipairs(health:list_properties()) do
  print(p.name, p.getter, p.setter) -- Property name and its available accessors
end
print(health:class_info())
print(health:dump())
~~~

**On failure** Check spelling, assembly and stripped metadata.

## enum_values / enum_name

~~~text
enum_values(class) -> table
enum_name(class, value) -> string | nil
~~~

`enum_values` returns `{Name = value`} for every constant. `enum_name` turns a number back into the constant name.

### Example

~~~lua
local platform = enum_values("UnityEngine.RuntimePlatform")
print(platform.Android, enum_name("UnityEngine.RuntimePlatform", 13)) -- 13  Android
~~~

**On failure** Check spelling, assembly and stripped metadata.

