local config = {
    codec = "h264",
    native_width = 960,
    native_height = 540,
    native_fps = 30,
    native_bitrate = 4000000,
    camera_name = nil,
    tick_class = "OVRManager",
    tick_method = "LateUpdate",
    tick_assembly = nil,
    move_speed = 3,
    fast_multiplier = 4,
    look_sensitivity = 0.12
}

local previous_stream_stop = signal_stream_stop

config.native_width = math.max(320, math.min(1920, math.floor(config.native_width / 2) * 2))
config.native_height = math.max(180, math.min(1080, math.floor(config.native_height / 2) * 2))
config.native_fps = math.max(5, math.min(60, math.floor(config.native_fps)))
config.native_bitrate = math.max(1000000, math.min(30000000, math.floor(config.native_bitrate)))

if config.codec ~= "h264" and config.codec ~= "h265" then
    error("codec must be h264 or h265")
end

local state = {
    source = nil,
    task_id = nil,
    start_task_id = nil,
    retry_task_id = nil,
    cleanup_task_id = nil,
    last_report = get_time(),
    last_move = get_time(),
    running = false,
    main_tasks_changed = false,
    previous_main_tasks = false,
    yaw = 0,
    pitch = 0,
    pos_x = 0,
    pos_y = 0,
    pos_z = 0,
    keys = {},
    reset_latch = false,
    start_attempts = 0,
    view_dirty = false
}

local bindings = {
    forward = {"KeyW", "W", "w"},
    back = {"KeyS", "S", "s"},
    left = {"KeyA", "A", "a"},
    right = {"KeyD", "D", "d"},
    up = {"Space", " ", "KeyE", "E", "e"},
    down = {"ControlLeft", "ControlRight", "Control", "KeyQ", "Q", "q"},
    fast = {"ShiftLeft", "ShiftRight", "Shift"},
    reset = {"KeyR", "R", "r"}
}

local camera_class = find_class("UnityEngine.Camera")

local function safe_get(object, name)
    local ok, value = pcall(function() return object[name] end)
    if ok then return value end
    return nil
end

local function as_table(value)
    if type(value) == "table" then return value end
    local ok, converted = pcall(to_table, value)
    if ok and type(converted) == "table" then return converted end
    return {}
end

local function held(name)
    for _, id in ipairs(bindings[name]) do
        if state.keys[id] then return true end
    end
    return false
end

