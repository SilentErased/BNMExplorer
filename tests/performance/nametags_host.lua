local root=menu_path or "../LuXO/"
local original_pcall=pcall
function pcall(fn,...)
  assert(type(fn)=="function","expected function")
  return original_pcall(fn,...)
end
function is_valid(v) return v and not v.dead end
function destroy(v) v.dead=true end
function color(r,g,b,a) return {r=r,g=g,b=b,a=a} end
local vector={}
vector.__index=vector
function vector:dot(v) return self.x*v.x+self.y*v.y+self.z*v.z end
function vector.__sub(a,b) return vec3(a.x-b.x,a.y-b.y,a.z-b.z) end
function vector.__add(a,b) return vec3(a.x+b.x,a.y+b.y,a.z+b.z) end
function vec3(x,y,z) return setmetatable({x=x,y=y,z=z},vector) end
vec2=vec3
local poses,tag,mode=0,nil,0
game_object={}
function game_object.new(name)
  local t={SetParent=function() end}
  function t:get_method()
    if mode==1 then error("missing") end
    return setmetatable({is_valid=function() return true end},{__call=function(_,pos,rot)
      if mode==2 then error("unavailable") end
      t.position,t.rotation=pos,rot
      poses=poses+1
    end})
  end
  local o={transform=t,add_component=function() return {} end,get_component=function() return t end,SetActive=function() end}
  if name=="LuXO Nametag" then tag=o end
  return o
end
local rig={headMesh={transform={position=vec3(3,0,0)}},playerNameVisible="test",scaleFactor=1,GetInstanceID=function() return 7 end}
local function blank() return {} end
local hub={api={prefs={font=1},fonts=assert(loadfile(root.."fonts.lua"))(),slider=blank,add=blank,texture=blank,rect=blank},others=function() return {rig} end}
function hub:toggle(a,b,c,d,spec) self.spec=spec end
assert(loadfile(root.."mods/nametags.lua"))(hub)
hub.api.prefs.nt_advanced=false
local ctx={head={position=vec3(0,0,0),rotation={}}}
for i=0,2 do
  mode=i
  for j=1,4 do
    ctx.now=i+j*.01
    rig.headMesh.transform.position=vec3(j,0,0)
    hub.spec.tick(ctx)
    assert(tag.transform.position.x==j and tag.transform.rotation==ctx.head.rotation)
  end
  hub.spec.off()
  assert(tag.dead)
end
assert(poses==4)
print("tags ok")
