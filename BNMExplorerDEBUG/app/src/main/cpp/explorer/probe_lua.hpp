#pragma once
static int probe_proxy(lua_State* L) {
    luaL_checktype(L,1,LUA_TTABLE);
    lua_newuserdata(L,1);
    lua_pushvalue(L,1);
    lua_setmetatable(L,-2);
    return 1;
}

static const char probe_source[]=R"probe(
local snapshot, proxy, describe, write = ...
local P, results, original = {}, setmetatable({}, {__mode="k"}), ipairs
probe = P
function ipairs(r,...)
  if not results[r] then return original(r,...) end
  return function(t,i) i=i+1 if t[i] then return i,t[i] end end,r,0
end
local function inspect(e) return e.object end
local function key(f) return f.decl.."\0"..f.name.."\0"..f.offset.."\0"..f.type end
local function copy(t)
  local v={} for k,x in pairs(t) do v[k]=x end return v
end
local function search(mode,value,kind,limit,prior)
  limit=limit or 4096
  assert(type(limit)=="number" and limit>=1 and limit<=50000 and limit%1==0,"invalid hit limit")
  local q=type(value)=="number" and string.format("%.17g",value) or value or ""
  assert(type(q)=="string" and not q:find("%z"),"invalid scan text")
  assert(snapshot(nil,mode,q,kind))
  local ids,old={},{}
  if prior then
    for _,e in original(prior) do
      if not old[e.id] then ids[#ids+1]=e.id old[e.id]={} end
      old[e.id][key(e)]=e
    end
  else
    local data,err=snapshot()
    assert(data,err)
    assert(data.addresses,data.error)
    ids=data.addresses
    if data.total>#ids then error("probe: more than 8192 scripts") end
  end
  local rows,methods={},{}
  local r
  local function refine(m,v)
    assert(methods.done,"scan still running")
    local other=search(m,v,kind,limit,rows)
    other:finish()
    rows=results[other].rows()
    methods.truncated=other.truncated
    return r
  end
  function methods:next(v) return refine(mode=="bytes" and "bytes" or "exact",v) end
  function methods:changed() return refine("changed") end
  function methods:unchanged() return refine("same") end
  function methods:to_list()
    local t={} for i,e in original(rows) do t[i]=copy(e) end return t
  end
  local cursor=1
  function methods:cancel() methods.cancelled=true methods.done=true end
  function methods:step()
    if methods.done then return true end
    local id=ids[cursor]
    if id then
      local prev={}
      for _,f in pairs(old[id] or {}) do prev[tostring(f.offset)]=f.hex end
      local fields,obj,partial=snapshot(id,mode,q,kind,prev)
      assert(fields,obj)
      if partial then methods.truncated=true end
      if obj then for _,f in original(fields) do
        local before=old[id] and old[id][key(f)]
        if not prior or before then
          if #rows>=limit then methods.truncated=true methods.done=true return true end
          local n=f.kind=="string" and f.val or tonumber(f.val)
          if (f.kind=="long" or f.kind=="other") and math.abs(n)>9007199254740991 then n=f.val end
          rows[#rows+1]={id=id,name=f.name,decl=f.decl,field_name=f.name,class_name=f.decl,
            offset=f.offset,type=f.type,address=obj.addr+f.offset,object=obj,hex=f.hex,
            previous=before and before.value,value=n,inspect=inspect}
        end
      end end
      cursor=cursor+1
    end
    methods.done=cursor>#ids
    return methods.done
  end
  function methods:finish() while not self:step() do end return self end
  r=proxy{
    __metatable=false, __len=function() return #rows end,
    __index=function(_,i) if rows[i] then return copy(rows[i]) end return methods[i] end,
    __newindex=function(_,i,v)
      local e=assert(rows[i],"probe index out of range")
      write(e.object,e.name,e.offset,v)
    end}
  results[r]={rows=function() return rows end}
  return r
end
function P.begin(v,t,limit)
  t=t or "int"
  assert(({int=true,float=true,double=true,byte=true,long=true,string=true,any=true,bytes=true})[t],"unsupported scan type")
  local mode=t=="bytes" and "bytes" or v==nil and "any" or "exact"
  return search(mode,v,(t=="bytes" or t=="any") and "" or t,limit)
end
function P.scan(...) return P.begin(...):finish() end
function P.scan_signature(s,limit) return P.scan(s,"bytes",limit) end
function P.find(path)
  local owner,name=path:match("^(.+)%.([^.]+)$")
  assert(owner,"expected Class.member: "..path)
  local class=assert(find_class(owner),"class missing: "..path)
  local member=assert(describe(class,name),"member missing: "..path)
  if member.preferred then print("probe: preferred non-generic overload of "..path) end
  if member.offset then
    function member:get(o) return (o or class):get_field(name) end
    function member:set(o,v) return (o or class):set_field(name,v) end
    function member:address(o) assert(not self.is_static,"static field") return o.addr+self.offset end
  else
    function member:call(o,...) return (o or class):get_method(name,self.signature)(...) end
  end
  return member
end
local function pattern(e)
  function e:find() return P.scan_signature(self.text) end
  function e:save(name)
    assert(type(name)=="string" and name:match("^[%w_-]+$"),"invalid signature name")
    return fs.write("probe/"..name..".json",json.encode({text=self.text,class=self.class,field=self.field,offset=self.offset,type=self.type}))
  end
  return e
end
function P.signature_load(name)
  assert(type(name)=="string" and name:match("^[%w_-]+$"),"invalid signature name")
  local s=assert(fs.read("probe/"..name..".json"))
  local e=assert(json.decode(s))
  assert(type(e)=="table" and type(e.text)=="string","invalid signature")
  assert(snapshot(nil,"bytes",e.text,""))
  return pattern(e)
end
function P.signature(e)
  if type(e)=="string" then
    local path=e
    local hits=P.scan(nil,"any")
    e=nil
    for _,hit in ipairs(hits) do
      if hit.class_name.."."..hit.field_name==path then
        assert(not e,"multiple instances for "..path..", pass a scan entry")
        e=hit
      end
    end
    assert(e and not hits.truncated,"no unique numeric field for "..path)
  end
  assert(type(e)=="table" and e.hex and e.hex:sub(1,1)~="s","expected a numeric scan entry")
  return pattern{text=(e.hex:gsub("..","%0 "):sub(1,-2)),class=e.class_name,field=e.field_name,
    offset=e.offset,type=e.type}
end
)probe";

