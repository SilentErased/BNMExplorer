from pathlib import Path
import tempfile
import subprocess

root = Path(__file__).resolve().parents[2]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp'
code = (src / 'explorer/lua_xr.hpp').read_text()
side = code[code.index('static int xr_side_from_arg'):code.index('static MethodInfo* xr_find_static')]
usage = code[code.index('static BNM::Structures::Mono::String* xr_usage_string'):code.index('template <typename T>\nstatic bool xr_try_get')]
hand = code[code.index('static int l_xr_read_hand'):code.index('static int l_xr_is_available')]
fixture = r'''
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdint>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
struct Il2CppObject {};
namespace BNM::Structures::Mono { using String=Il2CppObject; }
static int allocations,handles,released,devices,queries;
static bool connected=true;
static Il2CppObject data[32];
static Il2CppObject* create_target(unsigned h) { return &data[h]; }
namespace BNM::Internal {
struct {
    Il2CppObject* (*il2cpp_gchandle_get_target)(unsigned)=create_target;
    bool il2cpp_gchandle_new=true, il2cpp_gchandle_free=true;
} il2cppMethods;
}
static Il2CppObject* CreateMonoString(const char*) { return &data[++allocations]; }
static const char* mt_ref="ref";
struct lua_ref { unsigned handle; };
static void* test_udata(lua_State* l,int i,const char*) { return lua_touserdata(l,i); }
static void push_object(lua_State* l,Il2CppObject* obj) {
    auto* ref=(lua_ref*)lua_newuserdata(l,sizeof(lua_ref));
    ref->handle=obj-data;
    ++handles;
    luaL_getmetatable(l,mt_ref);
    lua_setmetatable(l,-2);
}
static int release(lua_State*) { ++released; return 0; }
static bool xr_get_device(int side,uint64_t& id) { ++devices; id=side; return connected; }
''' + side + usage + r'''
template <typename T>
static bool xr_try_get(lua_State* l,const char*,const char*,const char*,uint64_t id,const char* key,T* out) {
    assert(xr_usage_string(l,key));
    ++queries;
    if (!strcmp(key,"Grip")) *out=NAN;
    else if (!strcmp(key,"Trigger")) *out=.75;
    else *out=!strcmp(key,"PrimaryButton") && id;
    return true;
}
''' + hand + r'''
int main() {
    auto* l=luaL_newstate();
    luaL_openlibs(l);
    luaL_newmetatable(l,mt_ref);
    lua_pushcfunction(l,release);
    lua_setfield(l,-2,"__gc");
    lua_pop(l,1);
    lua_register(l,"sample",l_xr_read_hand);
    assert(!luaL_dostring(l,"for i=1,1000 do local a,b,t,g=sample('right') assert(a and not b and t==.75 and g==0) end"));
    assert(devices==1000 && queries==4000 && allocations==4 && handles==4);
    assert(!luaL_dostring(l,"local a,b=sample('left',true) assert(not a and b) assert(not pcall(sample,'bad'))"));
    assert(queries==4003 && allocations==4);
    connected=false;
    assert(!luaL_dostring(l,"local a,b,t,g=sample(1) assert(not a and not b and t==0 and g==0)"));
    assert(queries==4003);
    connected=true;
    BNM::Internal::il2cppMethods.il2cpp_gchandle_get_target=nullptr;
    assert(!luaL_dostring(l,"sample(0)"));
    assert(allocations==8 && handles==4);
    lua_close(l);
    assert(released==4);
}
'''
with tempfile.TemporaryDirectory() as folder:
    file = Path(folder) / 'fixture.cpp'
    file.write_text(fixture)
    exe = file.with_suffix('')
    subprocess.run(['g++','-std=c++20','-w','-O1','-I'+str(src/'lua'),file,*sorted((src/'lua').glob('*.c')),'-o',exe],check=True)
    subprocess.run([exe],check=True)
