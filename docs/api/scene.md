# Scene

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/scene_get_objects)

Use a name when you know the GameObject. Use a component type when several objects can match. Run these lookups on the Unity main thread.

## scene.get_objects

~~~text
scene.get_objects() -> table
~~~

Returns active `UnityEngine.GameObject` instances. On Unity 6, the lookup can use FindObjectsByType. Calls in Scene mode also requests inactive MonoBehaviours when supported. In Calls diagnostics, enumeration_failed means Unity returned no array. An empty array is a successful query. It can be thousands of objects, so cache the result and refresh it at most every 2 seconds. Never call it per frame.

### Example

~~~lua
local all = scene.get_objects()
print(#all) -- Count of objects in this snapshot

for _, go in ipairs(all) do
  if go.activeInHierarchy and go.name:find("Button") then
    print(go.name)
  end
end
~~~

**On failure** An empty result can mean that the scene has not finished loading. Check again after the first frame.

## scene.find_object

~~~text
scene.find_object(name) -> reference | nil
scene.Name   scene["Some Name"]
find_object(name)
~~~

Wraps `GameObject.Find`, so it only sees active objects. `scene.Name` and `scene["Some Name"]` are shorthand for the same call, and `find_object` exists as a global.

### Example

~~~lua
local camera = scene["Main Camera"]
local menu = scene.find_object("Menu Root")
if is_valid(menu) then
  menu:SetActive(false)
end
~~~

**On failure** Check main thread access and whether the object still exists.

## find_objects_of_type

~~~text
scene.find_objects_of_type(type) -> table
find_objects_of_type(type) -> table
~~~

All live objects of one class, returned as references. Cache the result, do not call it every frame.

### Example

~~~lua
local bodies = find_objects_of_type("UnityEngine.Rigidbody")
for _, body in ipairs(bodies) do
  print(body.gameObject.name, body.mass) -- Example: Crate  2
end
~~~

**On failure** Check main thread access and whether the object still exists.

## destroy

~~~text
destroy(object_or_address, [delay_seconds])
~~~

`UnityEngine.Object.Destroy` with an optional delay. It accepts a reference or a raw address. The reference form `ref:destroy([delay])` does the same.

### Example

~~~lua
destroy(panel_root, 0.5)
panel_root:destroy()
~~~

**On failure** Check main thread access and whether the object still exists.

## Load an AssetBundle

~~~text
asset_bundle.load_from_file(path, [crc, offset]) -> AssetBundle | nil
AssetBundle.LoadFromFile(path, [crc, offset])
~~~

Place an Android AssetBundle in the device workspace. Pass its relative path on the Unity main thread. The loader reads the file synchronously. Large bundles can stall a frame.

CRC is an optional unsigned 32-bit checksum. Zero skips the check. Offset is the byte position of the bundle in the file and defaults to zero. Load dependencies first.

Unity 6 and earlier players can strip unused overloads. The loader uses the longest compatible public overload available. Release the bundle with `Unload(false)` to keep loaded assets alive.

### Example

~~~lua
main_thread(function()
  local bundle = asset_bundle.load_from_file("bundles/menu.bundle")
  if not bundle then return end
  local ok, prefab = pcall(function() return bundle:LoadAsset("assets/ui/menu.prefab") end)
  bundle:Unload(false)
  if not ok then error(prefab) end
end)
~~~

**On failure** Invalid paths, symlinks, invalid numeric arguments and missing methods raise a Lua error. Unity returns nil if it cannot load the file. Check the target platform, CRC and whether the same bundle is already loaded.

## Loaded assets

~~~text
scene.find_objects_of_type_all(type) -> managed array
~~~

On the Unity main thread, query Resources.FindObjectsOfTypeAll for inactive objects and loaded assets. This can be expensive. A stripped or unloaded type may be unavailable.

### Example

~~~lua
if has_class("TMPro.TMP_FontAsset") then
  local fonts = scene.find_objects_of_type_all("TMPro.TMP_FontAsset")
  print(#fonts) -- Number of loaded font assets
end
~~~

**On failure** Check main thread access and whether the object still exists.

