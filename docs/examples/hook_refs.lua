local signature = "int, object, in Vector3, ref float, out Vector3, out RaycastHit"
local id = hook_method("Training", "Probe", signature, function(self, layer, owner)
    if not is_main_thread() then return nil end
    local normal = hook_get_ref(3)
    if normal.y <= 0 then return nil end
    hook_set_ref(4, hook_get_ref(4) + 2)
    local found = hook_original()
    if found then
        local point = hook_get_ref(5)
        point.y = point.y + 1
        hook_set_ref(5, point)
        hook_set_ref(6, "point", point)
    end
    return found
end)

local parameters = get_hook(id).parameters
for index, param in ipairs(parameters) do
    print(index, param.mode, param.type, table.concat(param.fields, ", "))
end

function stop_probe()
    return unhook_method(id)
end
