#pragma once
static constexpr char mods_lua[] = R"BNMAPP(local traceback, package_name = ...
local mods, events, jobs, exports = {}, {}, {}, {}
local pumping = false
local pump, current, previous, frame = nil, nil, nil, 0
local api = {profiler = {}}
local methods = {}
local enabled, stats = false, {}
local phases = {update=true, late_update=true, fixed_update=true}
local unavailable = {scene_loaded=true, scene_unloaded=true, app_pause=true, app_quit=true}
local function check(mod)
    assert(not mod.closed, "mod already unloaded")
end
local function call(mod, name, fn, ...)
    local args, count = {...}, select("#", ...)
    local start = enabled and get_time()
    local ok, value = xpcall(function() return fn(unpack(args, 1, count)) end, traceback)
    if start then
        local key = mod.id .. "/" .. name
        local row = stats[key] or {name=key,calls=0,total=0,max=0,errors=0}
        local elapsed = get_time() - start
        row.calls = row.calls + 1
        row.total = row.total + elapsed
        row.max = math.max(row.max, elapsed)
        if not ok then row.errors = row.errors + 1 end
        stats[key] = row
    end
    if not ok then mod.log.error(value) end
    return ok, value
end
local function logger(id)
    local once, last, repeated, deadline = {}, nil, 0, 0
    local function write(level, message)
        local text = "[" .. id .. "][" .. level .. "] " .. tostring(message)
        local now = get_time()
        if text == last and now < deadline then repeated = repeated + 1 return end
        if repeated > 0 then print(last .. " (repeated " .. repeated .. ")") end
        last, repeated, deadline = text, 0, now + 1
        print(text)
    end
    return {
        info=function(m) write("info",m) end,
        warn=function(m) write("warn",m) end,
        error=function(m) write("error",m) end,
        once=function(k,m) if not once[k] then once[k]=true write("info",m) end end
    }
end
function api.profiler.enable(value)
    enabled = value == true
    if enabled then stats = {} end
