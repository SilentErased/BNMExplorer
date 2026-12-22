#pragma once
static constexpr char scene_tools_lua[] = R"BNMAPP(-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--
--                   ./scene_tools.lua
--        Implement scene highlights and textures

local textures = {}
local function release(obj)
    if obj and is_valid(obj) then pcall(function() obj:destroy() end) end
end

assets = {}
function assets.release(path)
    assert(is_main_thread(), "Run on the Unity main thread")
    release(textures[path])
    textures[path] = nil
end

function assets.texture(path)
    assert(is_main_thread(), "Run on the Unity main thread")
    assert(type(path) == "string" and path ~= "", "Expected a non-empty workspace path")
    if textures[path] and is_valid(textures[path]) then return textures[path] end
    local source = path:lower():match("%.svg$") and path .. ".png" or path
    local data, err = fs.read(source)
    assert(data, source .. " unavailable. For SVG click PNG in Workspace. " .. tostring(err))
    assert(data:sub(1,8) == "\137PNG\013\010\026\010" or data:sub(1,2) == "\255\216", "Expected PNG or JPEG")
    local load_image = find_class("UnityEngine.ImageConversion"):get_method("LoadImage", "UnityEngine.Texture2D,System.Byte[],System.Boolean")
    assert(load_image:is_valid(), "ImageConversion.LoadImage was stripped")
    local bytes = make_byte_array(data)
    local texture = find_class("UnityEngine.Texture2D"):new(2,2,4,false)
    assert(texture and is_valid(texture), "Texture2D construction failed")
    local ok, loaded = pcall(function() return load_image(texture,bytes,true) end)
    if not ok or not loaded then
        release(texture)
        error("Image decode failed: " .. tostring(loaded))
    end
    textures[path] = texture
    return texture
end

highlight = {}
local session
local style = {width_multiplier=1,start_width=0.025,end_width=0.025,start_color={1,0.47,0.12,1},end_color={1,0.47,0.12,1}}
local function checked_number(value, low, high, name)
    assert(type(value)=="number" and value>=low and value<=high, name .. " out of range")
    return value
end
local function checked_color(value, name)
    assert(type(value)=="table", name .. " expects color(r,g,b,a) or RGBA table")
    return {checked_number(value.r or value[1],0,1,name),checked_number(value.g or value[2],0,1,name),checked_number(value.b or value[3],0,1,name),checked_number(value.a or value[4] or 1,0,1,name)}
end
local function as_color(value)
    return color(value[1],value[2],value[3],value[4])
end
local function style_snapshot()
    return {width_multiplier=style.width_multiplier,start_width=style.start_width,end_width=style.end_width,start_color=as_color(style.start_color),end_color=as_color(style.end_color)}
end
local function apply_line_style(line, values)
    line.startWidth = values.start_width
    line.endWidth = values.end_width
    line.widthMultiplier = values.width_multiplier
    line.startColor = as_color(values.start_color)
    line.endColor = as_color(values.end_color)
end
function highlight.settings(opts)
    assert(is_main_thread(), "Run on the Unity main thread")
    if opts==nil then return style_snapshot() end
    assert(type(opts)=="table", "Expected a highlight settings table")
    local next_style = {}
    for key,value in pairs(style) do next_style[key]=value end
    local widths = {{"width_multiplier","widthMultiplier",0.1,10},{"start_width","startWidth",0,2},{"end_width","endWidth",0,2}}
    for _,field in ipairs(widths) do
        local value = opts[field[1]]
        if value==nil then value=opts[field[2]] end
        if value~=nil then next_style[field[1]]=checked_number(value,field[3],field[4],field[1]) end
    end
    for _,field in ipairs({{"start_color","startColor"},{"end_color","endColor"}}) do
        local value=opts[field[1]]
        if value==nil then value=opts[field[2]] end
        if value~=nil then next_style[field[1]]=checked_color(value,field[1]) end
    end
    if session then
        local ok, err=pcall(function()
            for _,row in ipairs(session.rows) do
                if is_valid(row.line) then apply_line_style(row.line,next_style) end
            end
        end)
        if not ok then
            for _,row in ipairs(session.rows) do
                if is_valid(row.line) then pcall(apply_line_style,row.line,style) end
            end
            error(err)
        end
    end
    style=next_style
    return style_snapshot()
end
function highlight.get_settings() return style_snapshot() end
highlight.set_style=highlight.settings
highlight.style=highlight.settings
highlight.get_style=highlight.get_settings
local edges = {0,1,3,2,0,4,5,7,6,4,5,1,3,7,6,2}
local function finite(value)
    return type(value)=="number" and value>-math.huge and value<math.huge
end
local function read_bounds(component)
    local bounds = component.bounds
    return bounds.m_Center, bounds.m_Extents
end
local function redraw(row)
    if not is_valid(row.owner) or not is_valid(row.root) or not is_valid(row.line) then return false end
    local c, e
    if row.bounds and is_valid(row.bounds) then
        local ok, center, extents = pcall(read_bounds,row.bounds)
        if ok and center and extents and finite(extents.x) and finite(extents.y) and finite(extents.z)
            and extents.x>=0 and extents.y>=0 and extents.z>=0
            and (extents.x>0 or extents.y>0 or extents.z>0)
            and finite(center.x) and finite(center.y) and finite(center.z) then
            c, e = center, extents
        end
    end
    if not c then c, e = row.owner.transform.position, vec3(0.15,0.15,0.15) end
    if not c or not finite(c.x) or not finite(c.y) or not finite(c.z) then
        if not row.hidden then row.line.enabled=false row.hidden=true end
        return true
    end
    if row.hidden then row.line.enabled=true row.hidden=false end
    local x,y,z,w,h,d = c.x,c.y,c.z,e.x,e.y,e.z
    if row.x==x and row.y==y and row.z==z and row.w==w and row.h==h and row.d==d then return true end
    local points = {}
    for i=0,7 do
        points[i] = vec3(x+(i%2==0 and -w or w),y+(i%4<2 and -h or h),z+(i<4 and -d or d))
    end
    for i,index in ipairs(edges) do row.set(i-1,points[index]) end
    row.x,row.y,row.z,row.w,row.h,row.d = x,y,z,w,h,d
    return true
