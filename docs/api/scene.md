# Scene

## scene.get_objects

~~~text
scene.get_objects() -> table
~~~

Every live `UnityEngine.GameObject`. It can be thousands of objects, so cache the result and refresh it at most every 2 seconds. Never call it per frame.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
local all = scene.get_objects()
print(#all)

for _, go in ipairs(all) do
  if go.activeInHierarchy and go.name:find("Button") then
    print(go.name)
  end
end
~~~

## scene.find_object

~~~text
scene.find_object(name) -> reference | nil
scene.Name   scene["Some Name"]
find_object(name)
~~~

Wraps `GameObject.Find`, so it only sees active objects. `scene.Name` and `scene["Some Name"]` are shorthand for the same call, and `find_object` exists as a global.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
local camera = scene["Main Camera"]
local menu = scene.find_object("Menu Root")
if is_valid(menu) then
  menu:SetActive(false)
end
~~~

## find_objects_of_type

~~~text
scene.find_objects_of_type(type) -> table
find_objects_of_type(type) -> table
~~~

All live objects of one class, returned as references. Cache the result, do not call it every frame.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
local bodies = find_objects_of_type("UnityEngine.Rigidbody")
for _, body in ipairs(bodies) do
  print(body.gameObject.name, body.mass)
end
~~~

## destroy

~~~text
destroy(object_or_address, [delay_seconds])
~~~

`UnityEngine.Object.Destroy` with an optional delay. It accepts a reference or a raw address. The reference form `ref:destroy([delay])` does the same.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
destroy(panel_root, 0.5)
panel_root:destroy()
~~~

## Loaded assets

~~~text
scene.find_objects_of_type_all(type) -> managed array
~~~

On the Unity main thread, query Resources.FindObjectsOfTypeAll for inactive objects and loaded assets. This can be expensive. A stripped or unloaded type may be unavailable.

**On failure** Check main thread access and whether the object still exists.

### Example

~~~lua
if has_class("TMPro.TMP_FontAsset") then
  local fonts = scene.find_objects_of_type_all("TMPro.TMP_FontAsset")
  print(#fonts)
end
~~~

