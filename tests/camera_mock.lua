local tick,backend,pending
local draws,reads,released=0,0,0
function vec3(x,y,z) return {x=x,y=y,z=z} end
function is_main_thread() return true end
function is_valid(obj) return obj and not obj.dead end
function has_tick_hook() return true end
function get_time() return 1 end
function every(interval,fn) tick=fn return 3 end
function cancel(id) assert(id==3) tick=nil end
dev={main_tasks=function() end}
local function transform() return {position=vec3(3,4,5),eulerAngles=vec3(0,45,0)} end
local src={transform=transform(),name="Source",GetInstanceID=function() return 7 end,gameObject={activeInHierarchy=true}}
local renderer=setmetatable({is_valid=function() return true end},{__call=function() draws=draws+1 end})
local dst={transform=transform(),get_method=function() return renderer end}
local function new()
    return {SetActive=function() end,add_component=function() return dst end,Create=function() return true end,
        destroy=function(self) self.dead=true released=released+1 end,Release=function() end,
        ReadPixels=function() end,GetPixels32=function() return "pixels" end}
end
function find_class(name) return {new=new,main=src} end
signal={
    _source=function() return src end,stop_camera=function() end,select_camera=function(v) return v end,
    start_render_texture_encoder=function(t,w,h) assert(w==960 and h==540) return backend end,
    readback_pending=function() return pending end,
    request_render_texture_readback=function() reads=reads+1 end,
    push_rgba=function(p) assert(p=="pixels") reads=reads+1 return true end
}
initialize_camera()
for _,mode in ipairs({"texture","async_buffer","buffer"}) do
    backend=mode
    signal.select_camera(7)
    signal.start_camera(960,540,30)
    assert(tick)
    tick()
    assert(dst.transform.position==src.transform.position)
    if mode=="async_buffer" then
        pending=true
        local before=draws
        tick()
        assert(draws==before)
        pending=false
    end
    signal.set_view_rotation(90,5)
    tick()
    assert(dst.transform.eulerAngles.y==90)
    signal.stop_camera()
    assert(not tick)
end
assert(draws==6 and reads==4 and released==7)
print("PASS camera controls, three backends, pending readback and stop")
