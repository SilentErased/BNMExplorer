#pragma once
static constexpr char signal_follow_lua[] = R"BNMAPP(local source, stop, select_source = signal._source, signal.stop_camera, signal.select_camera
signal._source = nil
local camera_status = signal.camera_status
local active, options
local function start_capture(...)
local config = {
    width = 640,
    height = 360,
    fps = 30,
    bitrate = 4000000,
    camera_name = nil,
    tick_class = "OVRManager",
    tick_method = "LateUpdate",
    tick_assembly = nil,
    move_speed = 3,
    fast_multiplier = 4,
    look_sensitivity = 0.12
}

local options = ...
if type(options) ~= "table" then options = {} end
local following = options.source ~= nil
local stop_encoder = options.stop or signal.stop_camera
if not following then
    if signal_stream_stop then pcall(signal_stream_stop) end
    pcall(stop_encoder)
else
    config.width, config.height = options.width, options.height
    config.fps, config.bitrate = options.fps, options.bitrate
end

local camera_class = find_class("UnityEngine.Camera")
local legacy_timing = options.protect_game == nil
local time_class = not legacy_timing and find_class("UnityEngine.Time") or nil
local protect_game = options.protect_game == true
local lightweight_camera = options.lightweight_camera == true
local publish_texture_frame = signal.publish_render_texture_frame
local capture_rates = {config.fps}
for _, rate in ipairs({45, 30, 24, 20, 15, 10, 5}) do
    if rate < config.fps then capture_rates[#capture_rates + 1] = rate end
end
local capture_level = 1
local highest_capture_level = 1
if protect_game then
    while capture_rates[capture_level] > 30 do capture_level = capture_level + 1 end
end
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
    yaw = 0,
    pitch = 0,
    pos_x = 0,
    pos_y = 0,
    pos_z = 0,
    keys = {},
    last_move = get_time(),
    last_report = get_time(),
    last_diagnose = 0,
    reset_latch = false
}

local metrics = {
    running = false, rendered_frames = 0, skipped_pending = 0, missed_intervals = 0,
    render_ms_total = 0, render_ms_max = 0, submit_ms_total = 0, submit_ms_max = 0,
    protect_game = protect_game, lightweight_camera = lightweight_camera,
    effective_capture_fps = capture_rates[capture_level],
    capture_ceiling_fps = capture_rates[highest_capture_level],
    game_protection_state = legacy_timing and "legacy_interval" or (protect_game and "sampling" or "fixed"),
    protection_changes = 0, rest_count = 0
}
options.capture_metrics = metrics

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

local function safe_get(object, name)
    local ok, value = pcall(function() return object[name] end)
    if ok then return value end
    return nil
end

local function safe_set(object, name, value)
    if value == nil then return end
    pcall(function() object[name] = value end)
end

local function report_game_budget()
    if type(signal.report_game_capture_timing) == "function" then
        signal.report_game_capture_timing(metrics.game_update_fps, metrics.baseline_game_fps,
            metrics.effective_capture_fps, metrics.game_protection_state)
    end
end

local function new_game_window(now, frame)
    state.game_window = {started = now, frame = frame, work = 0, renders = 0, pending = 0, slow_frames = 0}
end

local function set_capture_level(level, now, reason)
    capture_level = level
    metrics.effective_capture_fps = capture_rates[level]
    metrics.game_protection_state = reason
    metrics.protection_changes = metrics.protection_changes + 1
    state.next_capture = now + 1 / metrics.effective_capture_fps
    state.healthy_windows = 0
end

