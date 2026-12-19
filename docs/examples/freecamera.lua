-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--
--                    ./freecamera.lua
-- JPEG flight controls. Needs Camera and tick. Unverified

local config = {
    width = 640,
    height = 360,
    fps = 30,
    jpeg_quality = 60,
    camera_name = nil,
    tick_class = "OVRManager",
    tick_method = "LateUpdate",
    tick_assembly = nil,
    move_speed = 3,
    fast_multiplier = 4,
    look_sensitivity = 0.12
}

if signal_stream_stop then pcall(signal_stream_stop) end
cancel_all()

local camera_class = find_class("UnityEngine.Camera")
local render_texture_class = find_class("UnityEngine.RenderTexture")
local texture_class = find_class("UnityEngine.Texture2D")
local game_object_class = find_class("UnityEngine.GameObject")
local image_conversion_class = find_class("UnityEngine.ImageConversion")
local rect_class = find_class("UnityEngine.Rect")

local state = {
    source = nil,
    capture_object = nil,
    capture_camera = nil,
    render_texture = nil,
    readback_texture = nil,
    rect_value = nil,
    task_id = nil,
    last_id = 0,
    last_report = get_time(),
    last_diagnose = 0,
    frame_index = 0,
    running = false,
    yaw = 0,
    pitch = 0,
    pos_x = 0,
    pos_y = 0,
    pos_z = 0,
    keys = {},
    last_move = get_time(),
    reset_latch = false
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

local function safe_get(object, name)
    local ok, value = pcall(function() return object[name] end)
    if ok then return value end
    return nil
end

local function safe_set(object, name, value)
    if value == nil then return end
    pcall(function() object[name] = value end)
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

local function array_address(object)
    local ok, address = pcall(function() return object.addr end)
    if ok and type(address) == "number" then return address end
    local hex = tostring(object):match("@ 0x(%x+)")
    if hex then return tonumber(hex, 16) end
    return nil
end

local function bytes_from_array(object)
    local ok, text = pcall(array_to_string, object)
    if ok and text then return text end
    local address = array_address(object)
    if not address then return nil end
    local length = memory.read32(address + 0x18)
    if not length or length <= 0 or length > 8388608 then return nil end
    local parts = {}
    local offset = 0
    while offset < length do
        local chunk = math.min(65536, length - offset)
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
    local transform = state.capture_camera.transform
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
    unregister_input()
    if state.task_id then cancel(state.task_id) end
    state.task_id = nil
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
end

local function create_capture()
    local capture_object = game_object_class:new("signal_capture_camera")
    if not is_valid(capture_object) then error("could not create capture GameObject") end
    state.capture_object = capture_object
    capture_object:SetActive(false)
    local capture_camera = capture_object:add_component("UnityEngine.Camera")
    if not is_valid(capture_camera) then error("could not add Camera component") end
    state.capture_camera = capture_camera
    reset_to_source()
    local render_texture = render_texture_class:new(config.width, config.height, 24)
    if not is_valid(render_texture) then error("could not create RenderTexture") end
    state.render_texture = render_texture
    pcall(function() render_texture:Create() end)
    local readback_texture = texture_class:new(config.width, config.height, 4, false)
    if not is_valid(readback_texture) then error("could not create Texture2D") end
    state.readback_texture = readback_texture
    sync_camera()
    capture_camera.targetTexture = render_texture
    state.rect_value = make_rect(capture_camera, config.width, config.height)
    print("rect", read_rect_size(state.rect_value))
    capture_camera.enabled = false
    capture_object:SetActive(true)
    capture_camera.enabled = false
end

local function sample_pixels(texture, width, height)
    local pixels = texture:GetPixels32()
    local address = array_address(pixels)
    if not address then return nil end
    local total = width * height
    local nonzero = 0
    local brightest = 0
    local sum = 0
    local first = nil
    for step = 0, 255 do
        local index = math.floor((step + 0.5) / 256 * total)
        local raw = memory.read_bytes(address + 0x20 + index * 4, 4)
        if raw then
            local r, g, b, a = raw:byte(1, 4)
            if not first then first = {r, g, b, a} end
            local peak = math.max(r, g, b)
            if peak > 0 then nonzero = nonzero + 1 end
            if peak > brightest then brightest = peak end
            sum = sum + (r + g + b) / 3
        end
    end
    return nonzero, brightest, first, sum / 256
end

local function diagnose()
    local info = dev.info()
    print("dev", "tick_hook", tostring(info.tick_hook), "main_pumping", tostring(info.main_pumping), "on_main_thread", tostring(info.on_main_thread))
    local target = state.capture_camera
    local source = state.source
    print("clone", "enabled", tostring(safe_get(target, "enabled")), "stereo", tostring(safe_get(target, "stereoTargetEye")), "mask", tostring(safe_get(target, "cullingMask")), "fov", tostring(safe_get(target, "fieldOfView")), "near", tostring(safe_get(target, "nearClipPlane")), "far", tostring(safe_get(target, "farClipPlane")), "clear", tostring(safe_get(target, "clearFlags")))
    print("source", "stereo", tostring(safe_get(source, "stereoTargetEye")), "mask", tostring(safe_get(source, "cullingMask")), "fov", tostring(safe_get(source, "fieldOfView")), "near", tostring(safe_get(source, "nearClipPlane")), "far", tostring(safe_get(source, "farClipPlane")), "clear", tostring(safe_get(source, "clearFlags")), "target", tostring(safe_get(source, "targetTexture")))
    local ok, nonzero, brightest, first, average = pcall(sample_pixels, state.readback_texture, config.width, config.height)
    if ok then
        print("pixels nonzero", tostring(nonzero), "of 256", "average", tostring(average), "brightest", tostring(brightest), "first", first and table.concat(first, ",") or "nil")
    else
        print("pixel sample error", nonzero)
    end
end

local function capture_frame()
    if not state.running then return end
    if not is_valid(state.source) or not is_valid(state.capture_camera) or not state.readback_texture or not state.render_texture then
        print("camera became invalid, stopping")
        destroy_all()
        return
    end
    sync_camera()
    update_fly()
    state.capture_camera:Render()
    local previous = safe_get(render_texture_class, "active")
    render_texture_class.active = state.render_texture
    state.readback_texture:ReadPixels(state.rect_value, 0, 0)
    render_texture_class.active = previous
    state.frame_index = state.frame_index + 1
    local clock = get_time()
    if state.frame_index <= 3 or clock - state.last_diagnose >= 10 then
        state.last_diagnose = clock
        pcall(diagnose)
    end
    local encoded = image_conversion_class.EncodeToJPG(state.readback_texture, config.jpeg_quality)
    if not encoded then return end
    local data = bytes_from_array(encoded)
    if not data or #data < 4 or data:byte(1) ~= 0xFF or data:byte(2) ~= 0xD8 then
        error("could not read a valid jpeg from the encoded array, size " .. tostring(data and #data))
    end
    state.last_id = signal.push_frame(data)
    if state.frame_index == 5 or state.frame_index % 300 == 0 then
        fs.write("signal_last_frame.jpg", data)
    end
    if clock - state.last_report >= 5 then
        state.last_report = clock
        print("frames", state.frame_index, "last_id", state.last_id, "bytes", #data)
    end
end

local function tick()
    local ok, err = pcall(capture_frame)
    if not ok then
        print("capture error", err)
        destroy_all()
    end
end

function signal_stream_stop()
    destroy_all()
    print("signal stream stopped")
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

register_input()
state.last_move = get_time()
state.running = true
local interval = 1 / math.max(1, config.fps)
state.task_id = every(interval, function()
    local queued, queue_error = pcall(main_thread, tick)
    if not queued then tick() end
end)
print("signal stream started", config.width, config.height, config.fps)
