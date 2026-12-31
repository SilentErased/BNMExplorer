# Classes and members - properties and accessors

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/find_class)

Resolve a class by its full name. Check the assembly when two namespaces contain the same type. Inspect the declared parameter types before calling an overload.

## find_class

~~~text
find_class(full_name, [assembly_name]) -> class reference
~~~

Looks up a class by its namespace-qualified name. The text after the last dot is the class name and the rest is the namespace. The optional assembly name restricts the lookup, for example `"Assembly-CSharp.dll"`. Results are cached.

A missing class does not raise. The returned reference is invalid, so check it with `is_valid` or `has_class`. Unqualified names can resolve a unique match. Qualify names when assemblies collide.

### Example

~~~lua
local camera = find_class("UnityEngine.Camera")
if is_valid(camera) then
  print(camera.full_name) -- UnityEngine.Camera
end
~~~

## has_class

~~~text
has_class(full_name, [assembly_name]) -> boolean
~~~

True when the class exists in this build right now. Use it up front instead of assuming a class survived stripping.

### Example

~~~lua
if not has_class("UnityEngine.XR.InputDevices") then
  error("this game does not use Unity XR")
end
~~~

## assembly

~~~text
assembly(name):namespace(ns):class(name, [address])
assembly(name):class(full_name, [address])
~~~

Assembly-scoped lookup. A nonzero `address` wraps that address instead of looking the class up.

### Example

~~~lua
local player_class = assembly("Assembly-CSharp.dll"):namespace("GorillaLocomotion"):class("Player")
local same = assembly("Assembly-CSharp.dll"):class("GorillaLocomotion.Player")
~~~

## ref.addr / class_name / full_name

~~~text
ref.addr   ref.class_name   ref.full_name   ref:is_valid()   ref:get_class()
~~~

Special members on every reference.

- `ref.addr` is the object address, 0 for a class reference.

- `ref.class_name` is the short class name, `ref.full_name` the namespace-qualified one.

- `ref:is_valid()` is the method form of `is_valid(ref)`.

- `ref:get_class()` returns the class reference of an instance.

### Example

~~~lua
local cam = scene["Main Camera"]
print(cam.class_name, cam.full_name, hex(cam.addr)) -- Example: Camera  UnityEngine.Camera  0x…
print(cam:get_class().full_name) -- UnityEngine.Camera for a Camera instance
~~~

**On failure** If the object was destroyed, resolve it again before reading its class or members.

## get_field / set_field

~~~text
ref:get_field(name) -> value   ref:set_field(name, value)
~~~

Explicit field access. Fields and properties also read and write as `ref.name`, which is shorter and usually what you want. Use `get_field` and `set_field` when the name collides with a method or a Lua keyword.

For a static property, use `player_class.Instance`. For an instance property, use `player.transform`. If property metadata is missing, LuaBNM looks for a compiled `get_X()` or `set_X(value)` on the same declaring class. This also applies to inherited properties. Exact field and method names take priority over inferred properties. Names are case-sensitive.\n\nAn absent member raises an error. A getter returning nil means the lookup succeeded and the value is null. A read-only property rejects assignments. For indexers or ambiguous setters, call the method explicitly. `get_field` also checks properties and backing fields. `set_field` only writes fields.

### Example

~~~lua
local speed = player:get_field("maxJumpSpeed")
player:set_field("maxJumpSpeed", speed * 2)
player.maxJumpSpeed = speed * 2
~~~

## get_method / method handles

~~~text
ref:get_method(name, [argc_or_signature]) -> handle
~~~

Returns a method bound to the instance of that reference. A class reference gives static handles. A missing method gives an invalid handle, so check it before calling. Cache handles in locals.

Handles are callable directly. The handle also has helper methods. Use a comma-separated signature to select a concrete overload. Prefer a closed method over an open generic. A missing signature raises an error with candidates.

### Example

~~~lua
local menu = scene.find_object("Menu")
if is_valid(menu) then
  local set_active = menu:get_method("SetActive", "System.Boolean")
  print(set_active:get_name(), set_active:get_param_count()) -- SetActive  1
end
~~~

