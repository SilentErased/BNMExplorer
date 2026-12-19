/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./lua_scene.hpp
         Find Unity objects and loaded assets
*/

#pragma once
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <mutex>
#include <memory>
#include <unordered_map>
#include <vector>
#include <utility>
#include "lua_objects.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

static Array<Il2CppObject*>* find_objects_array(Il2CppClass* klass, char* err, size_t err_size) {
    err[0] = '\0';
    Il2CppClass* uo = find_class_cached("UnityEngine.Object", "");
    if (!uo) {
        snprintf(err, err_size, "UnityEngine.Object not found");
        return nullptr;
    }
    Il2CppObject* type_obj = (Il2CppObject*)Class(klass).GetMonoType();
    if (!type_obj) {
        snprintf(err, err_size, "type object unavailable");
        return nullptr;
    }
    struct attempt {
        const char* name;
        int argc;
    };
    static const attempt attempts[] = {
        {"FindObjectsOfType", 1},
        {"FindObjectsByType", 1},
        {"FindObjectsByType", 2},
        {"FindObjectsOfType", 2}
    };
    for (const auto& a : attempts) {
        const auto& cand = find_candidates(uo, a.name, a.argc);
        for (auto* mi : cand) {
            if (type_full_name(bnm_method_parameter_type(mi, 0)) != "System.Type") continue;
            value_slot extra;
            memset(extra.bytes, 0, sizeof(extra.bytes));
            void* args[2] = {type_obj, extra.bytes};
            char call_err[256];
            void* ret = invoke_raw(mi, nullptr, args, call_err, sizeof(call_err));
            if (call_err[0] != '\0') {
                snprintf(err, err_size, "%s", call_err);
                return nullptr;
            }
            return (Array<Il2CppObject*>*)ret;
        }
    }
    snprintf(err, err_size, "FindObjectsOfType not found");
    return nullptr;
}

struct lua_scene_gc_handle_guard {
    Il2CppGCHandle handle{};

    ~lua_scene_gc_handle_guard() {
        free_handle(handle);
    }
};

struct lua_scene_cache_objects {
    std::vector<Il2CppGCHandle> handles;

    ~lua_scene_cache_objects() {
        for (Il2CppGCHandle handle : handles) free_handle(handle);
    }
};

struct lua_scene_cache_entry {
    std::shared_ptr<const lua_scene_cache_objects> objects;
    std::chrono::steady_clock::time_point updated;
};

static std::mutex g_lua_scene_cache_mutex;
static std::unordered_map<Il2CppClass*, lua_scene_cache_entry> g_lua_scene_cache;
static constexpr size_t g_lua_scene_cache_limit = 64;
static constexpr std::chrono::milliseconds g_lua_scene_cache_ttl{2000};

static bool lua_scene_cache_read(Il2CppClass* klass, std::shared_ptr<const lua_scene_cache_objects>& objects) {
    std::lock_guard<std::mutex> lock(g_lua_scene_cache_mutex);
    auto it = g_lua_scene_cache.find(klass);
    if (it == g_lua_scene_cache.end()) return false;
    if (std::chrono::steady_clock::now() - it->second.updated >= g_lua_scene_cache_ttl) {
        g_lua_scene_cache.erase(it);
        return false;
    }
    objects = it->second.objects;
    return static_cast<bool>(objects);
}

static std::shared_ptr<const lua_scene_cache_objects> lua_scene_cache_write(Il2CppClass* klass, const std::vector<Il2CppObject*>& objects) {
    if (objects.size() > 65536) return nullptr;
    auto stored = std::make_shared<lua_scene_cache_objects>();
    stored->handles.reserve(objects.size());
    for (Il2CppObject* object : objects) {
        if (!object) continue;
        Il2CppGCHandle handle = new_handle(object);
        if (!handle) return nullptr;
        stored->handles.push_back(handle);
    }
    std::lock_guard<std::mutex> lock(g_lua_scene_cache_mutex);
    if (g_lua_scene_cache.size() >= g_lua_scene_cache_limit && g_lua_scene_cache.find(klass) == g_lua_scene_cache.end()) {
        auto oldest = g_lua_scene_cache.begin();
        for (auto it = g_lua_scene_cache.begin(); it != g_lua_scene_cache.end(); ++it)
            if (it->second.updated < oldest->second.updated) oldest = it;
        g_lua_scene_cache.erase(oldest);
    }
    g_lua_scene_cache[klass] = {stored, std::chrono::steady_clock::now()};
    return stored;
}

