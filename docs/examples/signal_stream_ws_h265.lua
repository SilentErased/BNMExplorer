-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--
--              ./signal_stream_ws_h265.lua
--  Stream HEVC. Needs Camera, HEVC and tick. Unverified

local config = {
    width = 640,
    height = 360,
    fps = 30,
    bitrate = 4000000,
    codec = "h265",
    camera_id = nil,
    camera_name = nil,
    tick_class = "OVRManager",
    tick_method = "LateUpdate",
    tick_assembly = nil
}

if signal_stream_stop then pcall(signal_stream_stop) end
pcall(signal.stop_camera)
cancel_all()

config.width = math.max(320, math.min(1920, math.floor(config.width / 2) * 2))
config.height = math.max(180, math.min(1080, math.floor(config.height / 2) * 2))
config.fps = math.max(5, math.min(60, math.floor(config.fps)))
config.bitrate = math.max(1000000, math.min(30000000, math.floor(config.bitrate)))

if config.codec ~= "h264" and config.codec ~= "h265" then
    error("codec must be h264 or h265")
end

local camera_class = find_class("UnityEngine.Camera")
local render_texture_class = find_class("UnityEngine.RenderTexture")
local texture_class = find_class("UnityEngine.Texture2D")
local game_object_class = find_class("UnityEngine.GameObject")
local rect_class = find_class("UnityEngine.Rect")

local state = {
    source = nil,
    capture_object = nil,
    capture_camera = nil,
    render_texture = nil,
    readback_texture = nil,
    rect_value = nil,
    task_id = nil,
    frame_index = 0,
    submitted_frames = 0,
    running = false,
    capture_backend = nil,
    last_report = get_time(),
    last_diagnose = 0
}

local function safe_get(object, name)
    local ok, value = pcall(function() return object[name] end)
    if ok then return value end
    return nil
end

local function safe_set(object, name, value)
    if value == nil then return end
    pcall(function() object[name] = value end)
end

local function list_cameras()
    local result = {}
    local ok, found = pcall(find_objects_of_type, "UnityEngine.Camera")
    if not ok or not found then return result end
    local items = found
    if type(found) ~= "table" then
        local converted_ok, converted = pcall(to_table, found)
        items = converted_ok and converted or {}
    end
    for _, camera in ipairs(items) do
        if is_valid(camera) then
            local name = safe_get(camera, "name")
            if name ~= "signal_capture_camera" then
                table.insert(result, camera)
            end
        end
    end
    return result
end

local function pick_camera()
    local cameras = list_cameras()
    for index, camera in ipairs(cameras) do
        local id_ok, id = pcall(function() return camera:GetInstanceID() end)
        print(index, safe_get(camera, "name"), "id", id_ok and id or "unknown", "enabled", tostring(safe_get(camera, "enabled")), "depth", tostring(safe_get(camera, "depth")))
    end
    if config.camera_id then
        for _, camera in ipairs(cameras) do
            local id_ok, id = pcall(function() return camera:GetInstanceID() end)
            if id_ok and id == config.camera_id then return camera end
        end
    end
    if config.camera_name then
        for _, camera in ipairs(cameras) do
            if safe_get(camera, "name") == config.camera_name then return camera end
        end
    end
    local main_camera = safe_get(camera_class, "main")
    if main_camera and is_valid(main_camera) then return main_camera end
    for _, camera in ipairs(cameras) do
        if safe_get(camera, "enabled") then return camera end
    end
    return cameras[1]
end

local function read_rect_size(rect)
    local rect_width = safe_get(rect, "m_Width")
    local rect_height = safe_get(rect, "m_Height")
    if rect_width == nil then rect_width = safe_get(rect, "width") end
    if rect_height == nil then rect_height = safe_get(rect, "height") end
    return rect_width, rect_height
end

local function make_rect(camera, width, height)
    local ok, rect = pcall(function() return camera.pixelRect end)
    if not ok or not rect then
        local created_ok, created = pcall(function() return rect_class:new(0, 0, width, height) end)
        if created_ok and created then return created end
        error("could not build UnityEngine.Rect")
    end
    local rect_width, rect_height = read_rect_size(rect)
    if rect_width ~= width or rect_height ~= height then
        safe_set(rect, "m_XMin", 0)
        safe_set(rect, "m_YMin", 0)
        safe_set(rect, "m_Width", width)
        safe_set(rect, "m_Height", height)
        safe_set(rect, "x", 0)
        safe_set(rect, "y", 0)
        safe_set(rect, "width", width)
        safe_set(rect, "height", height)
    end
    return rect
