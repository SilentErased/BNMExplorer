local function check(label, read, invoke)
    local read_ok, a = pcall(read)
    local invoke_ok, b = pcall(invoke)
    if not read_ok or not invoke_ok then
        print(label, "property", read_ok, tostring(a), "getter", invoke_ok, tostring(b))
        return
    end
    if a == nil or b == nil then
        print(label, a == b and "both nil" or "nil mismatch")
        return
    end
    if type(a) == "userdata" and type(b) == "userdata" then
        if not is_valid(a) or not is_valid(b) then
            print(label, "invalid target")
            return
        end
        a, b = tostring(a.addr), tostring(b.addr)
    end
    print(label, a == b and "PASS" or "MISMATCH", tostring(a), tostring(b))
end

local function run()
    local player_class = find_class("GorillaLocomotion.Player", "Assembly-CSharp.dll")
    if player_class and is_valid(player_class) then
        check("Player.Instance", function() return player_class.Instance end, function() return player_class.get_Instance() end)
    else
        print("Player class unavailable")
    end
    local time = find_class("UnityEngine.Time")
    check("Time.frameCount", function() return time.frameCount end, function() return time.get_frameCount() end)
    local camera = find_class("UnityEngine.Camera")
    check("Camera.main", function() return camera.main end, function() return camera.get_main() end)
    local ok, current = pcall(function() return camera.main end)
    if ok and current and is_valid(current) then
        check("Camera.transform", function() return current.transform end, function() return current:get_transform() end)
    end
end

run()
