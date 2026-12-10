# Signal H.265 camera streaming

This guide documents the Lua-owned camera and `RenderTexture` workflow used by `signal_stream_ws_h265.lua` and `freecamera_h265.lua`. The scripts create a Unity `GameObject`, add a `Camera`, render into a Lua-created `RenderTexture`, and send that texture to the MediaCodec video encoder. They keep the capture-camera lifecycle entirely in the Lua example.

## Encoder setup

```lua
signal.set_codec("h265")
local input_mode = signal.start_render_texture_encoder(render_texture, 640, 360, 30, 4000000)
```

`signal.set_codec("h265")` requests HEVC. `signal.set_codec("h264")` requests AVC. The encoder may fall back to AVC if the device cannot configure HEVC; inspect `signal.camera_status().codec` to see the codec that actually started.

`signal.start_render_texture_encoder(render_texture, width, height, fps, bitrate)` requires a valid Lua-created Unity `RenderTexture` and must be called on the Unity main thread. It returns one of three input modes:

- `texture`: OpenGL ES 3. The RenderTexture is passed directly to the encoder surface. Lua only needs to render the capture camera; do not call `ReadPixels` or `signal.push_rgba` in this mode.
- `async_buffer`: a non-GLES graphics API with Unity `AsyncGPUReadback` support. After rendering the supplied RenderTexture, call `signal.request_render_texture_readback(render_texture)` on the main thread. It returns `true` when a readback is queued and `false` when an earlier request is still in flight or the encoder is not ready. The native callback submits the RGBA data without blocking Lua on `ReadPixels`.
- `buffer`: a non-GLES graphics API without asynchronous readback support. Lua reads the RenderTexture into a `Texture2D`, extracts RGBA bytes, and submits each frame with `signal.push_rgba(data, width, height)`.

The `async_buffer` route avoids synchronous GPU readback in the Lua frame loop. The fallback `buffer` route still performs synchronous `ReadPixels` and CPU-side data extraction, so its performance depends on resolution and frame rate.

## RGBA submission

```lua
local raw = read_raw_pixels(readback_texture, width, height)
assert(raw and #raw == width * height * 4)
assert(signal.push_rgba(raw, width, height))
```

`signal.push_rgba(data, width, height)` accepts exactly `width * height * 4` bytes. Width and height must be even and within 2×2 through 1920×1080. The encoder input worker converts RGBA to limited-range BT.709 YUV420 and marks the MediaCodec stream as BT.709 SDR. Unity `GetPixels32()` data is bottom-up; the submission path handles row orientation.

For the `async_buffer` path, call `signal.request_render_texture_readback(render_texture)` after each successful `Camera.Render()` and skip the frame when it returns `false`; only one GPU readback is in flight at a time. For the synchronous `buffer` fallback, create a readback texture with the same dimensions as the RenderTexture, set `RenderTexture.active` to the capture RenderTexture, call `Texture2D:ReadPixels(rect, 0, 0)`, restore the previous active RenderTexture, and then read the raw RGBA bytes. The working examples contain both paths.

## Main-thread requirements

`signal.start_render_texture_encoder`, `signal.request_render_texture_readback`, `signal.stop_camera`, and `signal.camera_status` call Unity or capture lifecycle APIs and must run on the Unity main thread. Install a valid tick hook before starting the capture, enable main-thread task pumping, and schedule each capture tick through `main_thread`:

```lua
if config.tick_class and config.tick_method and not has_tick_hook() then
    set_tick_hook(config.tick_class, config.tick_method, config.tick_assembly)
end

pcall(dev.main_tasks, true)

local input_mode = signal.start_render_texture_encoder(render_texture, width, height, fps, bitrate)
local task_id = every(1 / fps, function()
    pcall(main_thread, capture_frame)
end)
```

`OVRManager.LateUpdate` is only an example tick method. Choose a valid, regularly called, zero-argument `void` method for the target game. The full `freecamera_h265.lua` and `signal_stream_ws_h265.lua` examples use the same startup and per-frame ordering.

## Camera mirroring

The stream example selects a source camera with this priority:

1. `config.camera_id`, when configured.
2. `config.camera_name`, when configured.
3. `UnityEngine.Camera.main`.
4. The first enabled camera.
5. The first valid camera returned by `find_objects_of_type`.

The script creates a separate capture camera and does not change the source camera's `enabled` state. Each frame it copies the source camera's field of view, clipping planes, culling mask, clear flags, background color and depth texture mode. It also copies the source transform's world position and Euler rotation before calling `Camera.Render()`.

## Encoder diagnostics

```lua
local status = signal.camera_status()
print("codec", status.codec)
print("input", status.encoder_input_mode)
print("ready", status.encoder_ready)
print("state", status.encoder_state)
print("error", status.error)
```

Useful fields include `running`, `codec`, `encoder_input_mode`, `encoder_ready`, `encoder_state`, `submitted_input_frames`, `dropped_input_frames`, `captured_frames`, `readback_pending`, and `error`. `encoder_input_mode` describes the MediaCodec input (`surface` or `yuv420_byte_buffer`); the return value from `signal.start_render_texture_encoder` describes the Lua transfer mode (`texture` or `buffer`).

The byte-buffer encoder reads the MediaCodec input format after starting the codec and acquiring its first input buffer. It validates the negotiated color format, stride, slice height, and buffer capacity before accepting frames; it does not infer padded chroma offsets from capacity alone. If stride metadata is unavailable, it accepts only a buffer whose capacity exactly matches the requested unpadded layout. It tries NV12 and I420 only when the codec accepts the requested layout, uses limited-range BT.709 conversion and metadata, and reports the negotiated layout when it cannot be used.

## Bundled scripts

| File | Purpose |
|---|---|
| `signal_stream_ws_h265.lua` | Mirrors the selected game camera through the Lua Camera/RenderTexture path and H.265 encoder. |
| `freecamera_h265.lua` | Uses the same Camera/RenderTexture encoder workflow with WASD movement and mouse look. |
| `freecamera.lua` | Legacy Lua JPEG free-camera example. |

Both H.265 scripts use the same capture construction and frame-submission sequence. `signal_stream_ws_h265.lua` keeps the capture camera aligned with the source camera. `freecamera_h265.lua` detaches its view and updates the capture camera transform from its movement controls.

## Signal stream transport

Encoded AVC/HEVC access units are exposed by `GET /api/signal/stream` as a chunked HTTP stream. The packet header includes the WebCodecs codec string, so the viewer can identify AVC or HEVC. HEVC playback requires a browser or player with compatible WebCodecs HEVC support.

The WebSocket endpoint on the explorer port plus one is used for Signal keyboard and mouse input and custom JPEG/PNG frames. It is not the encoded H.265 packet stream.

Each `/api/signal/stream` packet begins with the four-byte `SGN1` marker and contains the protocol version, keyframe and discontinuity flags, codec-string length, packet ID, presentation timestamp, MediaCodec flags, width, height, encoded access-unit length, codec string, and encoded Annex B access unit. On discontinuity, the viewer should reset its decoder and wait for a keyframe.

`GET /api/signal/video?after=ID` returns one encoded packet. `POST /api/signal/frame` and `GET /api/signal/frame?after=ID` are for custom JPEG or PNG frames, not the H.265 video stream.
