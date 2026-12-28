#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include <chrono>
#include <cstdio>
static int clock_now(lua_State* l) {
    lua_pushnumber(l, std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
    return 1;
}
int main(int argc, char** argv) {
    auto* l = luaL_newstate();
    luaL_openlibs(l);
    lua_register(l,"clock_now",clock_now);
    for(int i=1;i<argc;i++) {
        if(luaL_loadfile(l,argv[i]) || (i==1 && lua_pcall(l,0,0,0))) {
            fprintf(stderr,"%s\n",lua_tostring(l,-1));
            return 1;
        }
        lua_settop(l,0);
    }
    lua_close(l);
}
