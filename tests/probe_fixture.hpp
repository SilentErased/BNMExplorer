#define PROBE_HOST
#include "probe_match.hpp"
#include "probe_lua.hpp"
static int match(lua_State* L){
    ProbeQuery q;
    if(!q.parse(luaL_checkstring(L,1),luaL_checkstring(L,2),luaL_checkstring(L,3)))
        return luaL_error(L,"invalid query");
    lua_pushboolean(L,q.matches("int",luaL_checkstring(L,4),luaL_checkstring(L,5),luaL_checkstring(L,6)));
    return 1;
}
static void fixture(lua_State* L) {
    ProbeQuery q;
    assert(q.parse("exact","9007199254740993"));
    assert(!q.matches("long","9007199254740992",""));
    assert(q.parse("exact","1.00000001") && q.matches("float","1.0",""));
    assert(!q.matches("double","1.0",""));
    assert(q.parse("bytes","ab ??") && q.matches("int","","22AB33"));
    assert(!q.matches("int","","2AB333"));
    assert(q.parse("exact","café","string") && q.matches("string","café","scafé"));
    assert(!q.matches("string","cafe","scafe"));
    lua_register(L,"match",match);
    lua_register(L,"proxy",probe_proxy);
    assert(!luaL_dostring(L,R"lua(
PROBE_FIXTURE=true
local cls={}
function find_class(name) if name=="Fixture" then return cls end end
function cls:get_field(n) return self[n] end
function cls:set_field(n,v) self[n]=v end
function cls:get_method(n,s)
  assert(n=="Increment" and s=="System.Int32")
  return function(d) self.health=self.health+d return self.health end
end
local objects={}
for i=1,2 do objects[i]=setmetatable({addr=i*256,health=100},{__index=cls}) end
function describe(c,n)
  if n=="health" then return {offset=16} end
  if n=="Increment" then return {signature="System.Int32"} end
end
function write(o,n,off,v) assert(off==16) o:set_field(n,v) end
function snapshot(id,m,q,t,prev)
  if not m then return {addresses={1,2},total=2} end
  local o=objects[id] or objects[1]
  local v=o.health
  local h=string.format("%02X%02X0000",v%256,math.floor(v/256))
  local ok=match(m,q,t,tostring(v),h,prev and prev["16"] or "")
  if not id then return true end
  return ok and {{decl="Fixture",offset=16,name="health",type="Int32",kind="int",val=tostring(v),hex=h}} or {},o
end
)lua"));
    assert(!luaL_loadstring(L,probe_source));
    for(auto name:{"snapshot","proxy","describe","write"}) lua_getglobal(L,name);
    if(lua_pcall(L,4,0,0)){fprintf(stderr,"%s\n",lua_tostring(L,-1));abort();}
}
