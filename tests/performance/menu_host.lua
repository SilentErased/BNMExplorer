local root=menu_path or "menu/"
local now,button,task,cancelled=0,false,nil,false
local calls,axes,reads,colors=0,0,0,0
local objects={}
local function nothing() end
local function new_transform()
  return {position={x=0,y=0,z=0},SetParent=nothing,InverseTransformPoint=function() return {x=0,y=0,z=-99} end}
end
function is_valid(value) return value and not value.dead end
function destroy(value) value.dead=true end
function vec3(x,y,z) return {x=x,y=y,z=z} end
vec2=vec3
function quat(x,y,z,w) return {x=x,y=y,z=z,w=w} end
function color(r,g,b,a) colors=colors+1 return {r=r,g=g,b=b,a=a} end
local function object(name)
  local o={transform=new_transform(),SetActive=function(self,v) self.enabled=v end,
    add_component=function() return {} end,get_component=function(self,key)
      if key=="UnityEngine.RectTransform" then return self.transform end
      if key=="UnityEngine.Renderer" then return {material={}} end
    end}
  objects[name]=o
  return o
end
game_object={Find=function(name) return objects[name] end,new=object,CreatePrimitive=object}
primitive_type={sphere=1}
local classes={
  ["GorillaTagger"]={Instance={leftHandTransform=new_transform(),rightHandTransform=new_transform()}},
  ["UnityEngine.Camera"]={main={transform=new_transform()}},
  ["UnityEngine.Shader"]={Find=function() return {} end},
  ["GorillaLocomotion.GTPlayer"]={Instance={headCollider={transform=new_transform()},playerRigidBody={},scale=1}}
}
function find_class(name) reads=reads+1 return classes[name] or {} end
function get_time() return now end
function new_struct(_,args) return args end
function is_main_thread() return true end
function has_tick_hook() return true end
function main_thread(fn) fn() end
function on_update(fn) task=fn return 1 end
function cancel() cancelled=true end
function require(file) return assert(loadfile(root..file))() end
assets={texture=function() return {} end,release=nothing}
audio={load=function() return {} end,stop=nothing,play=nothing}
fs={exists=function() return false end,read=function(name)
  if name:match("%.lua$") then return 'return assert(loadfile("'..root..name..'"))(...)' end
end}
xr={get_bool_feature=function(key,side) calls=calls+1 return key=="secondary_button" and side=="left" and button end,
  get_float_feature=function() calls=calls+1 return 0 end,
  get_vector2_feature=function() axes=axes+1 return vec2(0,0) end}
local function read_hand(hand,secondary) calls=calls+1 return false,secondary or false,0,0 end
if batch~=false then xr.read_hand=read_hand end
local log=print
function print(message) assert(not tostring(message):match("^LuXO | ") and not tostring(message):match("warmup:") and not tostring(message):match("stopped") and not tostring(message):match("hologram:"),message) end
assert(loadfile(root.."main.lua"))()
local function frame()
  now=now+1/90
  task()
  assert(not cancelled)
end
local function measure(name,fn)
  for i=1,300 do fn() end
  local timings={}
  for k=1,7 do
    collectgarbage("collect")
    calls,axes,reads,colors=0,0,0,0
    local start=clock_now()
    for i=1,5000 do fn() end
    timings[k]=(clock_now()-start)*200
  end
  table.sort(timings)
  log(name,string.format("%.3f",timings[4]),calls,axes,reads,colors)
end
measure("closed",frame)
button=true frame() button=false
assert(objects["LuXO Menu"].enabled)
measure("opened",frame)
button=true frame() button=false
for i=1,50 do frame() end
assert(not objects["LuXO Menu"].enabled)
button=true frame() button=false frame()
assert(objects["LuXO Menu"].enabled)
luxo_stop()
assert(cancelled and objects["LuXO Menu"].dead)
local notices=0
local api={prefs={},add=function() return {} end,ui={},in_public_room=function() return false end,notice=function() notices=notices+1 end}
local hub=assert(loadfile(root.."mods/core.lua"))(api)
hub.gun={begin_frame=nothing}
local ticks,stops=0,0
for i=1,200 do
  hub:toggle("Test","x"..i,"x","",{tick=function(ctx) assert(not ctx.edge.ra) ticks=ticks+1 end,off=function() stops=stops+1 end})
end
for i=1,5 do api.prefs["x"..i]=true end
local function tick()
  now=now+1/90
  hub:tick(now,false)
end
measure("active_5",tick)
assert(ticks==35300*5)
hub:restore()
assert(stops==5)
hub:toggle("Test","bad","bad","",function() error("expected") end)
api.prefs.bad=true
tick()
assert(not api.prefs.bad and notices==1)
local player=hub:player()
for _,enabled in ipairs({false,true}) do
  xr.read_hand=enabled and read_hand or nil
  button=true
  hub.prev={}
  local c=hub:context(player,now,true)
  assert(c.edge.lb and c.head==player.headCollider.transform and c.body==player.playerRigidBody and c.scale==1)
  assert(c.left and c.right and c.input.ls==c.input.ls and c.input.rs)
  assert(not hub:context(player,now,true).edge.lb)
  button=false
end
local prefs={hue=.73,sat=.77,val=1}
local theme=assert(loadfile(root.."theme.lua"))({prefs=prefs})
for i=0,60 do
  prefs.hue=i/60
  local base=theme.colors(0)
  prefs.rainbow=true
  local same=theme.colors(i/60/.12)
  prefs.rainbow=false
  assert(math.abs(base.r-same.r)<.021 and math.abs(base.g-same.g)<.021 and math.abs(base.b-same.b)<.021)
end
local before=ticks
api.prefs.x2=true
tick()
api.prefs.x2=false
tick()
assert(ticks==before+1 and stops==6)
local warnings=0
hub.throwables={warn=function() warnings=warnings+1 end}
hub:toggle("Snowball","room_test","room","",function() error("unexpected activation") end)
api.prefs.room_test=true
tick()
assert(warnings==1 and not api.prefs.room_test and notices==1)
hub:restore()
local late,frames=0,0
hub:on_frame(function(value) assert(type(value)=="number") frames=frames+1 end)
hub:on_late(function(value) assert(type(value)=="table") late=late+1 end)
tick()
assert(frames==1 and late==0)
api.prefs.x3=true
tick()
assert(frames==2 and late==1)
api.prefs.x3=false
tick()
assert(frames==3 and late==1 and notices==1)
log("ok")
