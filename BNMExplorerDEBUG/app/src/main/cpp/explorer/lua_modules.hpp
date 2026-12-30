/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                  ./lua_modules.hpp
                Load workspace modules
*/

#pragma once
#include <string>
#include <algorithm>
#include "workspace.hpp"
#include "lua_values.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

static const char* module_cache_key = "luabnm.loaded";
static int module_loading_tag = 0;

static std::string module_key_from_name(const char* name) {
    std::string n = name;
    std::replace(n.begin(), n.end(), '\\', '/');
    if (n.find('/') != std::string::npos && ws_sanitize_path(n, false).empty()) return {};
    for (const std::string_view suffix : {std::string_view(".luab"), std::string_view(".lua")})
        if (n.size() >= suffix.size() && n.compare(n.size() - suffix.size(), suffix.size(), suffix) == 0) {
            n.erase(n.size() - suffix.size());
            return n;
        }
    std::replace(n.begin(), n.end(), '.', '/');
    return n;
}

static void module_cache_reset(lua_State* L) {
    lua_newtable(L);
    lua_setfield(L, LUA_REGISTRYINDEX, module_cache_key);
}

static bool require_module(lua_State* L, const char* name, char* error, size_t error_size) {
    error[0] = '\0';
    std::string key = ws_sanitize_path(module_key_from_name(name), false);
    lua_getfield(L, LUA_REGISTRYINDEX, module_cache_key);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        module_cache_reset(L);
        lua_getfield(L, LUA_REGISTRYINDEX, module_cache_key);
    }
    int cache = lua_gettop(L);
    std::string candidates[4] = {
        ws_sanitize_path(key + ".luab", true),
        ws_sanitize_path(key + ".lua", true),
        ws_sanitize_path(key + "/init.luab", true),
        ws_sanitize_path(key + "/init.lua", true)
    };
    if (key.empty() || (candidates[0].empty() && candidates[1].empty() && candidates[2].empty() && candidates[3].empty())) {
        snprintf(error, error_size, "invalid workspace module name '%s'", name);
        lua_settop(L, cache - 1);
        return false;
    }
    std::string alias_key = ":" + key;
    lua_getfield(L, cache, alias_key.c_str());
    if (const char* alias = lua_tostring(L, -1)) {
        candidates[0] = alias;
        candidates[1].clear();
        candidates[2].clear();
        candidates[3].clear();
    }
    lua_pop(L, 1);
    std::string path;
    std::string source;
    for (const auto& candidate : candidates) {
        if (candidate.empty()) continue;
        lua_getfield(L, cache, candidate.c_str());
        if (lua_islightuserdata(L, -1) && lua_touserdata(L, -1) == &module_loading_tag) {
            snprintf(error, error_size, "circular require of '%s'", name);
            lua_settop(L, cache - 1);
            return false;
        }
        if (!lua_isnil(L, -1)) {
            lua_pushlstring(L, candidate.data(), candidate.size());
            lua_setfield(L, cache, alias_key.c_str());
            lua_replace(L, cache);
            lua_settop(L, cache);
            return true;
        }
        lua_pop(L, 1);
        if (ws_read_file(candidate, source)) {
            path = candidate;
            break;
        }
    }
    if (path.empty()) {
        snprintf(error, error_size, "module '%s' not found in workspace (looked for %s, %s, %s and %s)", name,
                 candidates[0].c_str(), candidates[1].c_str(), candidates[2].c_str(), candidates[3].c_str());
        lua_settop(L, cache - 1);
        return false;
    }

    lua_pushlightuserdata(L, &module_loading_tag);
    lua_setfield(L, cache, path.c_str());

    std::string chunk_name = "=" + path;
    int status = luaL_loadbuffer(L, source.data(), source.size(), chunk_name.c_str());
    if (status == 0) {
        lua_pushstring(L, name);
        status = lua_pcall(L, 1, 1, 0);
    }
    if (status != 0) {
        const char* message = lua_tostring(L, -1);
        snprintf(error, error_size, "%s", message ? message : "error while loading module");
        lua_pushnil(L);
        lua_setfield(L, cache, path.c_str());
        lua_settop(L, cache - 1);
        return false;
    }
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_pushboolean(L, 1);
    }
    lua_pushvalue(L, -1);
    lua_setfield(L, cache, path.c_str());
    lua_pushlstring(L, path.data(), path.size());
    lua_setfield(L, cache, alias_key.c_str());
    lua_replace(L, cache);
    lua_settop(L, cache);
    return true;
}

static int l_require(lua_State* L) {
    size_t length = 0;
    const char* name = luaL_checklstring(L, 1, &length);
    if (memchr(name,0,length)) return luaL_error(L,"module name contains a zero byte");
    char error[512];
    if (!require_module(L, name, error, sizeof(error))) return luaL_error(L, "%s", error);
    return 1;
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
