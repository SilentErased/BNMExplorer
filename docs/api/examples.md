# Examples

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#examples/ex_freecam)

Each example has its own setup. Check the camera, controller or game-specific class it expects before running the script.

## Free camera (freecamera.lua)

~~~text
examples/freecamera.lua
~~~

Flies a detached camera with W/A/S/D and the mouse and streams it to the Signal tab. Run it from the Lua Workspace, open the Signal tab and click the picture to lock the pointer.

It creates its own `signal_capture_camera` object, starts at the pose of the source camera and never touches the player camera. Input comes from `signal.keyboard` and `signal.mouse_move`. It uses the Lua JPEG path, so it needs a main-thread tick hook and does not work on URP or HDRP. It calls `cancel_all()` at start, so do not run it next to a mod menu that relies on scheduled tasks.

### Check the camera before running

Run the short check below on the main thread. If the list is empty, load the scene and enable its camera. Download the full script and run it in Workspace.

[Download examples/freecamera.lua](https://silenterased.github.io/BNMExplorer/examples/freecamera.lua)

### Example

~~~lua
local cameras = signal.cameras()
for _, camera in ipairs(cameras) do
  if camera.enabled then
    print(camera.id, camera.name) -- Example: 1  Main Camera
  end
end
~~~

### Reference table

Item | Kind | Notes
--- | --- | ---
W / A / S / D | keys | Move along the view direction, pitch included
Space or E / Ctrl or Q | keys | Up / down
Shift | key | Fast move, move_speed * fast_multiplier
Mouse | mouse | Look around, pitch clamped to -89..89
R | key | Back to the source camera pose
width, height, fps | config | 640, 360, 30
jpeg_quality | config | 60
camera_name | config | Source camera by name, default Camera.main
tick_class, tick_method | config | OVRManager, LateUpdate. Change for a game without the Oculus integration
move_speed, fast_multiplier | config | 3 units per second, Shift x4
look_sensitivity | config | 0.12 degrees per mouse pixel

## H.265 stream example (signal_stream_ws_h265.lua)

~~~text
examples/signal_stream_ws_h265.lua
~~~

Mirrors the selected game camera using the same Lua-created Camera and RenderTexture sequence as the working free-camera example. It uses H.265 MediaCodec, a main-thread tick, and either direct texture input on GLES3 or RGBA buffer submission on other graphics APIs. Configure resolution, FPS, bitrate, source camera ID or source camera name at the top. There are no alternate capture modes.

### Check the camera before running

Run the short check below on the main thread. If the list is empty, load the scene and enable its camera. Download the full script and run it in Workspace.

[Download examples/signal_stream_ws_h265.lua](https://silenterased.github.io/BNMExplorer/examples/signal_stream_ws_h265.lua)

### Example

~~~lua
local cameras = signal.cameras()
for _, camera in ipairs(cameras) do
  if camera.enabled then
    print(camera.id, camera.name) -- Example: 1  Main Camera
  end
end
~~~

## H.265 free camera (freecamera_h265.lua)

~~~text
examples/freecamera_h265.lua
~~~

Creates a Lua Camera and RenderTexture and feeds MediaCodec without JPEG. GLES3 uses direct texture input; other graphics APIs use RGBA buffers and YUV420 conversion. Controls: W/A/S/D, Space/E, Ctrl/Q, Shift, mouse look and R to reset.

### Check the camera before running

Run the short check below on the main thread. If the list is empty, load the scene and enable its camera. Download the full script and run it in Workspace.

[Download examples/freecamera_h265.lua](https://silenterased.github.io/BNMExplorer/examples/freecamera_h265.lua)

### Example

~~~lua
local cameras = signal.cameras()
for _, camera in ipairs(cameras) do
  if camera.enabled then
    print(camera.id, camera.name) -- Example: 1  Main Camera
  end
end
~~~

## Read keyboard and mouse from the Signal tab

~~~text
signal.keyboard
~~~

Prints what the Signal tab sends and tracks which keys are held. Use the same shape for your own controls.

### Example

~~~lua
local held = {}

signal.keyboard(function(key, state, event)
  local id = event.code or key
  held[id] = state == "down" or nil
  print(id, state) -- Key identifier and input state
end)

signal.mouse_move(function(dx, dy)
  if held["ShiftLeft"] then
    print("look delta", dx, dy) -- Example: look delta  -2  4
  end
end)

signal.mouse_wheel(function(dx, dy)
  print("wheel", dy) -- Signed scroll amount
end)
~~~

## Read a binary file with string.unpack

~~~text
fs.read + string.unpack
~~~

Reads a file with a small header and a list of records. `string.unpack` returns the decoded values and then the next position, so each call continues where the last one stopped. Build such a file with `string.pack` and `fs.write`.

### Example

~~~lua
local blob = string.pack("<I4H", 0x42544E4C, 2)
blob = blob .. string.pack("<I4fs", 1, 9.5, "first")
blob = blob .. string.pack("<I4fs", 2, 12.25, "second")
fs.write("data/records.bin", blob)

local data, err = fs.read("data/records.bin")
if not data then
  print("read failed", err)
  return
end

local magic, count, pos = string.unpack("<I4H", data)
print(hex(magic), count) -- File identifier and record count

for i = 1, count do
  local id, score, name
  id, score, name, pos = string.unpack("<I4fs", data, pos)
  print(i, id, score, name) -- One decoded record
end
~~~

## Read a struct from memory

~~~text
memory.read_bytes + string.unpack
~~~

Reads 12 bytes at a field address and decodes three floats in one call. The same works for any packed struct. `read_bytes` returns nil for an unreadable address, so check it before unpacking.

### Example

~~~lua
local player = find_class("GorillaLocomotion.Player").Instance
local address = player.addr + 0x30

local raw = memory.read_bytes(address, 12)
if not raw then
  print("unreadable", hex(address))
  return
end

local x, y, z = string.unpack("<fff", raw)
print(x, y, z) -- Three decoded coordinates

memory.write_bytes(address, string.pack("<fff", x, y + 1, z))
~~~

## Hook a method and change its argument

~~~text
hook_method
~~~

Halves incoming damage and logs who called. `hook_original` runs the real method with the changed value. The unhook call at the end removes the callback after one minute.

### Example

~~~lua
local id = hook_method("PlayerHealth", "TakeDamage", "float", function(self, amount)
  print("damage", amount, hook_caller())
  return hook_original(self, amount * 0.5)
end)

after(60, function()
  print(unhook_method(id))
end)
~~~

## Fetch JSON without blocking

~~~text
http.get_async + json.decode
~~~

Downloads a JSON file in the background and uses it when it arrives. The game never waits for the network.

### Example

~~~lua
http.set_ssl_verify(true)

local sounds = {}

http.get_async("https://raw.githubusercontent.com/some/repo/main/sounds.json", function(response)
  if not response.ok then
    print("download failed", response.error)
    return
  end
  local data, err = json.decode(response.body)
  if not data then
    print("bad json", err)
    return
  end
  sounds = data
  print("loaded", #sounds, "sounds")
end)
~~~

## Play a sound on grip

~~~text
xr + audio
~~~

Loads a wav once and plays it whenever the left grip goes from released to pressed. The previous state is kept in a local so one press plays one sound.

### Example

~~~lua
local clip
local was_pressed = false

on_game_start(function()
  local loaded, err = audio.load("Custom_Sounds/click.wav")
  if not loaded then
    print("load failed", err)
    return
  end
  clip = loaded

  every(0.03, function()
    local pressed = xr.get_bool_feature("grip_button", "left")
    if pressed and not was_pressed then
      audio.play(clip, { volume = 0.8 })
      xr.send_haptic_impulse("left", 0.4, 0.05)
    end
    was_pressed = pressed
  end)
end)
~~~

## Spawn a cube and clean it up

~~~text
create_primitive
~~~

Creates a red cube two meters up and destroys it after five seconds.

### Example

~~~lua
local cube = create_primitive(primitive_type.cube, color(1, 0, 0, 1), "Unlit/Color")
cube.transform.position = vec3(0, 2, 0)
cube.transform.localScale = vec3(0.5, 0.5, 0.5)

after(5, function()
  if is_valid(cube) then cube:destroy() end
end)
~~~

## Scan the scene with a cache

~~~text
find_objects_of_type
~~~

Finds every rigidbody, caches the list for two seconds and skips dead references. This is the pattern for any scene scan that runs on a timer.

### Example

~~~lua
local cache = {}
local cache_time = -10

local function bodies()
  if get_time() - cache_time > 2 then
    cache = find_objects_of_type("UnityEngine.Rigidbody")
    cache_time = get_time()
  end
  return cache
end

every(0.5, function()
  local fast = 0
  for _, body in ipairs(bodies()) do
    if is_valid(body) and body.velocity:length() > 5 then
      fast = fast + 1
    end
  end
  print("fast bodies", fast) -- Example: fast bodies  4
end)
~~~

## Find a class and its methods

~~~text
find_classes + list_methods
~~~

Searches for classes by name, then prints each method with its address. Use it to learn a game before you write a hook.

### Example

~~~lua
local classes = find_classes("PlayerHealth")
for _, class in ipairs(classes) do
  print(class.full_name) -- Namespace-qualified type name
  for _, m in ipairs(class:list_methods()) do
    print("  ", m.name, "(" .. m.params .. ")", m.type, hex(m.address))
  end
end
~~~

## Hold and release

~~~text
hold(hand, item, set_grip) -> release
~~~

Requires a game adapter set_grip(hand, value) that writes the actual input read by HandGrabber.Update. Choose a main-thread tick after input is sampled and before Update. A later tick can miss the check. Call the returned release function before resetting Lua. The game decides when to drop the item.

### Example

~~~lua
local function hold(hand, item, set_grip)
  assert(has_tick_hook())
  set_grip(hand, 1)
  local id = on_update(function() set_grip(hand, 1) end)
  local ok, err = pcall(function() hand:ForceGrab(item) end)
  local function release()
    cancel(id)
    set_grip(hand, 0)
  end
  if not ok then release() error(err) end
  return release
end
return hold
~~~