static size_t lua_scene_cache_clear() {
    std::lock_guard<std::mutex> lock(g_lua_scene_cache_mutex);
    size_t count = g_lua_scene_cache.size();
    g_lua_scene_cache.clear();
    return count;
}

static int l_scene_invalidate_cache(lua_State* L) {
    lua_pushnumber(L, (lua_Number)lua_scene_cache_clear());
    return 1;
}

static int push_objects_of_class(lua_State* L, Il2CppClass* klass) {
    std::shared_ptr<const lua_scene_cache_objects> objects;
    if (!lua_scene_cache_read(klass, objects)) {
        std::vector<Il2CppObject*> fresh_objects;
        lua_scene_gc_handle_guard array_root;
        char err[256];
        auto* arr = find_objects_array(klass, err, sizeof(err));
        if (err[0] != '\0') return luaL_error(L, "%s", err);
        if (arr) {
            array_root.handle = new_handle(reinterpret_cast<Il2CppObject*>(arr));
            if (!array_root.handle) return luaL_error(L, "FindObjects array could not be rooted with an IL2CPP GC handle");
            if (!is_readable_bytes(arr, sizeof(Array<Il2CppObject*>)))
                return luaL_error(L, "FindObjects returned an unreadable array");
            size_t capacity = static_cast<size_t>(arr->capacity);
            if (capacity > 65536) return luaL_error(L, "FindObjects result exceeds the 65536 object cache limit");
            fresh_objects.reserve(capacity);
            constexpr size_t chunk_items = 256;
            for (size_t offset = 0; offset < capacity; offset += chunk_items) {
                size_t count = std::min(chunk_items, capacity - offset);
                if (!is_readable_bytes(&arr->m_Items[offset], count * sizeof(Il2CppObject*)))
                    return luaL_error(L, "FindObjects returned an unreadable array buffer");
                for (size_t i = 0; i < count; ++i) {
                    Il2CppObject* obj = arr->m_Items[offset + i];
                    if (obj) fresh_objects.push_back(obj);
                }
            }
        }
        objects = lua_scene_cache_write(klass, fresh_objects);
        if (!objects) return luaL_error(L, "FindObjects results could not be rooted with IL2CPP GC handles");
    }
    auto& il2cpp_methods = BNM::Internal::il2cppMethods;
    if (!il2cpp_methods.il2cpp_gchandle_get_target) return luaL_error(L, "IL2CPP GC handle target API is unavailable");
    lua_newtable(L);
    int n = 0;
    for (Il2CppGCHandle handle : objects->handles) {
        Il2CppObject* object = il2cpp_methods.il2cpp_gchandle_get_target(handle);
        if (!object) continue;
        push_object(L, object);
        if (!lua_isnil(L, -1)) lua_rawseti(L, -2, ++n);
        else lua_pop(L, 1);
    }
    return 1;
}

static int l_find_class(lua_State* L) {
    const char* full_name = luaL_checkstring(L, 1);
    const char* asm_name = lua_gettop(L) >= 2 && lua_isstring(L, 2) ? lua_tostring(L, 2) : "";
    Il2CppClass* k = find_class_cached(full_name, asm_name);
    push_ref(L, k, nullptr);
    return 1;
}

static int l_wrap(lua_State* L) {
    uintptr_t addr = lua_check_address(L, 1);
    if (!address_plausible(addr)) {
        lua_pushnil(L);
        return 1;
    }
    auto* obj = (Il2CppObject*)addr;
    if (!is_readable_bytes(obj, sizeof(Il2CppObject))) {
        lua_pushnil(L);
        return 1;
    }
    if (!address_plausible((uintptr_t)obj->klass) || !is_readable_bytes(obj->klass, 128)) {
        lua_pushnil(L);
        return 1;
    }
    push_object(L, obj);
    return 1;
}

