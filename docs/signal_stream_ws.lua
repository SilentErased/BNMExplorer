local config = {
    width = 960,
    height = 540,
    fps = 30,
    bitrate = 4000000,
    jpeg_quality = 65,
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
config.jpeg_quality = math.max(1, math.min(100, math.floor(config.jpeg_quality)))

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
    running = false,
    previous_main_tasks = false,
    main_tasks_changed = false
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
end

local ensure_main_thread_scheduler
local start_manual

local function stop_stream()
    state.running = false
    if state.task_id then
        pcall(cancel, state.task_id)
        state.task_id = nil
    end
    if state.watchdog_task_id then
        pcall(cancel, state.watchdog_task_id)
        state.watchdog_task_id = nil
    end
    if state.mode == "native" then
        pcall(signal.stop_camera)
    elseif state.mode == "manual" then
        destroy_manual_capture()
    end
    if state.main_tasks_changed then
        pcall(dev.main_tasks, state.previous_main_tasks)
        state.main_tasks_changed = false
    end
    state.mode = nil
    print("Signal stream stopped")
end

function signal_stream_stop()
    stop_stream()
end

local function start_native(selected_camera)
    signal.select_camera(selected_camera.id)
    local ok, result = pcall(signal.start_camera, config.width, config.height, config.fps, config.bitrate)
    if not ok or result ~= true then
        pcall(signal.stop_camera)
        return false, tostring(result)
    end
    state.mode = "native"
    state.running = true
    local status = signal.camera_status()
    print("Signal native capture started", selected_camera.name, selected_camera.id, status.capture_backend, status.width, status.height, status.fps)
    if config.capture_mode == "auto" then
        local scheduler_ok, scheduler_error = pcall(ensure_main_thread_scheduler)
        if not scheduler_ok then
            print("Signal native watchdog unavailable", scheduler_error)
            return true
        end
        local baseline_frames = status.captured_frames or 0
        local started_at = get_time()
        local stop_requested = false
        local function native_watchdog_tick()
            if not state.running or state.mode ~= "native" then
                if state.watchdog_task_id then pcall(cancel, state.watchdog_task_id) end
                state.watchdog_task_id = nil
                if state.main_tasks_changed then
                    pcall(dev.main_tasks, state.previous_main_tasks)
                    state.main_tasks_changed = false
                end
                return
            end
            local current = signal.camera_status()
            if (current.captured_frames or 0) > baseline_frames then
                pcall(cancel, state.watchdog_task_id)
                state.watchdog_task_id = nil
                if state.main_tasks_changed then
                    pcall(dev.main_tasks, state.previous_main_tasks)
                    state.main_tasks_changed = false
                end
                return
            end
            local failed = current.encoder_state == 3 or (current.error and current.error ~= "")
            local expired = get_time() - started_at >= 8
            if not failed and not expired then return end
            if not stop_requested then
                stop_requested = true
                signal.stop_camera()
                return
            end
            if current.readback_pending then return end
            pcall(cancel, state.watchdog_task_id)
            state.watchdog_task_id = nil
            state.mode = nil
            state.running = false
            local reason = current.error and current.error ~= "" and current.error or "native capture produced no frames within 8 seconds"
            if detect_srp() == false then
                print("Native capture failed, switching to the Built-in Render Pipeline fallback", reason)
                local fallback_ok, fallback_error = pcall(start_manual, selected_camera)
                if not fallback_ok then
                    print("Signal fallback failed", fallback_error)
                    stop_stream()
                end
            else
                print("Native capture failed and no compatible Lua fallback is available", reason)
                stop_stream()
            end
        end
        state.watchdog_task_id = every(0.5, function()
            local watch_ok, watch_error = pcall(native_watchdog_tick)
            if not watch_ok then
                print("Signal watchdog error", watch_error)
                stop_stream()
            end
        end)
    end
    return true
end

local function copy_camera_settings(source, target)
    local copied = pcall(function() target:CopyFrom(source) end)
    if not copied then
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
    end
    safe_set(target, "stereoTargetEye", 0)
    safe_set(target, "targetTexture", state.render_texture)
    safe_set(target, "enabled", false)
end

local function create_manual_capture(source)
    local game_object_class = find_class("UnityEngine.GameObject")
    local render_texture_class = find_class("UnityEngine.RenderTexture")
    local texture_class = find_class("UnityEngine.Texture2D")
    local rect_class = find_class("UnityEngine.Rect")
    if not is_valid(game_object_class) or not is_valid(render_texture_class) or not is_valid(texture_class) or not is_valid(rect_class) then
        error("Required Unity camera capture classes are unavailable")
    end

    local capture_object = game_object_class:new("signal_capture_camera")
    if not is_valid(capture_object) then error("Could not create the capture GameObject") end
    state.capture_object = capture_object
    capture_object:SetActive(false)

    local capture_camera = capture_object:add_component("UnityEngine.Camera")
    if not is_valid(capture_camera) then error("Could not create the capture Camera component") end
    state.capture_camera = capture_camera

    local source_transform = safe_get(source, "transform")
    local capture_transform = safe_get(capture_object, "transform")
    if not is_valid(source_transform) or not is_valid(capture_transform) then error("The selected camera Transform is invalid") end
    capture_transform:SetParent(source_transform, false)
    capture_transform.localPosition = vec3(0, 0, 0)
    capture_transform.localRotation = quat(0, 0, 0, 1)

    local render_texture = render_texture_class:new(config.width, config.height, 24)
    if not is_valid(render_texture) then error("Could not create the RenderTexture") end
    state.render_texture = render_texture
    local create_ok, create_result = pcall(function() return render_texture:Create() end)
    if not create_ok or create_result == false then error("RenderTexture.Create failed") end

    local readback_texture = texture_class:new(config.width, config.height, 4, false)
    if not is_valid(readback_texture) then error("Could not create the readback Texture2D") end
    state.readback_texture = readback_texture
    state.rect = rect_class:new(0, 0, config.width, config.height)
    if not is_valid(state.rect) then error("Could not create the capture Rect") end

    copy_camera_settings(source, capture_camera)
    capture_object:SetActive(true)
    capture_camera.enabled = false
end

ensure_main_thread_scheduler = function()
    if state.main_tasks_changed then return true end
    local hook_ready = has_tick_hook()
    if not hook_ready and config.tick_class and config.tick_method then
        local ok, result
        if config.tick_assembly then
            ok, result = pcall(set_tick_hook, config.tick_class, config.tick_method, config.tick_assembly)
        else
            ok, result = pcall(set_tick_hook, config.tick_class, config.tick_method)
        end
        hook_ready = (ok and result == true) or has_tick_hook()
    end
    if not hook_ready then
        error("Manual capture requires a valid Unity main-thread tick hook. Configure tick_class and tick_method for this game.")
    end
    state.previous_main_tasks = dev.main_tasks()
    dev.main_tasks(true)
    state.main_tasks_changed = true
    return true
end

local function capture_manual_frame()
    if not state.running then return end
    if not is_valid(state.source) or not is_valid(state.capture_camera) or not is_valid(state.render_texture) or not is_valid(state.readback_texture) then
        error("A capture camera or texture became invalid")
    end

    copy_camera_settings(state.source, state.capture_camera)
    state.capture_camera:Render()

    local render_texture_class = find_class("UnityEngine.RenderTexture")
    local previous_active = safe_get(render_texture_class, "active")
    local read_ok, read_error = pcall(function()
        render_texture_class.active = state.render_texture
        state.readback_texture:ReadPixels(state.rect, 0, 0)
    end)
    pcall(function() render_texture_class.active = previous_active end)
    if not read_ok then error("ReadPixels failed: " .. tostring(read_error)) end

    local image_conversion_class = find_class("UnityEngine.ImageConversion")
    local encoded = image_conversion_class.EncodeToJPG(state.readback_texture, config.jpeg_quality)
    if not encoded then error("ImageConversion.EncodeToJPG returned nil") end
    local data_ok, data = pcall(array_to_string, encoded)
    if not data_ok or type(data) ~= "string" or #data < 4 or data:byte(1) ~= 0xFF or data:byte(2) ~= 0xD8 then
        error("Could not read a valid JPEG byte array")
    end

    signal.push_frame(data, "image/jpeg")
    state.frame_index = state.frame_index + 1
    if state.frame_index == 1 or state.frame_index % (config.fps * 10) == 0 then
        print("Signal manual frames", state.frame_index, "bytes", #data)
    end
end

start_manual = function(selected_camera)
    local srp = detect_srp()
    if srp == nil then error("Could not determine whether this game uses a Scriptable Render Pipeline") end
    if srp then error("Manual Camera.Render capture is not supported by URP or HDRP. Fix the native capture path or use capture_mode = native.") end

    state.source = find_camera_object(selected_camera.id)
    if not state.source then error("Could not resolve the selected Unity Camera object") end

    ensure_main_thread_scheduler()
    local ok, err = pcall(create_manual_capture, state.source)
    if not ok then
        destroy_manual_capture()
        pcall(dev.main_tasks, state.previous_main_tasks)
        state.main_tasks_changed = false
        error(err)
    end

    state.mode = "manual"
    state.running = true
    local interval = 1 / math.max(1, config.fps)
    state.task_id = every(interval, function()
        local ok_frame, frame_error = pcall(capture_manual_frame)
        if not ok_frame then
            print("Signal manual capture error", frame_error)
            stop_stream()
        end
    end)
    print("Signal manual capture started", selected_camera.name, selected_camera.id, config.width, config.height, config.fps)
end

if config.capture_mode ~= "auto" and config.capture_mode ~= "native" and config.capture_mode ~= "manual" then
    error("capture_mode must be auto, native, or manual")
end

if type(previous_stream_stop) == "function" then pcall(previous_stream_stop) end
local previous_status = signal.camera_status()
if previous_status.running then
    signal.stop_camera()
    previous_status = signal.camera_status()
end
if previous_status.readback_pending then
    error("The previous Signal GPU readback is still completing. Run this script again after it has finished.")
end
local cameras = signal.refresh_cameras(true)
assert(#cameras > 0, "No Unity cameras were found. Check signal.camera_diagnostics().")
local selected_camera = select_camera(cameras)
assert(selected_camera, "No suitable Unity camera was found")

if config.capture_mode ~= "manual" then
    local native_ok, native_error = start_native(selected_camera)
    if native_ok then return end
    if config.capture_mode == "native" then error("Native Signal capture failed: " .. tostring(native_error)) end
    local failed_status = signal.camera_status()
    if failed_status.readback_pending then
        error("Native Signal capture stopped with a GPU readback still pending. Retry after it completes: " .. tostring(native_error))
    end
    local srp = detect_srp()
    if srp ~= false then
        error("Native Signal capture failed and Lua Camera.Render fallback is unavailable for this render pipeline: " .. tostring(native_error))
    end
    print("Native capture unavailable, using the Built-in Render Pipeline fallback", native_error)
end

start_manual(selected_camera)
