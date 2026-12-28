# Signal

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/signal_overview)

Select an enabled camera and check its status. If frames stop arriving, compare the encoder state with the last frame ID.

## Signal overview

~~~text
signal.*
~~~

Signal displays the encoded camera stream in the explorer page and forwards keyboard and mouse input to Lua callbacks.

The H.265 examples use one capture workflow: Lua creates a Camera and RenderTexture, calls Camera.Render() on the configured Unity main-thread tick, and sends the RenderTexture to the MediaCodec encoder.

`signal_stream_ws_h265.lua` mirrors the selected game camera. `freecamera_h265.lua` uses the same encoder sequence with a detached free camera. `freecamera.lua` remains the legacy Lua JPEG example. Run only one capture script at a time.

### Example

~~~lua
local cameras = signal.cameras()
for _, camera in ipairs(cameras) do
  print(camera.id, camera.name, camera.enabled, camera.is_main) -- Camera ID, name, enabled state and main-camera flag
end
~~~

## signal.cameras / refresh_cameras / camera_diagnostics

~~~text
signal.cameras([include_inactive]) -> table
signal.refresh_cameras([include_inactive]) -> table
signal.camera_diagnostics() -> table
~~~

`cameras` lists cameras with `id, name, enabled, active, depth, target_width, target_height, is_main`. `refresh_cameras` forces a rescan and returns the same table. `camera_diagnostics` returns scan counters, which helps when the list comes back empty.

### Example

~~~lua
local cameras = signal.refresh_cameras(true)
if #cameras == 0 then
  print(json.encode(signal.camera_diagnostics())) -- Camera diagnostics as JSON
end
~~~

## Signal encoder lifecycle

~~~text
signal.set_codec(name)
signal.stop_camera() -> true
signal.camera_status() -> table
~~~

Selects H.264 or H.265 for the next RenderTexture encoder start. `stop_camera` stops the active encoder. `camera_status` reports the encoder state, selected codec, input mode, submitted and dropped frames, and the last error. These calls should run on the Unity main thread.

### Example

~~~lua
signal.set_codec("h265")
local status = signal.camera_status()
print(status.codec, status.encoder_ready, status.encoder_state, status.error) -- Codec, readiness, encoder state and last error
~~~

**On failure** An encoder can take several frames to start. Inspect encoder_state and error if encoder_ready stays false.

## signal.start_render_texture_encoder / push_rgba

~~~text
signal.start_render_texture_encoder(render_texture, [width], [height], [fps], [bitrate]) -> "texture" | "async_buffer" | "buffer"
signal.push_rgba(data, width, height) -> boolean
~~~

Uses a Lua-created RenderTexture as the MediaCodec source. GLES3 returns `texture` and sends the texture to the encoder surface. Other graphics APIs return `buffer`; read raw RGBA from the Texture2D and call `signal.push_rgba`. Pass a binary string with exactly width × height × 4 bytes or a live UnityEngine.Color32[] from GetPixels32 on the main thread. Select H.265 first with `signal.set_codec("h265")`. Both H.265 examples use this path without JPEG encoding.

### Example

~~~lua
signal.set_codec("h265")
local render_texture = find_class("UnityEngine.RenderTexture"):new(640, 360, 24)
render_texture:Create()
local mode = signal.start_render_texture_encoder(render_texture, 640, 360, 30, 4000000)
print(mode) -- Selected encoder input mode
~~~

## signal.push_frame

~~~text
signal.push_frame(data, [content_type]) -> frame_id
~~~

Submits one finished JPEG or PNG frame, from 1 byte to 8 MiB. Only the newest frame is kept, old frames are replaced. Send frames with this call and never with one HTTP request per frame.

### Example

~~~lua
local jpeg = fs.read("frame.jpg")
local id = signal.push_frame(jpeg, "image/jpeg")
print(id) -- ID of the submitted frame
~~~

## signal.keyboard / mouse_move / mouse_down / mouse_up / mouse_wheel

~~~text
signal.keyboard(function(key, state, event) end)
signal.mouse_move(function(dx, dy, event) end)
signal.mouse_down(function(button, event) end)
signal.mouse_up(function(button, event) end)
signal.mouse_wheel(function(dx, dy, event) end)
~~~

Event-driven input. Each function registers one callback, and passing `nil` removes it. Callbacks run on the Unity main thread, so keep them short. There is no polling API.