static int l_type_name(lua_State* L) {
    auto* r = (lua_ref*)test_udata(L, 1, mt_ref);
    if (r) {
        lua_pushstring(L, lua_class_full_name(r->klass).c_str());
        return 1;
    }
    if (test_udata(L, 1, mt_method)) {
        lua_pushstring(L, "method");
        return 1;
    }
    vec_value v;
    if (lua_istable(L, 1) && read_vec(L, 1, v)) {
        lua_pushstring(L, "vec");
        return 1;
    }
    lua_pushstring(L, luaL_typename(L, 1));
    return 1;
}

static int l_is_valid(lua_State* L) {
    if (lua_isnoneornil(L, 1)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    auto* r = (lua_ref*)test_udata(L, 1, mt_ref);
    lua_pushboolean(L, r ? ref_is_valid(r) : 1);
    return 1;
}

static int l_destroy(lua_State* L) {
    bool is_ref = false;
    uintptr_t addr = ref_address_at(L, 1, is_ref);
    if (!addr) return luaL_error(L, "object expected");
    bool has_delay = lua_gettop(L) >= 2 && lua_isnumber(L, 2);
    float delay = has_delay ? (float)lua_tonumber(L, 2) : 0.0f;
    int result = destroy_object(L, addr, has_delay, delay);
    lua_scene_cache_clear();
    return result;
}

static int l_scene_get_objects(lua_State* L) {
    Il2CppClass* go = find_class_cached("UnityEngine.GameObject", "");
    if (!go) return luaL_error(L, "UnityEngine.GameObject not found");
    return push_objects_of_class(L, go);
}

static int l_scene_find_objects_of_type(lua_State* L) {
    Il2CppClass* k = class_from_arg(L, 1);
    if (!k) return luaL_error(L, "type not found");
    return push_objects_of_class(L, k);
}

static int l_scene_find_assets(lua_State* L) {
    if (!mt_on_main_thread()) return luaL_error(L, "run Resources.FindObjectsOfTypeAll on the Unity main thread");
    auto* type = class_from_arg(L, 1);
    auto* resources = find_class_cached("UnityEngine.Resources", "");
    if (!type || !resources) return luaL_error(L, "class unavailable, use a qualified type name");
    for (auto* method : find_candidates(resources, "FindObjectsOfTypeAll", 1)) {
        if (method->is_generic || type_full_name(bnm_method_parameter_type(method, 0)) != "System.Type") continue;
        void* args[] = {(void*)Class(type).GetMonoType()};
        if (!args[0]) return luaL_error(L, "managed type unavailable");
        char error[256]{};
        auto* result = (Il2CppObject*)invoke_raw(method, nullptr, args, error, sizeof(error));
        if (!result || error[0]) return luaL_error(L, "FindObjectsOfTypeAll failed: %s", error);
        push_object(L, result);
        return 1;
    }
    return luaL_error(L, "Resources.FindObjectsOfTypeAll(System.Type) unavailable");
}

static int l_scene_find_object(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    Il2CppClass* go = find_class_cached("UnityEngine.GameObject", "");
    if (!go) return luaL_error(L, "UnityEngine.GameObject not found");
    const auto& cand = find_candidates(go, "Find", 1);
    if (cand.empty()) return luaL_error(L, "GameObject.Find not found");
    void* args[1] = {CreateMonoString(name)};
    char err[384];
    void* ret = invoke_raw(cand.front(), nullptr, args, err, sizeof(err));
    if (err[0] != '\0') return luaL_error(L, "%s", err);
    push_object(L, (Il2CppObject*)ret);
    return 1;
}

static int l_scene_index(lua_State* L) {
    const char* key = luaL_checkstring(L, 2);
    lua_pushstring(L, key);
    lua_replace(L, 1);
    lua_settop(L, 1);
    return l_scene_find_object(L);
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