local function list_cameras()
    local result = {}
    local ok, found = pcall(find_objects_of_type, "UnityEngine.Camera")
    if not ok or not found then return result end
    for _, camera in ipairs(as_table(found)) do
        if is_valid(camera) then
            result[#result + 1] = camera
        end
    end
    return result
end

local function pick_camera()
    if config.camera_name then
        for _, camera in ipairs(list_cameras()) do
            if safe_get(camera, "name") == config.camera_name then return camera end
        end
        error("Camera not found: " .. tostring(config.camera_name))
    end

    local main_camera = safe_get(camera_class, "main")
    if main_camera and is_valid(main_camera) then return main_camera end

    local cameras = list_cameras()
    for _, camera in ipairs(cameras) do
        if safe_get(camera, "enabled") then return camera end
    end
    return cameras[1]
end

local function apply_view()
    local ok, result = pcall(signal.set_view_transform, state.pos_x, state.pos_y, state.pos_z, state.yaw, state.pitch)
    if not ok or result ~= true then
        error("Could not apply native free camera transform: " .. tostring(result))
    end
    state.view_dirty = false
end

local function reset_to_source()
    if not is_valid(state.source) then return false end
    local transform = safe_get(state.source, "transform")
    if not transform or not is_valid(transform) then return false end
    local position = safe_get(transform, "position")
    local euler = safe_get(transform, "eulerAngles")
    if not position or not euler then return false end

    state.pos_x = position.x
    state.pos_y = position.y
    state.pos_z = position.z
    local pitch = euler.x or 0
    if pitch > 180 then pitch = pitch - 360 end
    state.pitch = math.max(-89, math.min(89, pitch))
    state.yaw = euler.y or 0
    state.view_dirty = true
    if state.running then apply_view() end
    return true
end

local function update_fly()
    local clock = get_time()
    local dt = math.min(0.25, math.max(0, clock - state.last_move))
    state.last_move = clock

    if held("reset") then
        if not state.reset_latch then
            state.reset_latch = true
            if not reset_to_source() then error("Could not reset free camera to the source camera") end
        end
    else
        state.reset_latch = false
    end

    local yaw_rad = math.rad(state.yaw)
    local pitch_rad = math.rad(state.pitch)
    local sin_yaw = math.sin(yaw_rad)
    local cos_yaw = math.cos(yaw_rad)
    local sin_pitch = math.sin(pitch_rad)
    local cos_pitch = math.cos(pitch_rad)
    local forward_x = cos_pitch * sin_yaw
    local forward_y = -sin_pitch
    local forward_z = cos_pitch * cos_yaw
    local right_x = cos_yaw
    local right_z = -sin_yaw
    local axis_forward = (held("forward") and 1 or 0) - (held("back") and 1 or 0)
    local axis_right = (held("right") and 1 or 0) - (held("left") and 1 or 0)
    local axis_up = (held("up") and 1 or 0) - (held("down") and 1 or 0)
    local move_x = forward_x * axis_forward + right_x * axis_right
    local move_y = forward_y * axis_forward + axis_up
    local move_z = forward_z * axis_forward + right_z * axis_right
    local length = math.sqrt(move_x * move_x + move_y * move_y + move_z * move_z)

    if length > 0 then
        local speed = config.move_speed * (held("fast") and config.fast_multiplier or 1)
        local scale = speed * dt / length
        state.pos_x = state.pos_x + move_x * scale
        state.pos_y = state.pos_y + move_y * scale
        state.pos_z = state.pos_z + move_z * scale
        state.view_dirty = true
    end

    if state.view_dirty then apply_view() end
end

local function register_input()
    signal.keyboard(function(key, key_state, event)
        local down = key_state == "down"
        local code = event and event.code
        if key and key ~= "" then state.keys[key] = down or nil end
        if code and code ~= "" then state.keys[code] = down or nil end
    end)
    signal.mouse_move(function(dx, dy)
        state.yaw = state.yaw + dx * config.look_sensitivity
        state.pitch = math.max(-89, math.min(89, state.pitch + dy * config.look_sensitivity))
        state.view_dirty = true
    end)
end

local function unregister_input()
    pcall(signal.keyboard, nil)
    pcall(signal.mouse_move, nil)
    state.keys = {}
end

local function restore_scheduler()
    if state.main_tasks_changed then
        pcall(dev.main_tasks, state.previous_main_tasks)
        state.main_tasks_changed = false
    end
end

local function finish_stop()
    if state.cleanup_task_id then
        pcall(cancel, state.cleanup_task_id)
        state.cleanup_task_id = nil
    end
    state.source = nil
    restore_scheduler()
    print("Signal native free camera stopped")
end

local function stop_stream_impl()
    state.running = false
    if state.task_id then
        pcall(cancel, state.task_id)
        state.task_id = nil
    end
    if state.start_task_id then
        pcall(cancel, state.start_task_id)
        state.start_task_id = nil
    end
    if state.retry_task_id then
        pcall(cancel, state.retry_task_id)
        state.retry_task_id = nil
    end
    unregister_input()

    local status_ok, status = pcall(signal.camera_status)
    if status_ok and status.running then
        pcall(signal.stop_camera)
        status_ok, status = pcall(signal.camera_status)
    end

    if status_ok and status.readback_pending then
        if not state.cleanup_task_id then
            state.cleanup_task_id = every(0.05, function()
                local ok, current = pcall(signal.camera_status)
                if ok and not current.readback_pending then finish_stop() end
            end)
        end
        return
    end

    finish_stop()
end

function signal_stream_stop()
    state.running = false
    if state.task_id then
        pcall(cancel, state.task_id)
        state.task_id = nil
    end
    local ok, err = pcall(main_thread, stop_stream_impl)
    if not ok then print("Signal stop queue failed", err) end
end

local function ensure_main_thread_scheduler()
    local hook_ready = has_tick_hook()
    if not hook_ready then
        local ok, result
        if config.tick_assembly then
            ok, result = pcall(set_tick_hook, config.tick_class, config.tick_method, config.tick_assembly)
        else
            ok, result = pcall(set_tick_hook, config.tick_class, config.tick_method)
        end
        hook_ready = (ok and result == true) or has_tick_hook()
        if not hook_ready then
            error("Could not install the Unity main-thread tick hook: " .. tostring(result))
        end
    end
    if not state.main_tasks_changed then
        state.previous_main_tasks = dev.main_tasks()
        dev.main_tasks(true)
        state.main_tasks_changed = true
    end
end

local function tick()
    if not state.running then return end
    if not is_valid(state.source) then error("The source Unity Camera became invalid") end
    update_fly()

    local clock = get_time()
    if clock - state.last_report >= 5 then
        state.last_report = clock
        local status = signal.camera_status()
        print("Signal", config.codec, "running", status.running, "encoder_ready", status.encoder_ready, "backend", status.capture_backend, "frames", status.captured_frames, "error", status.error)
        if status.encoder_state == 3 or not status.running then
            error(status.error ~= "" and status.error or "native encoder stopped")
        end
    end
end

local function start_stream_impl()
    ensure_main_thread_scheduler()

    local status = signal.camera_status()
    if status.encoder_state and status.encoder_state ~= 0 and signal_active_codec ~= config.codec then
        error("A native encoder was already initialized in this game process with an unknown or different codec. Restart the game before selecting " .. config.codec .. ".")
    end
    if status.running then
        signal.stop_camera()
        status = signal.camera_status()
    end
    if status.readback_pending then
        state.start_attempts = state.start_attempts + 1
        if state.start_attempts > 50 then error("The previous Signal GPU readback did not finish") end
        state.retry_task_id = after(0.1, function()
            state.retry_task_id = nil
            main_thread(function()
                local ok, err = pcall(start_stream_impl)
                if not ok then
                    print("Signal native free camera start failed", err)
                    stop_stream_impl()
                end
            end)
        end)
        return
    end

    state.source = pick_camera()
    assert(state.source and is_valid(state.source), "No Unity Camera found")
    local selected = signal.select_camera(state.source)
    if not selected or not selected.id then error("Native Signal could not select the source Unity Camera") end
    signal.set_codec(config.codec)

    local start_ok, start_result = pcall(signal.start_camera, config.native_width, config.native_height, config.native_fps, config.native_bitrate)
    if not start_ok or start_result ~= true then
        pcall(signal.stop_camera)
        error("signal.start_camera failed: " .. tostring(start_result))
    end

    if not reset_to_source() then
        pcall(signal.stop_camera)
        error("Could not read the source camera transform")
    end
    apply_view()

    signal_active_codec = config.codec
    state.running = true
    state.last_move = get_time()
    state.last_report = get_time()
    register_input()

    local status_after_start = signal.camera_status()
    print("Signal native camera started", config.codec, selected.id, selected.name, status_after_start.capture_backend, status_after_start.width, status_after_start.height, status_after_start.fps, "encoder_ready", status_after_start.encoder_ready)
end

local function start_stream_entry()
    state.start_task_id = nil
    local ok, err = pcall(start_stream_impl)
    if not ok then
        print("Signal native free camera start failed", err)
        stop_stream_impl()
    end
end

if not has_tick_hook() then
    local hook_ok, hook_result
    if config.tick_assembly then
        hook_ok, hook_result = pcall(set_tick_hook, config.tick_class, config.tick_method, config.tick_assembly)
    else
        hook_ok, hook_result = pcall(set_tick_hook, config.tick_class, config.tick_method)
    end
    if not hook_ok or hook_result ~= true then
        error("Could not install the Unity main-thread tick hook: " .. tostring(hook_result))
    end
end

if type(previous_stream_stop) == "function" then
    pcall(previous_stream_stop)
end

state.start_task_id = after(0.15, function()
    local ok, err = pcall(main_thread, start_stream_entry)
    if not ok then
        print("Signal native free camera start queue failed", err)
    end
end)
