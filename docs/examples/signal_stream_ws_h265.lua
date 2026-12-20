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
assert(is_main_thread(), "Run on the Unity main thread")
if config.tick_class and config.tick_method and not has_tick_hook() then
    if config.tick_assembly then
        pcall(set_tick_hook,config.tick_class,config.tick_method,config.tick_assembly)
    else
        pcall(set_tick_hook,config.tick_class,config.tick_method)
    end
end
local camera = find_class("UnityEngine.Camera").main
if config.camera_name or config.camera_id or not camera or not is_valid(camera) then
    camera = nil
    for _,obj in ipairs(scene.find_objects_of_type("UnityEngine.Camera")) do
        if is_valid(obj) and (not config.camera_id or obj:GetInstanceID()==config.camera_id) and (not config.camera_name or obj.name==config.camera_name) then
            camera = obj
            break
        end
    end
end
assert(camera and is_valid(camera), "No matching active camera")
signal.set_codec(config.codec)
signal.select_camera(camera)
signal.start_camera(config.width,config.height,config.fps,config.bitrate)
print("Streaming",camera.name)
