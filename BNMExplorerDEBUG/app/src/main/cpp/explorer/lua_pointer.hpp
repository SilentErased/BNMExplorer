/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                  ./lua_pointer.hpp
          Keep 64-bit addresses exact in Lua
*/

#pragma once

static constexpr const char* mt_ptr = "luabnm.ptr";

static uintptr_t* as_pointer(lua_State* L, int idx) {
    if (lua_type(L, idx) != LUA_TUSERDATA || lua_objlen(L, idx) != sizeof(uintptr_t) || !lua_getmetatable(L, idx)) return nullptr;
    luaL_getmetatable(L, mt_ptr);
    bool match = lua_rawequal(L, -1, -2);
    lua_pop(L, 2);
    return match ? static_cast<uintptr_t*>(lua_touserdata(L, idx)) : nullptr;
}

static int push_pointer(lua_State* L, uintptr_t value) {
    *static_cast<uintptr_t*>(lua_newuserdata(L, sizeof(value))) = value;
    luaL_getmetatable(L, mt_ptr);
    lua_setmetatable(L, -2);
    return 1;
}

static int l_ptr(lua_State* L) {
    return push_pointer(L, lua_check_address(L, 1));
}

static int pointer_hex(lua_State* L) {
    char text[2 + sizeof(uintptr_t) * 2 + 1];
    uintptr_t value;
    if (lua_type(L,1)==LUA_TNUMBER && lua_tonumber(L,1)<0) {
        lua_pushnumber(L,-lua_tonumber(L,1));
        value=uintptr_t(0)-lua_check_address(L,-1);
        lua_pop(L,1);
    } else value=lua_check_address(L,1);
    snprintf(text, sizeof(text), "0x%llX", static_cast<unsigned long long>(value));
    lua_pushstring(L, text);
    return 1;
}

static int pointer_shift(lua_State* L, bool subtract) {
    int index = !subtract && as_pointer(L, 2) ? 2 : 1;
    uintptr_t base = lua_check_address(L, index);
    int delta_index = 3 - index;
    bool negative = lua_type(L, delta_index) == LUA_TNUMBER && lua_tonumber(L, delta_index) < 0;
    if (negative) {
        lua_pushnumber(L, -lua_tonumber(L, delta_index));
        delta_index = lua_gettop(L);
    }
    uintptr_t offset = lua_check_address(L, delta_index);
    subtract ^= negative;
    if (subtract ? offset > base : offset > UINTPTR_MAX - base) return luaL_error(L, "pointer arithmetic overflow");
    return push_pointer(L, subtract ? base - offset : base + offset);
}

static void register_pointer(lua_State* L) {
    const luaL_Reg methods[] = {
        {"__add", [](lua_State* s){return pointer_shift(s, false);}},
        {"__sub", [](lua_State* s){return pointer_shift(s, true);}},
        {"__eq", [](lua_State* s){lua_pushboolean(s, lua_check_address(s, 1) == lua_check_address(s, 2));return 1;}},
        {"__lt", [](lua_State* s){lua_pushboolean(s, lua_check_address(s, 1) < lua_check_address(s, 2));return 1;}},
        {"__le", [](lua_State* s){lua_pushboolean(s, lua_check_address(s, 1) <= lua_check_address(s, 2));return 1;}},
        {"__tostring", pointer_hex}, {nullptr, nullptr}
    };
    luaL_newmetatable(L, mt_ptr);
    luaL_register(L, nullptr, methods);
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "__metatable");
    lua_pop(L, 1);
    lua_register(L, "ptr", l_ptr);
}
