-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--
--                 ./signal_stream_ws.lua
--   Stream a camera. Needs Signal and tick. Unverified

local config = {
    width = 960,
    height = 540,
    fps = 30,
    bitrate = 4000000,
    codec = "h265",
    capture_mode = "auto",
    camera_id = nil,
    camera_name = nil,
    tick_class = "OVRManager",
    tick_method = "LateUpdate",
    tick_assembly = nil
}

local previous_stream_stop = signal_stream_stop

config.width = math.max(320, math.min(1920, math.floor(config.width / 2) * 2))
config.height = math.max(180, math.min(1080, math.floor(config.height / 2) * 2))
config.fps = math.max(5, math.min(60, math.floor(config.fps)))
config.bitrate = math.max(1000000, math.min(30000000, math.floor(config.bitrate)))

if config.codec ~= "h264" and config.codec ~= "h265" then
    error("codec must be h264 or h265")
end

local state = {
    mode = nil,
    source = nil,
    capture_object = nil,
    capture_camera = nil,
    render_texture = nil,
    readback_texture = nil,
    rect = nil,
    task_id = nil,
    watchdog_task_id = nil,
    frame_index = 0,
    submitted_frames = 0,
    last_report = 0,
    running = false,
    encoder_input_mode = nil,
    previous_main_tasks = false,
    main_tasks_changed = false,
    watchdog_pending = false,
    watchdog_stop_requested = false,
    watchdog_started_at = 0,
    watchdog_baseline_frames = 0,
    watchdog_reason = nil,
    stop_pending = false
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

local function as_table(value)
    if type(value) == "table" then return value end
    local ok, converted = pcall(to_table, value)
    if ok and type(converted) == "table" then return converted end
    return {}
end

local function detect_srp()
    local graphics_settings = find_class("UnityEngine.Rendering.GraphicsSettings")
    if not is_valid(graphics_settings) then return nil end
    local ok, pipeline = pcall(function() return graphics_settings.currentRenderPipeline end)
    if not ok then return nil end
    return pipeline ~= nil and is_valid(pipeline)
end

local function select_camera(cameras)
    if config.camera_id then
        for _, camera in ipairs(cameras) do
            if camera.id == config.camera_id then return camera end
        end
    end
    if config.camera_name then
        for _, camera in ipairs(cameras) do
            if camera.name == config.camera_name then return camera end
        end
    end
    for _, camera in ipairs(cameras) do
        if camera.is_main then return camera end
    end
    for _, camera in ipairs(cameras) do
        if camera.active and camera.enabled then return camera end
    end
    for _, camera in ipairs(cameras) do
        if camera.active then return camera end
    end
    return cameras[1]
end

local function find_camera_object(instance_id)
    local ok, found = pcall(find_objects_of_type, "UnityEngine.Camera")
    if not ok or not found then return nil end
    for _, camera in ipairs(as_table(found)) do
        if is_valid(camera) then
            local id_ok, id = pcall(function() return camera:GetInstanceID() end)
            if id_ok and id == instance_id then return camera end
        end
    end
    return nil
end

local function read_raw_pixels(texture, width, height)
    local pixels = texture:GetPixels32()
    if not pixels then return nil end
    local ok, address = pcall(function() return pixels.addr end)
    if not ok or type(address) ~= "number" then
        local hex = tostring(pixels):match("@ 0x(%x+)")
        if hex then address = tonumber(hex, 16) end
    end
    if type(address) ~= "number" then return nil end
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

local function sync_camera(source, target)
    if not is_valid(source) or not is_valid(target) then return false end
    safe_set(target, "fieldOfView", safe_get(source, "fieldOfView"))
    safe_set(target, "nearClipPlane", safe_get(source, "nearClipPlane"))
    safe_set(target, "farClipPlane", safe_get(source, "farClipPlane"))
    safe_set(target, "orthographic", safe_get(source, "orthographic"))
    safe_set(target, "orthographicSize", safe_get(source, "orthographicSize"))
    safe_set(target, "aspect", safe_get(source, "aspect"))
    safe_set(target, "cullingMask", safe_get(source, "cullingMask"))
    safe_set(target, "clearFlags", safe_get(source, "clearFlags"))
    safe_set(target, "backgroundColor", safe_get(source, "backgroundColor"))
    safe_set(target, "depthTextureMode", safe_get(source, "depthTextureMode"))
    safe_set(target, "renderingPath", safe_get(source, "renderingPath"))
    safe_set(target, "allowHDR", safe_get(source, "allowHDR"))
    safe_set(target, "allowMSAA", safe_get(source, "allowMSAA"))
    safe_set(target, "useOcclusionCulling", safe_get(source, "useOcclusionCulling"))
    safe_set(target, "stereoTargetEye", 0)
    return true
end

local function destroy_manual_capture()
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
    state.rect = nil
    state.encoder_input_mode = nil
end

local function restore_main_tasks()
    if state.main_tasks_changed then
        pcall(dev.main_tasks, state.previous_main_tasks)
        state.main_tasks_changed = false
    end
end

local function stop_stream_main()
    state.running = false
    state.stop_pending = false
    if state.task_id then
        pcall(cancel, state.task_id)
        state.task_id = nil
    end
    if state.watchdog_task_id then
        pcall(cancel, state.watchdog_task_id)
        state.watchdog_task_id = nil
    end
    if state.mode == "native" or state.mode == "manual" then
        pcall(signal.stop_camera)
    end
    if state.mode == "manual" then
        destroy_manual_capture()
    end
    state.mode = nil
    state.watchdog_pending = false
    state.watchdog_stop_requested = false
    state.watchdog_reason = nil
    restore_main_tasks()
    print("Signal stream stopped")
end

local function dispatch_main(callback, stop_on_error)
    local info_ok, info = pcall(dev.info)
    if info_ok and info and info.on_main_thread then
        local ok, err = pcall(callback)
        if not ok then
            print("Signal main-thread callback failed", err)
            if stop_on_error and state.running then stop_stream_main() end
        end
        return ok, err
    end
    local queued, queue_error = pcall(main_thread, function()
        local ok, err = pcall(callback)
        if not ok then
            print("Signal main-thread callback failed", err)
            if stop_on_error and state.running then stop_stream_main() end
        end
    end)
    if not queued then
        print("Signal main-thread dispatch failed", queue_error)
        return false, queue_error
    end
    return true
end

local function ensure_main_thread_scheduler()
    if not has_tick_hook() then
        local ok, result
        if config.tick_assembly then
            ok, result = pcall(set_tick_hook, config.tick_class, config.tick_method, config.tick_assembly)
        else
            ok, result = pcall(set_tick_hook, config.tick_class, config.tick_method)
        end
        if not ok or result ~= true and not has_tick_hook() then
            error("Could not install the Unity main-thread tick hook: " .. tostring(result))
        end
    end
    if not state.main_tasks_changed then
        state.previous_main_tasks = dev.main_tasks()
        dev.main_tasks(true)
        state.main_tasks_changed = true
    end
end

local function capture_buffer_frame()
    local render_texture_class = find_class("UnityEngine.RenderTexture")
    local previous_active = safe_get(render_texture_class, "active")
    local read_ok, read_error = pcall(function()
        render_texture_class.active = state.render_texture
        state.readback_texture:ReadPixels(state.rect, 0, 0)
    end)
    local restore_ok, restore_error = pcall(function()
        render_texture_class.active = previous_active
    end)
    if not read_ok then error("ReadPixels failed: " .. tostring(read_error)) end
    if not restore_ok then error("Could not restore RenderTexture.active: " .. tostring(restore_error)) end
    local raw = read_raw_pixels(state.readback_texture, config.width, config.height)
    if not raw then error("Could not read the RGBA pixel buffer from Texture2D") end
    if not signal.push_rgba(raw, config.width, config.height) then
        error("The native video encoder rejected the RGBA frame")
    end
    state.submitted_frames = state.submitted_frames + 1
end

local function diagnose()
    local info = dev.info()
    local status = signal.camera_status()
    print("Signal scheduler", "tick_hook", tostring(info.tick_hook), "main_pumping", tostring(info.main_pumping), "on_main_thread", tostring(info.on_main_thread))
    print("Signal encoder", "mode", tostring(state.mode), "input", tostring(state.encoder_input_mode), "codec", tostring(status.codec), "input_mode", tostring(status.encoder_input_mode), "ready", tostring(status.encoder_ready), "state", tostring(status.encoder_state), "captured", tostring(status.captured_frames), "submitted", tostring(status.submitted_input_frames), "dropped", tostring(status.dropped_input_frames), "error", tostring(status.error))
    if status.encoder_state == 3 or status.error and status.error ~= "" then
        error("Signal encoder failed: " .. tostring(status.error))
    end
end

local function capture_manual_frame()
    if not state.running or state.mode ~= "manual" then return end
    if not is_valid(state.source) or not is_valid(state.capture_camera) or not is_valid(state.render_texture) then
        error("The source camera or manual capture objects became invalid")
    end
    sync_camera(state.source, state.capture_camera)
    state.capture_camera:Render()
    if state.encoder_input_mode == "buffer" then
        capture_buffer_frame()
    elseif state.encoder_input_mode ~= "texture" then
        error("Unknown Signal encoder input mode: " .. tostring(state.encoder_input_mode))
    end
    state.frame_index = state.frame_index + 1
    local clock = get_time()
    if state.frame_index <= 3 or state.frame_index % (config.fps * 10) == 0 then
        diagnose()
    end
    if clock - state.last_report >= 5 then
        state.last_report = clock
        print("Signal manual frames", state.frame_index, "submitted", state.submitted_frames, "backend", state.encoder_input_mode)
    end
end

local function start_manual(selected_camera)
    local srp = detect_srp()
    if srp == nil then
        error("Could not determine whether this game uses a Scriptable Render Pipeline")
    end
    if srp then
        error("The Lua Camera.Render fallback is only supported by the Built-in Render Pipeline; use capture_mode = native for URP or HDRP")
    end

    local selected_ok, selected = pcall(signal.select_camera, selected_camera.id)
    if not selected_ok then error("Could not select the source Unity Camera: " .. tostring(selected)) end
    state.source = find_camera_object(selected_camera.id)
    if not is_valid(state.source) then error("Could not resolve the selected Unity Camera object") end

    local game_object_class = find_class("UnityEngine.GameObject")
    local render_texture_class = find_class("UnityEngine.RenderTexture")
    local texture_class = find_class("UnityEngine.Texture2D")
    local rect_class = find_class("UnityEngine.Rect")
    if not is_valid(game_object_class) or not is_valid(render_texture_class) then
        error("Required Unity GameObject or RenderTexture class is unavailable")
    end

    local create_ok, create_error = pcall(function()
        local capture_object = game_object_class:new("signal_capture_camera")
        if not is_valid(capture_object) then error("Could not create the capture GameObject") end
        state.capture_object = capture_object
        capture_object:SetActive(false)

        local capture_camera = capture_object:add_component("UnityEngine.Camera")
        if not is_valid(capture_camera) then error("Could not create the capture Camera component") end
        state.capture_camera = capture_camera

        local source_transform = safe_get(state.source, "transform")
        local capture_transform = safe_get(capture_object, "transform")
        if not is_valid(source_transform) or not is_valid(capture_transform) then
            error("The source or capture camera Transform is invalid")
        end
        capture_transform:SetParent(source_transform, false)
        capture_transform.localPosition = vec3(0, 0, 0)
        capture_transform.localRotation = quat(0, 0, 0, 1)

        local render_texture = render_texture_class:new(config.width, config.height, 24)
        if not is_valid(render_texture) then error("Could not create the RenderTexture") end
        state.render_texture = render_texture
        local rt_ok, rt_result = pcall(function() return render_texture:Create() end)
        if not rt_ok or rt_result == false then error("RenderTexture.Create failed") end

        sync_camera(state.source, capture_camera)
        capture_camera.targetTexture = render_texture
        capture_camera.enabled = false
        capture_object:SetActive(true)
        capture_camera.enabled = false

        signal.set_codec(config.codec)
        state.encoder_input_mode = signal.start_render_texture_encoder(render_texture, config.width, config.height, config.fps, config.bitrate)
        if state.encoder_input_mode == "buffer" then
            if not is_valid(texture_class) or not is_valid(rect_class) then
                error("Texture2D and Rect classes are required by the RGBA buffer capture backend")
            end
            state.rect = rect_class:new(0, 0, config.width, config.height)
            if not is_valid(state.rect) then error("Could not create the capture Rect") end
            local readback_texture = texture_class:new(config.width, config.height, 4, false)
            if not is_valid(readback_texture) then error("Could not create the RGBA readback Texture2D") end
            state.readback_texture = readback_texture
        elseif state.encoder_input_mode ~= "texture" then
            error("Unknown native encoder input mode: " .. tostring(state.encoder_input_mode))
        end
    end)
    if not create_ok then
        pcall(signal.stop_camera)
        destroy_manual_capture()
        error(create_error)
    end

    state.mode = "manual"
    state.running = true
    state.frame_index = 0
    state.submitted_frames = 0
    state.last_report = get_time()
    local interval = 1 / math.max(1, config.fps)
    state.task_id = every(interval, function()
        dispatch_main(capture_manual_frame, true)
    end)
    local status = signal.camera_status()
    print("Signal manual capture started", selected_camera.name, selected_camera.id, config.width, config.height, config.fps, state.encoder_input_mode, status.codec)
end

local function stop_native_watchdog()
    if state.watchdog_task_id then
        pcall(cancel, state.watchdog_task_id)
        state.watchdog_task_id = nil
    end
    state.watchdog_pending = false
end

local function native_watchdog_tick(selected_camera)
    if not state.running or state.mode ~= "native" then
        stop_native_watchdog()
        restore_main_tasks()
        return
    end

    local current = signal.camera_status()
    local failed = current.encoder_state == 3 or current.error and current.error ~= ""
    if not failed and (current.captured_frames or 0) > state.watchdog_baseline_frames then
        stop_native_watchdog()
        restore_main_tasks()
        print("Signal native capture is receiving frames", current.codec, current.captured_frames)
        return
    end

    local expired = get_time() - state.watchdog_started_at >= 8
    if not failed and not expired then return end

    if not state.watchdog_stop_requested then
        state.watchdog_stop_requested = true
        state.watchdog_reason = current.error and current.error ~= "" and current.error or "native capture produced no frames within 8 seconds"
        pcall(signal.stop_camera)
        return
    end

    local stopped_status = signal.camera_status()
    if stopped_status.readback_pending then return end

    stop_native_watchdog()
    state.mode = nil
    state.running = false
    if detect_srp() == false then
        print("Signal native capture failed, switching to the selected-codec RenderTexture fallback", state.watchdog_reason)
        local fallback_ok, fallback_error = pcall(start_manual, selected_camera)
        if not fallback_ok then
            print("Signal H.265 fallback failed", fallback_error)
            stop_stream_main()
        end
    else
        print("Signal native capture failed and no Built-in Render Pipeline fallback is available", state.watchdog_reason)
        stop_stream_main()
    end
end

local function start_native(selected_camera)
    signal.set_codec(config.codec)
    local selected_ok, selected_error = pcall(signal.select_camera, selected_camera.id)
    if not selected_ok then return false, tostring(selected_error) end
    local start_ok, result = pcall(signal.start_camera, config.width, config.height, config.fps, config.bitrate)
    if not start_ok or result ~= true then
        pcall(signal.stop_camera)
        return false, tostring(result)
    end

    state.mode = "native"
    state.running = true
    local status = signal.camera_status()
    print("Signal native capture started", selected_camera.name, selected_camera.id, status.capture_backend, status.width, status.height, status.fps, status.codec)

    if config.capture_mode == "auto" then
        state.watchdog_baseline_frames = status.captured_frames or 0
        state.watchdog_started_at = get_time()
        state.watchdog_stop_requested = false
        state.watchdog_reason = nil
        state.watchdog_task_id = every(0.5, function()
            if state.watchdog_pending then return end
            state.watchdog_pending = true
            local queued, queue_error = dispatch_main(function()
                state.watchdog_pending = false
                native_watchdog_tick(selected_camera)
            end, true)
            if not queued then
                state.watchdog_pending = false
                print("Signal native watchdog dispatch failed", queue_error)
            end
        end)
    else
        restore_main_tasks()
    end
    return true
end

local function start_stream()
    local previous_status = signal.camera_status()
    if previous_status.running then
        signal.stop_camera()
        previous_status = signal.camera_status()
    end
    if previous_status.readback_pending then
        error("The previous Signal GPU readback is still completing. Run the script again after it has finished.")
    end

    local cameras = signal.refresh_cameras(true)
    assert(#cameras > 0, "No Unity cameras were found. Check signal.camera_diagnostics().")
    local selected_camera = select_camera(cameras)
    assert(selected_camera, "No suitable Unity camera was found")

    if config.capture_mode ~= "manual" then
        local native_ok, native_error = start_native(selected_camera)
        if native_ok then return end
        if config.capture_mode == "native" then
            error("Native Signal capture failed: " .. tostring(native_error))
        end
        local failed_status = signal.camera_status()
        if failed_status.readback_pending then
            error("Native Signal capture stopped with a GPU readback still pending. Retry after it completes: " .. tostring(native_error))
        end
        if detect_srp() ~= false then
            error("Native Signal capture failed and the Lua RenderTexture fallback is unavailable for this render pipeline: " .. tostring(native_error))
        end
        print("Native Signal capture unavailable, using the H.265 RenderTexture fallback", native_error)
    end

    start_manual(selected_camera)
end

if config.capture_mode ~= "auto" and config.capture_mode ~= "native" and config.capture_mode ~= "manual" then
    error("capture_mode must be auto, native, or manual")
end

ensure_main_thread_scheduler()

function signal_stream_stop()
    state.running = false
    if state.task_id then
        pcall(cancel, state.task_id)
        state.task_id = nil
    end
    if state.watchdog_task_id then
        pcall(cancel, state.watchdog_task_id)
        state.watchdog_task_id = nil
    end
    if state.stop_pending then return end
    state.stop_pending = true
    local queued, queue_error = dispatch_main(stop_stream_main, false)
    if not queued then
        state.stop_pending = false
        print("Signal stop dispatch failed", queue_error)
    end
end

local startup_ok, startup_error = pcall(main_thread, function()
    if type(previous_stream_stop) == "function" then
        pcall(previous_stream_stop)
        pcall(dev.main_tasks, true)
    end
    local ok, err = pcall(start_stream)
    if not ok then
        print("Signal stream startup failed", err)
        stop_stream_main()
    end
end)
if not startup_ok then
    restore_main_tasks()
    error("Could not schedule Signal startup on the Unity main thread: " .. tostring(startup_error))
end