end

local function array_address(object)
    local ok, address = pcall(function() return object.addr end)
    if ok and type(address) == "number" then return address end
    local hex = tostring(object):match("@ 0x(%x+)")
    if hex then return tonumber(hex, 16) end
    return nil
end

local function read_raw_pixels(texture, width, height)
    local pixels = texture:GetPixels32()
    if not pixels then return nil end
    local address = array_address(pixels)
    if not address then return nil end
    local total = width * height * 4
    local parts = {}
    local offset = 0
    while offset < total do
        local chunk = math.min(65536, total - offset)
        local piece = memory.read_bytes(address + 0x20 + offset, chunk)
        if not piece then return nil end
        parts[#parts + 1] = piece
        offset = offset + chunk
    end
    return table.concat(parts)
end

local function sync_camera()
    local source = state.source
    local target = state.capture_camera
    if not is_valid(source) or not is_valid(target) then return false end
    safe_set(target, "fieldOfView", safe_get(source, "fieldOfView"))
    safe_set(target, "nearClipPlane", safe_get(source, "nearClipPlane"))
    safe_set(target, "farClipPlane", safe_get(source, "farClipPlane"))
    safe_set(target, "orthographicSize", safe_get(source, "orthographicSize"))
    safe_set(target, "cullingMask", safe_get(source, "cullingMask"))
    safe_set(target, "clearFlags", safe_get(source, "clearFlags"))
    safe_set(target, "backgroundColor", safe_get(source, "backgroundColor"))
    safe_set(target, "depthTextureMode", safe_get(source, "depthTextureMode"))
    safe_set(target, "stereoTargetEye", 0)
    local source_transform = safe_get(source, "transform")
    local target_transform = safe_get(target, "transform")
    if is_valid(source_transform) and is_valid(target_transform) then
        safe_set(target_transform, "position", safe_get(source_transform, "position"))
        safe_set(target_transform, "eulerAngles", safe_get(source_transform, "eulerAngles"))
    end
    return true
end

local function destroy_all()
    state.running = false
    if state.task_id then pcall(cancel, state.task_id) end
    state.task_id = nil
    pcall(signal.stop_camera)
    if state.capture_camera and is_valid(state.capture_camera) then
        pcall(function() state.capture_camera.enabled = false end)
        pcall(function() state.capture_camera.targetTexture = nil end)
    end
    if state.render_texture and is_valid(state.render_texture) then
        pcall(function() state.render_texture:Release() end)
        pcall(function() state.render_texture:destroy() end)
    end
    if state.readback_texture and is_valid(state.readback_texture) then
        pcall(function() state.readback_texture:destroy() end)
    end
    if state.capture_object and is_valid(state.capture_object) then
        pcall(function() state.capture_object:destroy() end)
    end
    state.capture_object = nil
    state.capture_camera = nil
    state.render_texture = nil
    state.readback_texture = nil
    state.rect_value = nil
    state.capture_backend = nil
end

local function create_capture()
    local capture_object = game_object_class:new("signal_capture_camera")
    if not is_valid(capture_object) then error("could not create capture GameObject") end
    state.capture_object = capture_object
    capture_object:SetActive(false)
    local capture_camera = capture_object:add_component("UnityEngine.Camera")
    if not is_valid(capture_camera) then error("could not add Camera component") end
    state.capture_camera = capture_camera
    local render_texture = render_texture_class:new(config.width, config.height, 24)
    if not is_valid(render_texture) then error("could not create RenderTexture") end
    state.render_texture = render_texture
    local created_ok, created = pcall(function() return render_texture:Create() end)
    if not created_ok or created == false then error("could not create RenderTexture storage") end
    sync_camera()
    capture_camera.targetTexture = render_texture
    state.rect_value = make_rect(capture_camera, config.width, config.height)
    capture_camera.enabled = false
    capture_object:SetActive(true)
    capture_camera.enabled = false
    signal.set_codec(config.codec)
    state.capture_backend = signal.start_render_texture_encoder(render_texture, config.width, config.height, config.fps, config.bitrate)
    if state.capture_backend == "buffer" then
        local readback_texture = texture_class:new(config.width, config.height, 4, false)
        if not is_valid(readback_texture) then error("could not create ReadPixels Texture2D") end
        state.readback_texture = readback_texture
    elseif state.capture_backend ~= "texture" and state.capture_backend ~= "async_buffer" then
        error("unknown encoder input mode: " .. tostring(state.capture_backend))
    end
    print("encoder input", state.capture_backend, "codec", config.codec, "resolution", config.width, config.height, "fps", config.fps, "bitrate", config.bitrate)
end

local function capture_buffer_frame()
    local previous = safe_get(render_texture_class, "active")
    local read_ok, read_error = pcall(function()
        render_texture_class.active = state.render_texture
        state.readback_texture:ReadPixels(state.rect_value, 0, 0)
    end)
    local restore_ok, restore_error = pcall(function() render_texture_class.active = previous end)
    if not read_ok then error("ReadPixels failed: " .. tostring(read_error)) end
    if not restore_ok then error("could not restore RenderTexture.active: " .. tostring(restore_error)) end
    local raw = read_raw_pixels(state.readback_texture, config.width, config.height)
    if not raw then error("could not read RGBA pixels from Texture2D") end
    if not signal.push_rgba(raw, config.width, config.height) then error("H.265 encoder rejected the RGBA frame") end
    state.submitted_frames = state.submitted_frames + 1
end

local function diagnose()
    local info = dev.info()
    print("dev", "tick_hook", tostring(info.tick_hook), "main_pumping", tostring(info.main_pumping), "on_main_thread", tostring(info.on_main_thread))
    local status = signal.camera_status()
    print("encoder", "input", tostring(state.capture_backend), "codec", tostring(status.codec), "input_mode", tostring(status.encoder_input_mode), "ready", tostring(status.encoder_ready), "state", tostring(status.encoder_state), "error", tostring(status.error))
end

local function capture_frame()
    if not state.running then return end
    if not is_valid(state.source) or not is_valid(state.capture_camera) or not is_valid(state.render_texture) then
        print("camera or RenderTexture became invalid, stopping")
        destroy_all()
        return
    end
    sync_camera()
    state.capture_camera:Render()
    state.frame_index = state.frame_index + 1
    if state.capture_backend == "buffer" then
        capture_buffer_frame()
    elseif state.capture_backend == "async_buffer" then
        signal.request_render_texture_readback(state.render_texture)
    end
    local clock = get_time()
    if state.frame_index <= 3 or clock - state.last_diagnose >= 10 then
        state.last_diagnose = clock
        pcall(diagnose)
    end
    if clock - state.last_report >= 5 then
        state.last_report = clock
        print("frames", state.frame_index, "submitted", state.submitted_frames, "backend", state.capture_backend)
    end
end

local function tick()
    if not state.running then return end
    local ok, err = pcall(capture_frame)
    if not ok then
        print("capture error", err)
        destroy_all()
    end
end

function signal_stream_stop()
    destroy_all()
    print("signal H.265 stream stopped")
end

if config.tick_class and config.tick_method and not has_tick_hook() then
    if config.tick_assembly then
        print("tick hook", pcall(set_tick_hook, config.tick_class, config.tick_method, config.tick_assembly))
    else
        print("tick hook", pcall(set_tick_hook, config.tick_class, config.tick_method))
    end
end
pcall(dev.main_tasks, true)

state.source = pick_camera()
assert(state.source and is_valid(state.source), "No Unity Camera found")
print("source camera", safe_get(state.source, "name"))

local ok, err = pcall(create_capture)
if not ok then
    destroy_all()
    error(err)
end

state.running = true
state.last_report = get_time()
state.last_diagnose = 0
local interval = 1 / math.max(1, config.fps)
state.task_id = every(interval, function()
    local queued, queue_error = pcall(main_thread, tick)
    if not queued then tick() end
end)
print("signal H.265 stream started", config.width, config.height, config.fps, state.capture_backend)