local function game_budget_ready(now, unity_frame)
    if not protect_game then return true end
    local window = state.game_window
    local valid_counter = type(unity_frame) == "number" and unity_frame >= 0
    if not window then
        new_game_window(now, unity_frame)
        return false
    end
    local elapsed = now - window.started
    if elapsed < 0 or elapsed > 2.5 or (valid_counter and type(window.frame) == "number" and unity_frame < window.frame) then
        new_game_window(now, unity_frame)
        state.next_capture = nil
        state.healthy_windows = 0
        return metrics.game_protection_state ~= "sampling"
    end
    if elapsed >= 0.7 then
        local fps
        if valid_counter and type(window.frame) == "number" and unity_frame > window.frame then
            local sample = (unity_frame - window.frame) / elapsed
            if sample >= 5 and sample <= 300 then fps = sample end
        end
        metrics.game_update_fps = fps
        if metrics.game_protection_state == "sampling" then
            metrics.baseline_game_fps = fps
            metrics.game_protection_state = fps and "protected" or "cpu_budget_only"
        elseif not state.rest_until or now >= state.rest_until then
            local baseline = metrics.baseline_game_fps
            local below_baseline = baseline and fps and fps < baseline * 0.88
            local near_baseline = baseline and fps and fps >= baseline * 0.95
            local busy = window.work / elapsed > 0.20
            local spiky = window.slow_frames >= 2
            local backpressure = window.pending >= 2 and window.pending > window.renders
            if below_baseline or busy or spiky or backpressure then
                state.healthy_windows = 0
                local reason = below_baseline and "game_slow"
                    or (busy and "capture_cost" or (spiky and "capture_spikes" or "readback_busy"))
                if capture_level < #capture_rates then
                    set_capture_level(capture_level + 1, now, reason)
                elseif below_baseline and fps < baseline * 0.75 and window.renders > 0 then
                    state.rest_until = now + 0.9
                    metrics.game_protection_state = "yielding_to_game"
                    metrics.rest_count = metrics.rest_count + 1
                    state.next_capture = state.rest_until
                end
            elseif near_baseline and not backpressure and window.renders >= 2 and capture_level > highest_capture_level
                and window.work / window.renders * capture_rates[capture_level - 1] < 0.14 then
                state.healthy_windows = (state.healthy_windows or 0) + 1
                if state.healthy_windows >= 4 then
                    set_capture_level(capture_level - 1, now, "recovering")
                end
            else
                state.healthy_windows = 0
            end
        end
        new_game_window(now, unity_frame)
        report_game_budget()
    end
    if state.rest_until then
        if now < state.rest_until then return false end
        state.rest_until = nil
        metrics.game_protection_state = "protected"
        state.next_capture = nil
        report_game_budget()
    end
    return metrics.game_protection_state ~= "sampling"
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
        print(index, safe_get(camera, "name"), "enabled", tostring(safe_get(camera, "enabled")), "depth", tostring(safe_get(camera, "depth")))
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
    if lightweight_camera then
        safe_set(target, "allowHDR", false)
        safe_set(target, "allowMSAA", false)
        safe_set(target, "depthTextureMode", 0)
    else
        safe_set(target, "depthTextureMode", safe_get(source, "depthTextureMode"))
    end
    safe_set(target, "stereoTargetEye", 0)
    return true
end

local function reset_to_source()
    local source = state.source
    if not is_valid(source) then return end
    local position = source.transform.position
    state.pos_x = position.x
    state.pos_y = position.y
    state.pos_z = position.z
    local euler = safe_get(source.transform, "eulerAngles")
    local pitch = euler and euler.x or 0
    local yaw = euler and euler.y or 0
    if pitch > 180 then pitch = pitch - 360 end
    state.pitch = math.max(-89, math.min(89, pitch))
    state.yaw = yaw
end

local function update_fly()
    local clock = get_time()
    local dt = math.min(0.25, math.max(0, clock - state.last_move))
    state.last_move = clock
    if held("reset") then
        if not state.reset_latch then
            state.reset_latch = true
            reset_to_source()
        end
    else
        state.reset_latch = false
    end
    if state.prev_pitch == state.pitch and state.prev_yaw == state.yaw and not state.reset_latch
        and not held("forward") and not held("back") and not held("left") and not held("right")
        and not held("up") and not held("down") then return end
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
    end
    if length == 0 and state.prev_pitch == state.pitch and state.prev_yaw == state.yaw and not state.reset_latch then return end
    state.prev_pitch, state.prev_yaw = state.pitch, state.yaw
    local transform = state.transform
    transform.position = vec3(state.pos_x, state.pos_y, state.pos_z)
    transform.eulerAngles = vec3(state.pitch, state.yaw, 0)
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
    end)
end

local function unregister_input()
    pcall(signal.keyboard, nil)
    pcall(signal.mouse_move, nil)
    state.keys = {}
end

