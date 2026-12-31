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

static Array<Il2CppObject*>* scene_find_by_type(Il2CppClass* object_class, Il2CppObject* type_object, bool include_inactive, char* error, size_t error_size) {
    if (!object_class || !type_object) return nullptr;
    for (int count : {3, 2}) {
        for (auto* method : find_candidates(object_class, "FindObjectsByType", count)) {
            if (!method || !(method->flags & 0x10) || method->is_generic || !method->methodPointer ||
                type_full_name(bnm_method_parameter_type(method, 0)) != "System.Type" ||
                type_full_name(bnm_method_parameter_type(method, 1)) != "UnityEngine.FindObjectsInactive" ||
                (count == 3 && type_full_name(bnm_method_parameter_type(method, 2)) != "UnityEngine.FindObjectsSortMode")) continue;
            int32_t inactive = include_inactive ? 1 : 0;
            int32_t sort_mode = 0;
            void* args[] = {type_object, &inactive, &sort_mode};
            error[0] = 0;
            auto* result = static_cast<Array<Il2CppObject*>*>(invoke_raw(method, nullptr, args, error, error_size));
            if (result) return result;
        }
    }
    return nullptr;
}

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
        const char* second_type;
        int32_t sort_mode;
    };
    static const attempt attempts[] = {
        {"FindObjectsOfType", nullptr, 0},
        {"FindObjectsByType", "UnityEngine.FindObjectsSortMode", 1},
        {"FindObjectsOfType", "System.Boolean", 0}
    };
    for (const auto& a : attempts) {
        const auto& candidates = find_candidates(uo, a.name, a.second_type ? 2 : 1);
        for (auto* method : candidates) {
            if (!(method->flags & 0x10) || method->is_generic || !method->methodPointer ||
                type_full_name(bnm_method_parameter_type(method, 0)) != "System.Type") continue;
            if (a.second_type && type_full_name(bnm_method_parameter_type(method, 1)) != a.second_type) continue;
            int32_t sort_mode = a.sort_mode;
            bool include_inactive = false;
            void* second_arg = a.sort_mode ? static_cast<void*>(&sort_mode) : static_cast<void*>(&include_inactive);
            void* args[] = {type_obj, second_arg};
            auto* result = static_cast<Array<Il2CppObject*>*>(invoke_raw(method, nullptr, args, err, err_size));
            if (!result && !err[0]) snprintf(err, err_size, "FindObjects returned no array");
            return result;
        }
    }
    if (auto* result = scene_find_by_type(uo, type_obj, false, err, err_size)) return result;
    if (!err[0]) snprintf(err, err_size, "No array from FindObjectsOfType or FindObjectsByType");
    return nullptr;
}

struct lua_scene_gc_handle_guard {
    Il2CppGCHandle handle{};

    ~lua_scene_gc_handle_guard() {
        free_handle(handle);
    }
};

struct lua_scene_cache_objects {
    Il2CppGCHandle array_handle{};
    size_t object_count = 0;

    ~lua_scene_cache_objects() {
        free_handle(array_handle);
    }
};

struct lua_scene_cache_entry {
    std::shared_ptr<const lua_scene_cache_objects> objects;
    std::chrono::steady_clock::time_point updated;
};

static std::mutex g_lua_scene_cache_mutex;
static std::unordered_map<Il2CppClass*, lua_scene_cache_entry> g_lua_scene_cache;
static constexpr size_t g_lua_scene_cache_limit = 64;
static constexpr size_t g_lua_scene_object_limit = 65536;
static constexpr std::chrono::milliseconds g_lua_scene_cache_ttl{2000};

static std::shared_ptr<const lua_scene_cache_objects> lua_scene_cache_read(Il2CppClass* klass) {
    std::lock_guard<std::mutex> lock(g_lua_scene_cache_mutex);
    const auto now = std::chrono::steady_clock::now();
    for (auto it = g_lua_scene_cache.begin(); it != g_lua_scene_cache.end();) {
        if (now - it->second.updated >= g_lua_scene_cache_ttl) it = g_lua_scene_cache.erase(it);
        else ++it;
    }
    auto it = g_lua_scene_cache.find(klass);
    return it != g_lua_scene_cache.end() ? it->second.objects : nullptr;
}