#ifndef PROBE_HOST
static int probe_snapshot(lua_State*);
static int probe_write(lua_State* L) {
    auto* r=(lua_ref*)luaL_checkudata(L,1,mt_ref);
    auto* name=luaL_checkstring(L,2);
    auto offset=luaL_checkinteger(L,3);
    if(!mt_on_main_thread() || !r->inst || !unity_object_alive((Il2CppObject*)r->inst))
        return luaL_error(L,"probe: invalid receiver or thread");
    auto* field=find_member(r->klass,name).field;
    if(!field_metadata_readable(field) || field->offset!=offset || (field->type->attrs & 0x70))
        return luaL_error(L,"probe: field changed or read-only");
    return write_field(L,r,field,4);
}
static int probe_describe(lua_State* L) {
    auto* r=(lua_ref*)luaL_checkudata(L,1,mt_ref);
    auto name=luaL_checkstring(L,2);
    auto* f=find_member(r->klass,name).field;
    const auto& methods=find_candidates(r->klass,name,-1);
    lua_newtable(L);
    if(field_metadata_readable(f) && methods.empty()) {
        lua_pushinteger(L,f->offset); lua_setfield(L,-2,"offset");
        lua_pushboolean(L,f->type->attrs&0x10); lua_setfield(L,-2,"is_static");
    } else {
        if(methods.empty()) return 0;
        if(f || methods.front()->is_generic || (methods.size()>1 && !methods[1]->is_generic))
            return luaL_error(L,"ambiguous or open generic member '%s.%s'",r->klass->name,name);
        auto m=methods.front();
        std::string sig;
        for(int i=0;i<m->parameters_count;++i) {
            if(i) sig+=",";
            sig+=type_full_name(bnm_method_parameter_type(m,i));
        }
        lua_pushstring(L,sig.c_str()); lua_setfield(L,-2,"signature");
        lua_pushboolean(L,methods.size()>1); lua_setfield(L,-2,"preferred");
        lua_pushboolean(L,m->flags&0x10); lua_setfield(L,-2,"is_static");
    }
    return 1;
}
static void open_probe(lua_State* L) {
    if(luaL_loadbuffer(L,probe_source,sizeof(probe_source)-1,"=probe")) lua_error(L);
    lua_pushcfunction(L,probe_snapshot);
    lua_pushcfunction(L,probe_proxy);
    lua_pushcfunction(L,probe_describe);
    lua_pushcfunction(L,probe_write);
    lua_call(L,4,0);
}
#endif