local function destroy_all()
    state.running = false
    metrics.running = false
    if not following then unregister_input() end
    if state.task_id then cancel(state.task_id) end
    state.task_id = nil
    pcall(stop_encoder)
    if state.capture_camera and is_valid(state.capture_camera) then
        pcall(function() state.capture_camera.enabled = false end)
        pcall(function() state.capture_camera.targetTexture = nil end)
    end
    if state.render_texture and is_valid(state.render_texture) and not (signal.retire_texture and signal.retire_texture(state.render_texture)) then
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
    state.render = capture_camera:get_method("Render", 0)
    assert(state.render and state.render:is_valid(), "Camera.Render unavailable")
    state.transform = capture_camera.transform
    state.source_transform = state.source.transform
    reset_to_source()
    local render_texture = render_texture_class:new(config.width, config.height, 24)
    if not is_valid(render_texture) then error("could not create RenderTexture") end
    state.render_texture = render_texture
    local created_ok, created = pcall(function() return render_texture:Create() end)
    if not created_ok or created == false then error("could not create native RenderTexture storage") end
    sync_camera()
    capture_camera.targetTexture = render_texture
    state.rect_value = make_rect(capture_camera, config.width, config.height)
    capture_camera.enabled = false
    capture_object:SetActive(true)
    capture_camera.enabled = false
    if not following then signal.set_codec("h265") end
    local fresh_texture = not legacy_timing and type(publish_texture_frame) == "function"
    state.capture_backend = signal.start_render_texture_encoder(render_texture, config.width, config.height, config.fps, config.bitrate, fresh_texture)
    if state.capture_backend == "buffer" then
        if protect_game then
            while capture_rates[highest_capture_level] > 30 do highest_capture_level = highest_capture_level + 1 end
            metrics.capture_ceiling_fps = capture_rates[highest_capture_level]
        end
        local readback_texture = texture_class:new(config.width, config.height, 4, false)
        if not is_valid(readback_texture) then error("could not create ReadPixels Texture2D") end
        state.readback_texture = readback_texture
    elseif state.capture_backend ~= "texture" and state.capture_backend ~= "async_buffer" then
        error("unknown native encoder input mode: " .. tostring(state.capture_backend))
    end
    metrics.capture_backend = state.capture_backend
    print("encoder input", state.capture_backend, "resolution", config.width, config.height, "fps", config.fps, "bitrate", config.bitrate)
end

local function capture_buffer_frame()
    local previous = safe_get(render_texture_class, "active")
    local read_ok, read_error = pcall(function()
        render_texture_class.active = state.render_texture
        state.readback_texture:ReadPixels(state.rect_value, 0, 0, false)
    end)
    local restore_ok, restore_error = pcall(function() render_texture_class.active = previous end)
    if not read_ok then error("ReadPixels failed: " .. tostring(read_error)) end
    if not restore_ok then error("could not restore RenderTexture.active: " .. tostring(restore_error)) end
    if signal.push_texture and signal.push_texture(state.readback_texture, config.width, config.height) then
        state.submitted_frames = state.submitted_frames + 1
        return
    end
    local raw = state.readback_texture:GetPixels32()
    if not raw then error("could not read RGBA pixels from Texture2D") end
    if not signal.push_rgba(raw, config.width, config.height) then error("native encoder rejected the RGBA frame") end
    state.submitted_frames = state.submitted_frames + 1
end

local function capture_legacy_frame()
    if not state.running then return end
    if signal.encoder_running and not signal.encoder_running() then destroy_all() return end
    if signal.encoder_ready and not signal.encoder_ready() then return end
    if not is_valid(state.source) or not is_valid(state.capture_camera) or not is_valid(state.render_texture) then
        destroy_all()
        return
    end
    if state.capture_backend == "async_buffer" and signal.readback_pending and signal.readback_pending() then
        metrics.skipped_pending = metrics.skipped_pending + 1
        return
    end
    local now = get_time()
    if now >= (state.next_sync or 0) then
        sync_camera()
        state.next_sync = now + 0.5
    end
    if following then
        local src, dst = state.source_transform, state.transform
        dst.position = options.position or src.position
        if options.rotation then dst.eulerAngles = options.rotation else dst.rotation = src.rotation end
    else
        update_fly()
    end
    state.render()
    state.frame_index = state.frame_index + 1
    metrics.rendered_frames = state.frame_index
    if state.capture_backend == "buffer" then
        capture_buffer_frame()
    elseif state.capture_backend == "async_buffer" then
        signal.request_render_texture_readback(state.render_texture)
    end
end