static void lua_scene_cache_write(Il2CppClass* klass, std::shared_ptr<const lua_scene_cache_objects> stored) {
    std::lock_guard<std::mutex> lock(g_lua_scene_cache_mutex);
    if (g_lua_scene_cache.size() >= g_lua_scene_cache_limit && g_lua_scene_cache.find(klass) == g_lua_scene_cache.end()) {
        auto oldest = g_lua_scene_cache.begin();
        for (auto it = g_lua_scene_cache.begin(); it != g_lua_scene_cache.end(); ++it)
            if (it->second.updated < oldest->second.updated) oldest = it;
        g_lua_scene_cache.erase(oldest);
    }
    g_lua_scene_cache[klass] = {std::move(stored), std::chrono::steady_clock::now()};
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
    if (!class_metadata_readable(klass)) return luaL_error(L, "scene query class metadata is invalid");
    auto& il2cpp_methods = BNM::Internal::il2cppMethods;
    if (!il2cpp_methods.il2cpp_gchandle_get_target || !il2cpp_methods.il2cpp_gchandle_new ||
        !il2cpp_methods.il2cpp_gchandle_free) return luaL_error(L, "IL2CPP GC handle API is unavailable");
    auto objects = lua_scene_cache_read(klass);
    const bool is_fresh = !objects;
    if (is_fresh) {
        char err[256]{};
        auto* arr = find_objects_array(klass, err, sizeof(err));
        if (!arr) return luaL_error(L, "%s", err);
        auto fresh = std::make_shared<lua_scene_cache_objects>();
        fresh->array_handle = new_handle(reinterpret_cast<Il2CppObject*>(arr));
        if (!fresh->array_handle) return luaL_error(L, "FindObjects array could not be rooted with an IL2CPP GC handle");
        decltype(arr->capacity) capacity{};
        if (!safe_copy_bytes(&arr->capacity, &capacity, sizeof(capacity)))
            return luaL_error(L, "FindObjects returned an unreadable array");
        if (capacity > g_lua_scene_object_limit)
            return luaL_error(L, "FindObjects result exceeds the %d object limit", static_cast<int>(g_lua_scene_object_limit));
        fresh->object_count = static_cast<size_t>(capacity);
        objects = fresh;
    }
    auto* arr = reinterpret_cast<Array<Il2CppObject*>*>(il2cpp_methods.il2cpp_gchandle_get_target(objects->array_handle));
    if (!arr) return luaL_error(L, "FindObjects cached array is unavailable");
    lua_createtable(L, static_cast<int>(objects->object_count), 0);
    int n = 0;
    constexpr size_t chunk_items = 256;
    Il2CppObject* chunk[chunk_items];
    for (size_t offset = 0; offset < objects->object_count; offset += chunk_items) {
        size_t count = std::min(chunk_items, objects->object_count - offset);
        if (!safe_copy_bytes(&arr->m_Items[offset], chunk, count * sizeof(chunk[0])))
            return luaL_error(L, "FindObjects returned an unreadable array buffer");
        for (size_t i = 0; i < count; ++i) {
            if (!chunk[i]) continue;
            push_object(L, chunk[i]);
            if (!lua_isnil(L, -1)) lua_rawseti(L, -2, ++n);
            else lua_pop(L, 1);
        }
    }
    if (is_fresh) lua_scene_cache_write(klass, std::move(objects));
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
        if (!(method->flags & 0x10) || method->is_generic || !method->methodPointer ||
            type_full_name(bnm_method_parameter_type(method, 0)) != "System.Type") continue;
        void* args[] = {(void*)Class(type).GetMonoType()};
        if (!args[0]) return luaL_error(L, "managed type unavailable");
        char error[256]{};
        auto* result = (Il2CppObject*)invoke_raw(method, nullptr, args, error, sizeof(error));
        if (!result || error[0]) return luaL_error(L, "FindObjectsOfTypeAll failed: %s", error[0] ? error : "no array returned");
        push_object(L, result);
        return 1;
    }
    return luaL_error(L, "Resources.FindObjectsOfTypeAll(System.Type) unavailable");
}

static int l_scene_find_object(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    Il2CppClass* go = find_class_cached("UnityEngine.GameObject", "");
    if (!go) return luaL_error(L, "UnityEngine.GameObject not found");
    for (auto* method : find_candidates(go, "Find", 1)) {
        if (!(method->flags & 0x10) || method->is_generic || !method->methodPointer ||
            type_full_name(bnm_method_parameter_type(method, 0)) != "System.String") continue;
        void* args[] = {CreateMonoString(name)};
        if (!args[0]) return luaL_error(L, "could not allocate the GameObject name");
        char err[384]{};
        void* ret = invoke_raw(method, nullptr, args, err, sizeof(err));
        if (err[0]) return luaL_error(L, "%s", err);
        push_object(L, static_cast<Il2CppObject*>(ret));
        return 1;
    }
    return luaL_error(L, "GameObject.Find(System.String) not found");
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