### Rebinding one handle to many objects

~~~lua
local get_name = find_class("UnityEngine.Object"):get_method("get_name", 0)
for _, body in ipairs(find_objects_of_type("UnityEngine.Rigidbody")) do
  get_name:set_instance(body)
  print(get_name())
end
~~~

### Reference table

Member | Returns | Notes
--- | --- | ---
handle(args...) | any | Calls the method, same as handle:invoke
handle:invoke(args...) | any | Calls the method
handle:is_valid() | boolean | False when the method was not found
handle:get_name() | string | Method name
handle:get_param_count() | number | Declared parameter count
handle:get_return_type() | string | Return type name
handle:set_instance(ref_or_nil) | nothing | Checks the live receiver and its class before rebinding. Pass nil to clear it.

**On failure** A missing signature raises a Lua error. Check list_methods and pass the declared parameter types in order.

## ref:new

~~~text
ref:new(...) -> reference
~~~

Constructs an instance of the class and picks the `.ctor` overload by argument count, then by types.

### Example

~~~lua
local texture = find_class("UnityEngine.Texture2D"):new(2, 2, 4, false)
local obj = find_class("UnityEngine.GameObject"):new("my_object")
print(texture.width, obj.name) -- 2  my_object
~~~

## get_component / add_component

~~~text
ref:get_component(type)   ref:add_component(type)   ref:get_component_in_children(type)
~~~

Component lookups on a GameObject or Component reference. The `type` is a full class name string such as `"UnityEngine.Rigidbody"` or a class reference. They return a reference or nil.

### Example

~~~lua
local go = scene["Player"]
local body = go:get_component("UnityEngine.Rigidbody")
if body then body.mass = 5 end

local light = go:add_component("UnityEngine.Light")
local child_renderer = go:get_component_in_children("UnityEngine.Renderer")
~~~

## destroy / find_objects / debug_info

~~~text
ref:destroy([delay])   ref:find_objects() -> table   ref:debug_info() -> string
~~~

`ref:destroy` calls `UnityEngine.Object.Destroy`, with an optional delay in seconds. On a class reference, `ref:find_objects()` returns every live object of that class. `ref:debug_info()` returns a short text with the class, pointer and validity for troubleshooting.

### Example

~~~lua
local cubes = find_class("UnityEngine.BoxCollider"):find_objects()
print(#cubes) -- Number of matching objects
cubes[1]:destroy(2.0)
print(cubes[1]:debug_info())
~~~

## get_builtin_resource

~~~text
get_builtin_resource(type, path) -> reference | nil
~~~

Loads a built-in Unity resource through `UnityEngine.Resources.GetBuiltinResource`. Common font paths are `"Arial.ttf"` and `"LegacyRuntime.ttf"`.

### Example

~~~lua
local font = get_builtin_resource("UnityEngine.Font", "LegacyRuntime.ttf")
if font then
  label_text.font = font
end
~~~

## Generic overloads

~~~text
ref:get_generic_method(name, [argc]) -> handle
handle:make_generic(...) -> handle
~~~

Inspect parameter types first. A numeric count alone can be ambiguous. Open generics need concrete type arguments and generated native code. Missing instantiations can fail on IL2CPP.

### Example

~~~lua
local marshal = find_class("System.Runtime.InteropServices.Marshal")
print(marshal:get_method("AllocHGlobal", "System.Int32"):is_valid())
~~~

## Box a value type

~~~text
new_struct(type, [fields]) -> reference
box(type, [fields]) -> reference
unbox(value) -> table
~~~

box is an alias of new_struct. Give a type name or class and a table keyed by instance field. Omitted fields start at zero. Pass the boxed result to methods expecting that struct. unbox copies fields into a Lua table. Unknown fields and unsupported layouts raise errors. Limit 1024 bytes.

### Example

~~~lua
local v = box("UnityEngine.Vector3", {x=2,y=3,z=4})
print(unbox(v).x) -- 2
print(find_class("UnityEngine.Vector3"):Dot(v, v)) -- 29
~~~

**On failure** Check the field list and type size. A class reference alone has no payload to unbox.