local function capture_frame()
    if not state.running then return end
    if signal.encoder_running and not signal.encoder_running() then destroy_all() return end
    local now = get_time()
    if signal.encoder_ready and not signal.encoder_ready() then return end
    local unity_frame = safe_get(time_class, "frameCount")
    if type(unity_frame) == "number" and unity_frame == state.last_unity_frame then return end
    state.last_unity_frame = unity_frame
    if not game_budget_ready(now, unity_frame) then return end
    local capture_interval = 1 / metrics.effective_capture_fps
    local capture_slack = math.min(0.002, capture_interval * 0.1)
    local due = state.next_capture or now
    if now + capture_slack < due then return end
    local intervals = math.floor((now + capture_slack - due) / capture_interval) + 1
    state.next_capture = due + intervals * capture_interval
    metrics.missed_intervals = metrics.missed_intervals + intervals - 1
    if not is_valid(state.source) or not is_valid(state.capture_camera) or not is_valid(state.render_texture) then
        print("camera or RenderTexture became invalid, stopping")
        destroy_all()
        return
    end
    if state.capture_backend == "async_buffer" and signal.readback_pending and signal.readback_pending() then
        metrics.skipped_pending = metrics.skipped_pending + 1
        if state.game_window then state.game_window.pending = state.game_window.pending + 1 end
        return
    end
    if now >= (state.next_sync or 0) then
        sync_camera()
        state.next_sync = now + 0.5
    end
    if following then
        local src, dst = state.source_transform, state.transform
        dst.position = options.position or src.position
        if options.rotation then dst.eulerAngles = options.rotation else dst.rotation = src.rotation end
    else
        update_fly()
    end
    local render_started = get_time()
    state.render()
    local render_done = get_time()
    local render_ms = (render_done - render_started) * 1000
    metrics.render_ms_total = metrics.render_ms_total + render_ms
    metrics.render_ms_max = math.max(metrics.render_ms_max, render_ms)
    metrics.rendered_frames = metrics.rendered_frames + 1
    state.frame_index = state.frame_index + 1
    if state.capture_backend == "buffer" then
        capture_buffer_frame()
    elseif state.capture_backend == "async_buffer" then
        signal.request_render_texture_readback(state.render_texture)
    elseif type(publish_texture_frame) == "function" then
        if not publish_texture_frame() then error("Signal texture encoder is no longer active") end
    end
    local submit_done = get_time()
    if state.game_window then
        local elapsed = math.max(0, submit_done - now)
        state.game_window.work = state.game_window.work + elapsed
        state.game_window.renders = state.game_window.renders + 1
        local budget = math.max(0.010, 0.65 / (metrics.baseline_game_fps or 60))
        if elapsed > budget then state.game_window.slow_frames = state.game_window.slow_frames + 1 end
    end
    local submit_ms = (submit_done - render_done) * 1000
    metrics.submit_ms_total = metrics.submit_ms_total + submit_ms
    metrics.submit_ms_max = math.max(metrics.submit_ms_max, submit_ms)
end

local function tick()
    if not state.running then return end
    local ok, err = pcall(legacy_timing and capture_legacy_frame or capture_frame)
    if not ok then
        print("capture error", err)
        destroy_all()
    end
end

if not following then
    signal_stream_stop = destroy_all
end

if config.tick_class and config.tick_method and not has_tick_hook() then
    if config.tick_assembly then
        print("tick hook", pcall(set_tick_hook, config.tick_class, config.tick_method, config.tick_assembly))
    else
        print("tick hook", pcall(set_tick_hook, config.tick_class, config.tick_method))
    end
end
pcall(dev.main_tasks, true)

state.source = options.source or pick_camera()
assert(state.source and is_valid(state.source), "No Unity Camera found")
print("source camera", safe_get(state.source, "name"))

local ok, err = pcall(create_capture)
if not ok then
    destroy_all()
    error(err)
end

if not following then register_input() end
state.last_move = get_time()
state.running = true
metrics.running = true
if not legacy_timing then report_game_budget() end
local queued = false
local function run_frame()
    queued = false
    tick()
end
local interval = legacy_timing and 1 / math.max(1, config.fps) or 0
local scheduled, task_or_error = pcall(every, interval, function()
    if queued or not state.running then return end
    if is_main_thread() then tick() return end
    queued = true
    local ok, err = pcall(main_thread, run_frame)
    if not ok then
        queued = false
        state.running, metrics.running = false, false
        cancel(state.task_id)
        print("Signal dispatch failed; stop the camera on the Unity main thread", err)
    end
end)
if not scheduled then
    destroy_all()
    error(task_or_error)
end
state.task_id = task_or_error
print("Signal started", config.width, config.height, config.fps, state.capture_backend)
return destroy_all

end
function signal.stop_camera()
    assert(is_main_thread(), "Run on the Unity main thread")
    if active then
        local cleanup = active
        active, options = nil, nil
        cleanup()
        return true
    end
    return stop()