end
function api.profiler.report()
    local result = {}
    for _,v in pairs(stats) do
        result[#result+1] = {name=v.name,calls=v.calls,total=v.total,average=v.total/v.calls,max=v.max,errors=v.errors}
    end
    table.sort(result,function(a,b) return a.total>b.total end)
    return result
end
function api.list()
    local result = {}
    for i,m in ipairs(mods) do result[i] = m.id end
    return result
end
local function compact(list)
    local pos = 1
    for i=1,#list do
        local item = list[i]
        if not item.dead and not item.mod.closed then list[pos]=item pos=pos+1 end
    end
    for i=#list,pos,-1 do list[i]=nil end
end
local function fire(name,...)
    local list = events[name]
    if not list then return end
    local snapshot = {}
    for i,item in ipairs(list) do snapshot[i]=item end
    list = snapshot
    for i=1,#list do
        local item = list[i]
        if item and not item.dead and not item.mod.closed then
            if not call(item.mod,name,item.fn,...) then item.dead=true end
        end
    end
end
function api.emit(name,...)
    assert(not phases[name] and not unavailable[name], "reserved Unity event")
    fire(name,...)
end
local function save(mod)
    if not mod.dirty then return end
    local ok, err = pcall(function() fs.write(mod.path,json.encode(mod.data)) end)
    if ok then mod.dirty=nil else mod.log.error(err) mod.dirty=get_time()+5 end
end
local function resume_job(job,now)
    if job.test then
        local ok,ready = call(job.mod,"predicate",job.test)
        if not ok then job.dead=true return end
        if not ready and now < job.timeout then return end
        job.ready,job.test = not not ready,nil
    end
    current = job
    local ok,err = coroutine.resume(job.thread,job.ready)
    current = nil
    if not ok then job.mod.log.error(err) end
    job.dead = job.dead or not ok or coroutine.status(job.thread)=="dead"
end
local function tick()
    if not is_main_thread() then return end
    local now = get_time()
    local delta = previous and now-previous or 0
    previous,frame = now,frame+1
    local status = main_thread_status()
    local phase = status.tick_phase
    if status.inside_tick and phases[phase] then fire(phase,delta) end
    pumping=true
    local n = #jobs
    for i=1,n do
        local job = jobs[i]
        if job and not job.mod.closed and not job.dead and frame>=job.frame and now>=job.due then
            if job.thread then
                resume_job(job,now)
            else
                local ok = call(job.mod,job.name,job.fn)
                if job.single or (not ok and job.policy=="stop") then job.dead=true end
                job.errors = ok and 0 or math.min(job.errors+1,7)
                local delay = job.interval
                if not ok and job.policy=="backoff" then delay=math.max(delay,0.125*2^job.errors) end
                job.due=now+delay
            end
        end
    end
    pumping=false
    compact(jobs)
    for _,mod in ipairs(mods) do if mod.dirty and now>=mod.dirty then save(mod) end end
end
local function ensure_pump()
    if not pump then
        assert(has_tick_hook(),"Install a main-thread tick hook first")
        pump = on_update(tick)
    end
end
local function cancel_job(job)
    job.dead=true
end
local function add_job(mod,job)
    check(mod)
    ensure_pump()
    job.mod,job.frame,job.cancel = mod,frame+1,cancel_job
    jobs[#jobs+1]=job
    return job
end
function methods:every(seconds,fn,opts)
    local policy = opts and opts.on_error or "backoff"
    assert(policy=="stop" or policy=="continue" or policy=="backoff","invalid on_error")
    assert(type(fn)=="function" and seconds>=0 and seconds<math.huge,"invalid task")
    return add_job(self,{fn=fn,interval=seconds,due=get_time()+seconds,policy=policy,errors=0,name=opts and opts.name or "task"})
end
function methods:after(seconds,fn)
    local job = self:every(seconds,fn)
    job.single=true
    return job
end
function methods:spawn(fn)
    return add_job(self,{thread=coroutine.create(fn),due=0})
end
local function pause(seconds,frames,predicate,timeout)
    assert(current and current.thread==coroutine.running(),"wait requires mod:spawn")
    assert(seconds>=0 and frames>=1 and frames%1==0,"invalid wait")
    current.due,current.frame = get_time()+seconds,frame+frames
    current.test,current.timeout = predicate,get_time()+(timeout or math.huge)
    return coroutine.yield()
end
function api.wait(seconds) return pause(seconds,1) end
function api.wait_frames(n) return pause(0,n) end
function api.wait_until(fn,timeout)
    assert(type(fn)=="function","predicate required")
    return pause(0,1,fn,timeout)
end
function methods:on(name,fn)
    check(self)
    assert(type(fn)=="function","callback required")
    if unavailable[name] or phases[name] and main_thread_status().tick_phase~=name then
        return nil,"Unity phase unavailable: "..name
    end
    if phases[name] then ensure_pump() end
    local item = {mod=self,fn=fn,cancel=cancel_job}
    local list = events[name] or {}
    list[#list+1]=item
    events[name]=list
    return item
end
function methods:on_load(fn)
    check(self)
    return call(self,"load",fn)
end
function methods:own(item,release)
    check(self)
    local cleanup = release or (type(item)=="function" and item) or (type(item)=="table" and item.cancel) or destroy
    self.cleanup[#self.cleanup+1]=function() cleanup(item) end
    return item
end
function methods:on_unload(fn)
    check(self)
    self.cleanup[#self.cleanup+1]=fn
end
function methods:unload()
    if self.closed then return end
    self.closed=true
    for i=#self.cleanup,1,-1 do call(self,"unload",self.cleanup[i]) end
    save(self)
    self.cleanup={}
    exports[self.id]=nil
    for i,m in ipairs(mods) do if m==self then table.remove(mods,i) break end end
    for name,list in pairs(events) do compact(list) if #list==0 then events[name]=nil end end
    if not pumping then compact(jobs) end
    if #mods==0 and pump then cancel(pump) pump,previous=nil,nil end
end
function api.mod(def)
    local id = def.id
    assert(type(id)=="string" and id:match("^[%w_][%w_.-]*$") and #id<=96,"invalid mod id")
    for _,m in ipairs(mods) do if m.id==id then m:unload() break end end
    local mod = setmetatable({id=id,manifest=def,log=logger(id),cleanup={},path="prefs/"..id..".json"},{__index=methods})
    mods[#mods+1]=mod
    return mod
end
function methods:export(key,value)
    check(self)
    exports[self.id]=exports[self.id] or {}
    exports[self.id][key]=value
end
function api.import(id,key)
    return exports[id] and exports[id][key]
end
function methods:prefs(group)
    check(self)
    ensure_pump()
    local mod = self
    if not mod.data then
        local raw,err = fs.read(mod.path)
        if not raw and fs.exists(mod.path) then error(err) end
        local ok,data = pcall(json.decode,raw or "{}")
        mod.data = ok and type(data)=="table" and data or {}
        mod.raw = raw
    end
    local function backup()
        if mod.raw then
            fs.write(mod.path..".bak",mod.raw)
            mod.raw=nil
            mod.log.warn("Invalid preferences backed up")
        end
    end
    if mod.raw then
        local ok,val=pcall(json.decode,mod.raw)
        if not ok or type(val)~="table" then backup() end
    end
    if type(mod.data[group])~="table" then
        if mod.data[group]~=nil then backup() end
        mod.data[group]={}
    end
    local values = mod.data[group]
    return {entry=function(_,key,default,options)
        local callbacks = {}
        local function valid(value)
            if type(value)~=type(default) then return false end
            if type(value)~="number" then return type(value)=="boolean" or type(value)=="string" end
            return value==value and math.abs(value)<math.huge and (not options or
                (value>=(options.min or -math.huge) and value<=(options.max or math.huge)))
        end
        assert(valid(default),"invalid default")
        if not valid(values[key]) then
            if values[key]~=nil then backup() end
            values[key]=default
            mod.dirty=get_time()+0.5
        end
        return {
            get=function() return values[key] end,
            set=function(_,value)
                check(mod)
                assert(valid(value),"invalid preference: "..key)
                local old=values[key]
                if old==value then return end
                values[key]=value
                mod.dirty=get_time()+0.5
                for _,fn in ipairs(callbacks) do call(mod,"preference",fn,value,old) end
            end,
            on_changed=function(_,fn) callbacks[#callbacks+1]=fn end
        }
    end}
end
local function id_valid(id)
    return type(id)=="string" and #id<=96 and id:match("^[%w_][%w_.-]*$")
end
local function active(id)
    for _,m in ipairs(mods) do if m.id==id then return m end end
end
function api.unload(id)
    local m=active(id)
    if not m then return false end
    m:unload()
    return true
end
local function manifest(folder)
    assert(id_valid(folder),"invalid mod folder")
    local root="mods/"..folder.."/"
    local def=json.decode(assert(fs.read(root.."mod.json")))
    assert(type(def)=="table" and id_valid(def.id),"missing mod id")
    assert(not def.package or def.package==package_name,"game package mismatch")
    assert(type(def.priority or 0)=="number","invalid priority")
    for _,key in ipairs({"dependencies","optional_dependencies","incompatible"}) do
        assert(type(def[key] or {})=="table","invalid "..key)
        for _,id in ipairs(def[key] or {}) do assert(id_valid(id),"invalid dependency") end
    end
    def.folder=folder
    return def
end
local function load_one(def,force)
    local root="mods/"..def.folder.."/"
    local marker=root.."load.pending"
    if not force then assert(not fs.exists(marker),"previous load interrupted") end
    for _,id in ipairs(def.dependencies or {}) do assert(active(id),"missing dependency "..id) end
    for _,id in ipairs(def.incompatible or {}) do assert(not active(id),"incompatible with "..id) end
    for _,mod in ipairs(mods) do
        for _,other in ipairs(mod.manifest.incompatible or {}) do assert(other~=def.id,"incompatible with "..mod.id) end
    end
    local loaded,loading={},{}
    local env=setmetatable({},{__index=_G})
    env._G=env
    env.wait,env.wait_frames,env.wait_until=api.wait,api.wait_frames,api.wait_until
    local function compile(path)
        assert(path:match("^[%w_./-]+%.lua$") and not path:find("..",1,true) and path:sub(1,1)~="/","invalid entry path")
        local source=assert(fs.read(root..path))
        assert(source:byte(1)~=27,"source required")
        return setfenv(assert(loadstring(source,"@"..root..path)),env)
    end
    function env.require(name)
        local path=name:match("%.lua$") and name or name:gsub("%.","/")..".lua"
        if loaded[path]~=nil then return loaded[path] end
        assert(not loading[path],"module cycle "..path)
        if not fs.exists(root..path) then return require(name) end
        loading[path]=true
        local ok,value=pcall(function() return compile(path)() end)
        loading[path]=nil
        if not ok then error(value) end
        if value==nil then value=true end
        loaded[path]=value
        return value
    end
    local run=compile(def.entry or "main.lua")
    fs.write(marker,def.id)
    env.mod=api.mod(def)
    local ok,err=call(env.mod,"entry",run)
    if not ok then env.mod:unload() end
    assert(fs.delete(marker),"cannot clear load marker")
    if not ok then error(err) end
    return env.mod
end
function api.reload(id)
    local m=assert(active(id),"unknown mod")
    local def=manifest(assert(m.manifest.folder,"manifest required"))
    assert(def.id==id,"manifest id changed")
    return load_one(def,true)
end
function api.load_mods()
    local defs,order,state,skipped={},{},{},{}
    for _,item in ipairs(fs.list("mods")) do
        if item.dir and fs.exists(item.path.."/mod.json") then
            local ok,def=pcall(manifest,item.name)
            if not ok then skipped[item.name]=def
            elseif defs[def.id] then skipped[item.name]="duplicate id "..def.id
            else defs[def.id]=def order[#order+1]=def end
        end
    end
    table.sort(order,function(a,b)
        if (a.priority or 0)==(b.priority or 0) then return a.id<b.id end
        return (a.priority or 0)>(b.priority or 0)
    end)
    local function visit(id)
        if active(id) then return end
        assert(state[id]~="loading","dependency cycle "..id)
        assert(not skipped[id],skipped[id])
        local def=assert(defs[id],"missing dependency "..id)
        state[id]="loading"
        for _,dep in ipairs(def.dependencies or {}) do visit(dep) end
        for _,dep in ipairs(def.optional_dependencies or {}) do
            if defs[dep] and not state[dep] then
                local ok,msg=pcall(visit,dep)
                if not ok then skipped[dep]=msg state[dep]="failed" end
            end
        end
        load_one(def,false)
        state[id]="loaded"
    end
    for _,def in ipairs(order) do
        local ok,msg=pcall(visit,def.id)
        if not ok then skipped[def.id]=msg state[def.id]="failed" end
    end
    return api.list(),skipped
end
luabnm=api
return function()
    for i=#mods,1,-1 do if mods[i] then mods[i]:unload() end end
end
)BNMAPP";
