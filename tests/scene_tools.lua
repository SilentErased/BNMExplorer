local created, updated, released, decoded = 0,0,0,0
local last_line, last_material
local white_texture = {}
function is_main_thread() return true end
function is_valid(o) return o and not o.dead end
function vec3(x,y,z) return {x=x,y=y,z=z} end
function color(r,g,b,a) return {r,g,b,a} end
local function new()
    created = created+1
    return {destroy=function(self) self.dead=true released=released+1 end}
end
game_object = {new=function()
    local go = new()
    function go:add_component(name)
        assert(name=="UnityEngine.LineRenderer")
        local set = setmetatable({is_valid=function() return true end,set_instance=function() end},{__call=function(_,i,p)
            assert(i>=0 and i<16 and math.abs(p.x)==1)
            updated=updated+1
        end})
        last_line = {get_method=function() return set end}
        return last_line
    end
    return go
end}
function find_class(name)
    return {is_valid=function() return true end,whiteTexture=white_texture,new=function(_,paint)
        local obj = new()
        if name=="UnityEngine.Material" then obj.shader=paint last_material=obj end
        return obj
    end,get_method=function()
        return setmetatable({is_valid=function() return true end},{__call=function(_,texture,data)
            assert(data:sub(1,4)=="\137PNG")
            decoded=decoded+1
            return true
        end})
    end}
end
local center = vec3(0,0,0)
local target = {full_name="UnityEngine.GameObject",name="Test",get_component=function() return {bounds={m_Center=center,m_Extents=vec3(1,2,3)}} end}
scene={invalidate_cache=function() end,find_objects_of_type=function() return {{gameObject=target,name="Test"}} end}
local gui_available=true
shader={Find=function(name)
    if name=="GUI/Text Shader" and not gui_available then return nil end
    return {name=name}
end}
signal={stop_camera=function() end}
local tick
function every(interval,fn) tick=fn return 1 end
function cancel(id) assert(id==1) tick=nil end
fs={read=function(name) assert(name=="icon.svg.png") return "\137PNG\013\010\026\010" end}
function make_byte_array(data) return data end
local finish=assert(loadfile("tools/scene_tools.lua"))()
assert(highlight.box("Test.Owner","test")==1)
assert(updated==16)
assert(last_material.shader.name=="GUI/Text Shader" and last_material.renderQueue==4000 and last_material.mainTexture==white_texture)
local original_line, original_material=last_line,last_material
local settings=highlight.settings({widthMultiplier=1.5,startWidth=0.04,endWidth=0.02,startColor=color(0.1,0.2,0.3,1),endColor={0.9,0.8,0.7,0.5}})
assert(settings.width_multiplier==1.5 and settings.start_width==0.04 and settings.end_width==0.02)
assert(last_line==original_line and last_material==original_material and not last_material.dead)
assert(last_line.widthMultiplier==1.5 and last_line.startWidth==0.04 and last_line.endWidth==0.02)
assert(last_line.startColor[1]==0.1 and last_line.endColor[4]==0.5)
assert(not pcall(highlight.settings,{startWidth=0.1,endWidth=math.huge}))
assert(highlight.get_settings().start_width==0.04 and last_line.startWidth==0.04)
tick()
assert(updated==16)
center.y=4
tick()
assert(updated==32)
local a=assets.texture("icon.svg")
assert(assets.texture("icon.svg")==a and decoded==1)
finish()
assert(released==3 and not tick)
print("PASS bounds, idle frames, SVG cache and cleanup")
assert(highlight.object(target)==1)
assert(updated==48)
assert(last_line.startWidth==0.04 and last_line.endColor[4]==0.5)
highlight.stop()
gui_available=false
assert(highlight.object({gameObject=target})==1)
assert(last_material.shader.name=="Unlit/Color")
highlight.stop()
target.dead=true
assert(not pcall(highlight.object,target))
print("PASS single GameObject, component, stale target, live style, shader fallback and validation")
target.dead=nil
scene.find_objects_of_type=function() return {{gameObject=target,name="Single"},{gameObject=target,name="Duplicate"},target} end
assert(highlight.box("GameObject","",16)==1)
highlight.stop()
assert(not pcall(highlight.box,"GameObject","",0/0))
assert(not pcall(highlight.box,"GameObject","",math.huge))
local scheduled=every
every=function() error("scheduler refused") end
local released_before=released
assert(not pcall(highlight.object,target))
assert(released==released_before+2 and last_material.dead)
every=scheduled

local sample_bounds={m_Center=vec3(0,0,0),m_Extents=vec3(1,2,3)}
local sample={full_name="UnityEngine.GameObject",name="Fallback",get_component=function() return {bounds=sample_bounds} end,transform={position=vec3(0/0,0,0)}}
assert(highlight.object(sample)==1)
sample_bounds.m_Center.x=math.huge
tick()
assert(last_line.enabled==false)
sample_bounds.m_Center.x=0
tick()
assert(last_line.enabled==true)
highlight.stop()
print("PASS owner deduplication, nonfinite limits, scheduler rollback and transient invalid bounds")