end
function signal.select_camera(value)
    if active then signal.stop_camera() end
    if type(value)=="userdata" then
        assert(is_main_thread() and is_valid(value),"Expected a live camera on the Unity main thread")
        local id=value:GetInstanceID()
        local camera={id=id,name=value.name,enabled=value.enabled,active=value.gameObject.activeInHierarchy,depth=value.depth,target_width=0,target_height=0}
        local target=value.targetTexture
        if target and is_valid(target) then camera.target_width,camera.target_height=target.width,target.height end
        local main=find_class("UnityEngine.Camera").main
        camera.is_main=main and is_valid(main) and main:GetInstanceID()==id or false
        return select_source(value,id,camera)
    end
    return select_source(value)
end
local function bound(x, default, low, high)
    local n = tonumber(x) or default
    assert(n == n and math.abs(n) < math.huge, "Expected finite camera settings")
    return math.max(low, math.min(high, math.floor(n)))
end
function signal.start_camera(width, height, fps, bitrate, settings)
    assert(settings == nil or type(settings) == "table", "Expected capture settings table")
    settings = settings or {}
    assert(settings.protect_game == nil or type(settings.protect_game) == "boolean", "Expected boolean protect_game")
    assert(settings.lightweight_camera == nil or type(settings.lightweight_camera) == "boolean", "Expected boolean lightweight_camera")
    local camera = source()
    local next_options = {source=camera, stop=stop, width=bound(width,960,320,1920), height=bound(height,540,180,1080), fps=bound(fps,30,5,60), bitrate=bound(bitrate,4000000,1000000,30000000), protect_game=settings.protect_game, lightweight_camera=settings.lightweight_camera}
    next_options.width = next_options.width - next_options.width%2
    next_options.height = next_options.height - next_options.height%2
    signal.stop_camera()
    active = start_capture(next_options)
    options = next_options
    return true
end
function signal.camera_status()
    local status = camera_status()
    local time_ok, frame_count = pcall(function() return find_class("UnityEngine.Time").frameCount end)
    if time_ok and type(frame_count) == "number" then status.unity_frame_count = frame_count end
    local metrics = options and options.capture_metrics
    if not metrics then return status end
    if status.unity_frame_count then
        local now = get_time()
        local elapsed = metrics.sample_time and now - metrics.sample_time
        local delta = metrics.sample_frame and frame_count - metrics.sample_frame
        if not elapsed or elapsed > 10 or delta < 0 then
            metrics.sample_time, metrics.sample_frame, metrics.unity_fps = now, frame_count, nil
        elseif elapsed >= 0.5 then
            metrics.sample_time, metrics.sample_frame = now, frame_count
            metrics.unity_fps = delta / elapsed
        end
        status.observed_unity_fps = metrics.unity_fps
    end
    status.running = status.running and metrics.running
    status.width, status.height, status.fps = options.width, options.height, options.fps
    status.capture_backend = metrics.capture_backend
    status.protect_game = metrics.protect_game
    status.lightweight_camera = metrics.lightweight_camera
    status.effective_capture_fps = metrics.effective_capture_fps
    status.capture_ceiling_fps = metrics.capture_ceiling_fps
    status.game_update_fps = metrics.game_update_fps
    status.baseline_game_fps = metrics.baseline_game_fps
    status.game_protection_state = metrics.game_protection_state
    status.protection_changes = metrics.protection_changes
    status.rest_count = metrics.rest_count
    status.rendered_frames = metrics.rendered_frames
    status.skipped_pending = metrics.skipped_pending
    status.missed_intervals = metrics.missed_intervals
    if metrics.game_protection_state ~= "legacy_interval" then
        status.render_ms_mean = metrics.render_ms_total / math.max(1, metrics.rendered_frames)
        status.render_ms_max = metrics.render_ms_max
        status.submit_ms_mean = metrics.submit_ms_total / math.max(1, metrics.rendered_frames)
        status.submit_ms_max = metrics.submit_ms_max
    end
    return status
end
local function check_view(...)
    assert(active and options.capture_metrics.running and is_main_thread(), "Start a camera on the Unity main thread first")
    for index = 1, select('#', ...) do
        local value = select(index, ...)
        assert(type(value) == "number" and math.abs(value) < math.huge, "Expected finite view coordinates")
    end
end
function signal.set_view_rotation(yaw,pitch)
    check_view(yaw,pitch)
    options.position = nil
    options.rotation = vec3(math.max(-89,math.min(89,pitch)),yaw,0)
    return true
end
function signal.set_view_transform(x,y,z,yaw,pitch)
    check_view(x,y,z,yaw,pitch)
    options.position = vec3(x,y,z)
    options.rotation = vec3(math.max(-89,math.min(89,pitch)),yaw,0)
    return true
end
function signal.reset_view()
    if options then options.position,options.rotation=nil,nil end
    return true
end
)BNMAPP";
