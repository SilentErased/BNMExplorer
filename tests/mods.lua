local files,folders,log,clock = {},{},{},0
local run,slots,count = nil,0,0
local old_print = print
function print(line) log[#log+1]=line end
function get_time() return clock end
function is_main_thread() return true end
function main_thread_status() return {tick_phase="update",inside_tick=true} end
function has_tick_hook() return true end
function on_update(fn) run=fn slots=slots+1 return slots end
function cancel(id) slots=slots-1 run=nil end
function destroy(item) item.freed=true end
fs={
    list=function() return folders end,
    exists=function(path) return files[path]~=nil end,
    read=function(path) return files[path] end,
    write=function(path,data) files[path]=data return true end,
    delete=function(path) files[path]=nil return true end
}
json={encode=function(v) return v end,decode=function(v) if type(v)=="table" then return v end end}
local function step()
    clock=clock+1
    run()
end
local cleanup=assert(loadstring(mod_source,"=mods"))(tostring,"fixture")
local api=luabnm
api.profiler.enable(true)
local m=api.mod({id="demo"})
assert(m:on_load(function() count=count+1 end))
local obj=m:own({})
local order={}
m:on_unload(function() order[#order+1]=1 end)
m:on_unload(function() error("cleanup") end)
m:on_unload(function() order[#order+1]=2 end)
m.log.once("a","once")
m.log.once("a","once")
assert(#log==1)
m.log.info("a")
m.log.warn("a")
m.log.error("a")
local ev=0
local sub=m:on("custom",function(n) ev=ev+n end)
api.emit("custom",4)
sub:cancel()
api.emit("custom",4)
assert(ev==4 and not m:on("fixed_update",function() end))
local up=m:on("update",function() ev=ev+1 end)
local errors=0
m:every(0,function() errors=errors+1 error("failure") end,{on_error="stop"})
local attempts=0
m:every(0,function() attempts=attempts+1 if attempts==1 then error("retry") end end)
m:after(0,function() count=count+1 end)
local done=0
for i=1,1000 do
    m:spawn(function()
        api.wait(1)
        api.wait_frames(2)
        assert(api.wait_until(function() return true end,2))
        done=done+1
    end)
end
local inactive=m:spawn(function() error("cancelled") end)
inactive:cancel()
assert(slots==1 and not pcall(api.wait,0))
for i=1,5 do step() end
assert(done==1000 and ev==9 and count==2 and errors==1 and attempts==5)
up:cancel()
files["prefs/demo.json"]="broken"
local pref=m:prefs("test"):entry("value",2,{min=1,max=3})
assert(pref:get()==2 and files["prefs/demo.json.bak"]=="broken")
pref:on_changed(function(n,o) assert(n==3 and o==2) count=count+1 end)
pref:set(3)
assert(not pcall(pref.set,pref,5))
step()
assert(files["prefs/demo.json"].test.value==3 and count==3)
m:export("item",5)
assert(api.import("demo","item")==5)
m:unload()
assert(slots==0 and obj.freed and order[1]==2 and order[2]==1 and not api.import("demo","item"))
assert(#api.profiler.report()>0)
api.profiler.enable(false)
local function fixture(id,deps,code)
    local path="mods/"..id
    folders[#folders+1]={name=id,dir=true,path=path}
    files[path.."/mod.json"]={id=id,dependencies=deps,package="fixture"}
    files[path.."/main.lua"]=code
end
fixture("a",{"b"},'assert(luabnm.import("b","x")==1 and shared==nil) mod:export("n",require("lib"))')
fixture("b",{},'shared=42 mod:export("x",1)')
files["mods/a/lib.lua"]="return 7"
fixture("c",{"d"},"")
fixture("d",{"c"},"")
fixture("e",{},"")
files["mods/e/load.pending"]="e"
local list,skipped=api.load_mods()
assert(#list==2 and list[1]=="b" and skipped.c and skipped.d and skipped.e and api.import("a","n")==7)
files["mods/a/lib.lua"]="return 8"
assert(api.reload("a") and api.import("a","n")==8)
assert(api.unload("b"))
cleanup()
assert(#api.list()==0)
for i=1,100 do
    api.mod({id="again"}):after(0,function() error("cancelled") end)
    cleanup()
    assert(slots==0 and #api.list()==0)
end
print=old_print
print("Lua mod fixtures passed")