end
function highlight.stop()
    assert(is_main_thread(), "Run on the Unity main thread")
    local s = session
    session = nil
    if not s then return end
    if s.task then cancel(s.task) end
    for _,row in ipairs(s.rows) do release(row.root) end
    release(s.material)
end
local function marker(s,owner)
    local bounds = owner:get_component("UnityEngine.Renderer")
    if not bounds or not is_valid(bounds) then bounds = owner:get_component("UnityEngine.Collider") end
    if not bounds or not is_valid(bounds) then bounds = owner:get_component_in_children("UnityEngine.Renderer") end
    local row = {owner=owner,bounds=bounds,root=game_object:new("BNM Bounds")}
    s.rows[#s.rows+1] = row
    local line = row.root:add_component("UnityEngine.LineRenderer")
    row.line = line
    line.useWorldSpace = true
    line.sharedMaterial = s.material
    line.positionCount = #edges
    apply_line_style(line,style)
    row.set = line:get_method("SetPosition","System.Int32,UnityEngine.Vector3")
    assert(row.set:is_valid(),"LineRenderer.SetPosition unavailable")
    row.set:set_instance(line)
    redraw(row)
end
local function show_boxes(selected)
    local paint
    for _,name in ipairs({"GUI/Text Shader","Unlit/Color","Universal Render Pipeline/Unlit","Sprites/Default","UI/Default","Hidden/Internal-Colored","Legacy Shaders/Particles/Alpha Blended","Standard","Universal Render Pipeline/Lit"}) do
        local ok, candidate = pcall(shader.Find,name)
        if ok and candidate and is_valid(candidate) then
            paint = candidate
            break
        end
    end
    assert(paint, "No compatible highlight shader in this player; LineRenderer needs an included shader")
    highlight.stop()
    local s = {rows={},idx=1,material=find_class("UnityEngine.Material"):new(paint)}
    session = s
    local ok, err = pcall(function()
        pcall(function() s.material.color = color(1,1,1,1) end)
        pcall(function() s.material.renderQueue = 4000 end)
        pcall(function() s.material.mainTexture = find_class("UnityEngine.Texture2D").whiteTexture end)
        for _,owner in ipairs(selected) do marker(s,owner) end
    end)
    if not ok then highlight.stop() error(err) end
    local queued = false
    local function step()
        queued = false
        if s~=session then return end
        for n=1,math.min(4,#s.rows) do
            if s.idx>#s.rows then s.idx=1 end
            local row = s.rows[s.idx]
            if not row then break end
            local valid,keep = pcall(redraw,row)
            if valid and keep then s.idx=s.idx+1
            else
                if not valid then print("Bounds",keep) end
                release(row.root)
                table.remove(s.rows,s.idx)
            end
        end
        if #s.rows==0 then highlight.stop() end
    end
    local registered, task = pcall(every,0.05,function()
        if queued or s~=session then return end
        if is_main_thread() then step() else
            queued=true
            if not pcall(main_thread,step) then queued=false end
        end
    end)
    if not registered or not task then
        highlight.stop()
        error(registered and "Could not schedule highlight updates" or task)
    end
    s.task = task
    return #s.rows
end
local function highlight_owner(obj)
    if obj.full_name=="UnityEngine.GameObject" then return obj end
    local ok, owner = pcall(function() return obj.gameObject end)
    if ok then return owner end
end
function highlight.object(obj)
    assert(is_main_thread(), "Run on the Unity main thread")
    assert(obj and is_valid(obj), "Object no longer active")
    local owner = highlight_owner(obj)
    assert(owner and is_valid(owner) and owner.full_name=="UnityEngine.GameObject", "Select a GameObject or a scene component")
    assert(owner.name~="BNM Bounds", "Select the original object")
    return show_boxes({owner})
end
function highlight.box(type_name, name, limit, assembly)
    assert(is_main_thread(), "Run on the Unity main thread")
    local class = find_class(type_name,assembly or "")
    assert(class and class:is_valid(), "Unknown class " .. tostring(type_name))
    scene.invalidate_cache()
    local objects = scene.find_objects_of_type(class)
    local selected = {}
    name = (name or ""):lower()
    if limit==nil then limit=16 end
    assert(finite(limit), "Expected a finite highlight limit")
    limit = math.max(1, math.min(64, math.floor(limit)))
    for _,obj in ipairs(objects) do
        if is_valid(obj) and (name=="" or obj.name:lower():find(name,1,true)) then
            local owner = highlight_owner(obj)
            if owner and is_valid(owner) and owner.name~="BNM Bounds" then
                local duplicate = false
                for _,item in ipairs(selected) do if owner==item then duplicate=true break end end
                if not duplicate then selected[#selected+1]=owner end
            end
            if #selected>=limit then break end
        end
    end
    assert(#selected>0, "No active objects matched " .. type_name .. " " .. name)
    return show_boxes(selected)
end
return function()
    pcall(highlight.stop)
    for path in pairs(textures) do pcall(assets.release,path) end
    if type(signal_stream_stop)=="function" then
        local done=signal_stream_stop
        signal_stream_stop=nil
        pcall(done)
    end
    pcall(signal.stop_camera)
end
)BNMAPP";