`key` is a value such as `W`, `Space`, `Shift` or `ArrowUp`, and `state` is `"down"` or `"up"`. `event.code` is the physical code such as `KeyW`. Holding a key sends one down and one up, not repeats. `button` is 0 for left, 1 for middle and 2 for right.

Event fields are `type, key, code, button, x, y, dx, dy, sequence, timestamp`. Pointer `x` and `y` are normalized to 0-1, and pointer lock reports 0.5 for both. In the Signal tab, click the picture to lock the pointer and press Escape to release it.

### Example

~~~lua
local held = {}

signal.keyboard(function(key, state, event)
  held[event.code or key] = state == "down" or nil
end)

signal.mouse_move(function(dx, dy)
  print("look", dx, dy) -- Example: look  3  -1
end)

signal.mouse_down(function(button, event)
  print("button", button, event.x, event.y) -- Example: button  0  320  180
end)

signal.keyboard(nil)
~~~

## Signal HTTP and WebSocket

~~~text
/api/signal/*
~~~

All routes live on the explorer port, 4192. The WebSocket listens on the explorer port plus one, 4193. The first WebSocket client is the controller and the others are view-only, up to 8 clients. For USB forwarding, forward both ports.

Check `GET /api/signal/status` twice while the camera is running. If the frame ID does not advance, inspect the encoder on the device before reconnecting the viewer.

### Example

~~~lua
local state = signal.camera_status()
print(state.codec, state.encoder_ready) -- Example: h265  true
~~~

### Reference table

Route | Method | Purpose
--- | --- | ---
GET /api/signal/status | GET | Latest frame id, size, age and queued input count
GET /api/signal/stream | GET | H.264/H.265 packets in the chunked SGN1 stream; the active codec is included in each packet header
GET /api/signal/video?after=ID | GET | One H.264/H.265 packet, 204 when none; response headers include codec, dimensions, PTS and keyframe state
POST /api/signal/frame | POST | Upload one JPEG or PNG, up to 8 MiB
GET /api/signal/frame?after=ID | GET | Newest custom frame, waits up to 900 ms, 204 when none
POST /api/signal/input | POST | JSON {"events":[{"type":"key_down","key":"W","code":"KeyW"}]}, up to 128 events
ws://DEVICE_IP:4193/api/signal/ws | WS | Binary image frames out, JSON input in

## Follow a camera

~~~text
signal.select_camera(camera_or_id) -> camera
signal.selected_camera() -> camera or nil
signal.start_camera([width,height,fps,bitrate,settings]) -> boolean
signal.camera_status() -> table
signal.set_view_rotation(yaw,pitch) -> boolean
signal.set_view_transform(x,y,z,yaw,pitch) -> boolean
signal.reset_view() -> boolean
signal.request_render_texture_readback(texture) -> boolean
~~~

Use the Unity main thread and select a live camera before starting capture. Signal follows the selected camera by rendering a separate camera to a RenderTexture. View controls require an active capture.

The default uses the v6.0 interval scheduler and, on OpenGL ES, v6.0-style texture sampling. The requested FPS is a target, not a measured game or stream frame rate. There is no adaptive startup wait or automatic bandwidth downshift by default. Start at 640×360 and 24 or 30 FPS.

Pass `settings = {protect_game = true`} to opt in to adaptive capture, or `settings = {protect_game = false`} for fixed-deadline profiling. These modes keep the newer pacing and texture publication path. Set `lightweight_camera = true` to disable HDR, MSAA, and extra depth textures on the capture camera only. Visual output may differ.

### Example

~~~lua
assert(is_main_thread())
local camera = find_class("UnityEngine.Camera").main
assert(camera and is_valid(camera), "No main camera")
signal.set_codec("h265")
signal.select_camera(camera)
signal.start_camera(640,360,24,2000000)
~~~

## GPU readback lifetime

~~~text
signal.encoder_running() -> boolean
signal.readback_pending() -> boolean
signal.retire_texture(render_texture) -> boolean
~~~

Check for a pending readback before rendering another frame. In custom capture cleanup, stop the encoder and detach the texture first. A true return from retire_texture transfers destruction of the pending texture to Signal. If false, the caller still owns it.

### Example

~~~lua
print(signal.readback_pending()) -- true while the previous frame is still being read
~~~

