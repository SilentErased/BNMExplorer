/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                     ./luabnm.hpp
     Register LuaBNM and manage the shared state
*/

#pragma once
#include <stdexcept>
#include "lua_values.hpp"
#include "lua_objects.hpp"
#include "lua_scene.hpp"
#include "lua_xr.hpp"
#include "lua_runtime.hpp"
#include "reflect.hpp"
#include "lua_hooks.hpp"
#include "lua_reflect.hpp"
#include "lua_modules.hpp"
#include "lua_stdlib.hpp"
#include "lua_audio.hpp"
#include "lua_signal.hpp"
#include "signal_follow.hpp"
#include "scene_tools.hpp"
#include "mods.hpp"
#include "lua_web.hpp"
#include "arm64_decode.hpp"
#include "native_view.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

#include "probe_lua.hpp"
static constexpr const char* luabnm_build_version = "2026-12-18";
static const char* lua_prelude_source = R"lua(
luabnm_build = "2026-12-18"
game_object = find_class("UnityEngine.GameObject")
unity_object = find_class("UnityEngine.Object")
time = find_class("UnityEngine.Time")
shader = find_class("UnityEngine.Shader")
quaternion = find_class("UnityEngine.Quaternion")
mathf = find_class("UnityEngine.Mathf")
physics = find_class("UnityEngine.Physics")
force_mode = { force = 0, impulse = 1, velocity_change = 2, acceleration = 5 }
primitive_type = { sphere = 0, capsule = 1, cylinder = 2, cube = 3, plane = 4, quad = 5 }

local function make_namespace(asm_name, ns_name)
  local ns = {}
  function ns:class(name, addr)
    if addr and addr ~= 0 then
      return wrap(addr)
    end
    local full = ns_name ~= "" and (ns_name .. "." .. name) or name
    return find_class(full, asm_name)
  end
  return ns
end

local shader_candidates = { "Standard", "GorillaTag/UberShader", "Universal Render Pipeline/Lit", "Unlit/Color" }

function find_shader(name)
  if name then return shader.Find(name) end
  for _, candidate in ipairs(shader_candidates) do
    local found = shader.Find(candidate)
    if found then return found end
  end
  return nil
end

function create_primitive(kind, col, shader_name)
  local obj = game_object.CreatePrimitive(kind)
  local rend = obj:get_component("UnityEngine.Renderer")
  if rend then
    local mat = rend.material
    local found = find_shader(shader_name)
    if found then mat.shader = found end
    if col then mat.color = col end
    rend.enabled = true
  end
  return obj
end

function assembly(asm_name)
  local a = {}
  function a:namespace(ns_name)
    return make_namespace(asm_name, ns_name)
  end
  function a:class(name, addr)
    return make_namespace(asm_name, ""):class(name, addr)
  end
  return a
end
)lua";

static int l_luabnm_capabilities(lua_State* L) {
    lua_newtable(L);
    lua_pushstring(L, luabnm_build_version);
    lua_setfield(L, -2, "version");
    lua_pushstring(L, "arm64-il2cpp");
    lua_setfield(L, -2, "runtime");
    lua_newtable(L);
    for (const char* name : {"native.read","native.disasm","native.resolve","luabnm.mod","mod:patch","mod:patch_all","mod:unpatch_all","luabnm.patches","hook_signature","mod:on_load","mod:on_unload",
        "mod:own","mod:unload","mod:on","luabnm.emit","mod:every","mod:after","mod:spawn","handle:cancel","luabnm.wait",
        "luabnm.wait_frames","luabnm.wait_until","mod:prefs","prefs:entry","entry:get","entry:set","entry:on_changed",
        "mod.log.info","mod.log.warn","mod.log.error","mod.log.once","mod:export","luabnm.import","luabnm.list",
        "luabnm.profiler.enable","luabnm.profiler.report","luabnm.load_mods","luabnm.reload","luabnm.unload"}) {
        lua_pushboolean(L,1);
        lua_setfield(L,-2,name);
    }
    lua_setfield(L,-2,"extensions");

    lua_newtable(L);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "reference_parameters");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "generic_reference_parameters");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "byref_raw_addresses");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "typed_value_references");
    lua_pushinteger(L, lua_hook_int_regs - (UNITY_VER > 174 ? 1 : 2));
    lua_setfield(L, -2, "static_integer_argument_registers");
    lua_pushinteger(L, lua_hook_max_params);
    lua_setfield(L, -2, "max_parameters");
    lua_pushinteger(L, lua_hook_int_regs - 2);
    lua_setfield(L, -2, "integer_argument_registers");
    lua_pushinteger(L, lua_hook_fp_regs);
    lua_setfield(L, -2, "float_argument_registers");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "signature_overload_selection");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "same_address_callback_reuse");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "generic_method_body_hooks");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "stack_argument_forwarding");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "general_aggregate_returns");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "value_type_instance_hooks");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "detour_removal_on_unhook");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "slot_reuse_after_unhook");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "unhook_is_soft_disable");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "binary_chunks_disabled");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "timeout_bypass_closed");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "reflection_cursor");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "null_reference_override");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "native_crash_recovery");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "async_task_observation");
    lua_newtable(L);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "System.Threading.CancellationToken");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "System.DateTime");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "System.TimeSpan");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "System.Guid");
    lua_setfield(L, -2, "raw_struct_parameter_types");
    lua_setfield(L, -2, "hooks");

    lua_newtable(L);
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "incremental_class_cursor");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "assembly_path_filter");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "scan_budget_reports_more");
    lua_pushinteger(L, 64);
    lua_setfield(L, -2, "default_class_budget");
    lua_setfield(L, -2, "reflection");

    lua_newtable(L);
    lua_pushboolean(L, g_mt_ready.load(std::memory_order_acquire));
    lua_setfield(L, -2, "main_thread_dispatcher_ready");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "thread_status_query");
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "cross_dispatcher_hook_collision_checks");
    lua_setfield(L, -2, "scheduler");
    return 1;
}

static void register_function(lua_State* L, const char* name, lua_CFunction fn) {
    lua_pushcfunction(L, fn);
    lua_setglobal(L, name);
}

static void register_metatable(lua_State* L, const char* name, const luaL_Reg* entries) {
    luaL_newmetatable(L, name);
    for (const luaL_Reg* e = entries; e->name; e++) {
        lua_pushcfunction(L, e->func);
        lua_setfield(L, -2, e->name);
    }
    lua_pop(L, 1);
}

static void remove_unsafe_globals(lua_State* L) {
    static const char* names[] = {
            "dofile", "loadfile", "module", "require", "package", "io", "os", "debug", "newproxy", "gcinfo"
    };
    for (const char* n : names) {
        lua_pushnil(L);
        lua_setglobal(L, n);
    }
}

static nlohmann::json native_query(std::string query, std::string action, size_t offset);
static int l_native_query(lua_State* L) {
    auto* query = luaL_checkstring(L, 1);
    auto* action = lua_tostring(L, lua_upvalueindex(1));
    l_json_to_lua(L, native_query(query, action, luaL_optinteger(L,2,0)), 0);
    return 1;
}

static nlohmann::json native_edit(const std::string& action, const std::string& address, const std::string& value);
static int l_native_edit(lua_State* L) {
    auto* action = lua_tostring(L, lua_upvalueindex(1));
    auto* address = luaL_optstring(L, 1, "");
    auto* value = luaL_optstring(L, 2, "");
    l_json_to_lua(L, native_edit(action, address, value), 0);
    return 1;
}

static int l_recorded_object(lua_State*);
static void luabnm_openlibs(lua_State* L) {
    luaL_openlibs(L);
    remove_unsafe_globals(L);

    static const luaL_Reg ref_entries[] = {
            {"__len", collection_length},
            {"__index", l_ref_index},
            {"__newindex", l_ref_newindex},
            {"__tostring", l_ref_tostring},
            {"__gc", l_ref_gc},
            {"__eq", l_ref_eq},
            {nullptr, nullptr}
    };
    register_metatable(L, mt_ref, ref_entries);

    static const luaL_Reg method_entries[] = {
            {"__index", l_method_index},
            {"__call", l_method_call},
            {"__tostring", l_method_tostring},
            {"__gc", l_method_gc},
            {nullptr, nullptr}
    };
    register_metatable(L, mt_method, method_entries);

    static const luaL_Reg vec_entries[] = {
            {"__add", l_vec_add},
            {"__sub", l_vec_sub},
            {"__mul", l_vec_mul},
            {"__div", l_vec_div},
            {"__unm", l_vec_unm},
            {"__eq", l_vec_eq},
            {"__tostring", l_vec_tostring},
            {nullptr, nullptr}
    };
    register_metatable(L, mt_vec, vec_entries);

    luaL_getmetatable(L, mt_vec);
    lua_newtable(L);
    lua_pushcfunction(L, l_vec_length);
    lua_setfield(L, -2, "length");
    lua_pushcfunction(L, l_vec_normalized);
    lua_setfield(L, -2, "normalized");
    lua_pushcfunction(L, l_vec_dot);
    lua_setfield(L, -2, "dot");
    lua_pushcfunction(L, l_vec_distance);
    lua_setfield(L, -2, "distance");
    lua_setfield(L, -2, "__index");
    lua_pop(L, 1);

    module_cache_reset(L);
    register_pointer(L);
    register_function(L, "new_struct", l_new_struct);
    register_function(L, "box", l_new_struct);
    register_function(L, "unbox", l_unbox);
    for (auto* name : {"ipairs", "pairs"}) {
        lua_getglobal(L, name);
        lua_pushcclosure(L, collection_pairs, 1);
        lua_setglobal(L, name);
    }
    register_function(L, "require", l_require);
    register_function(L, "pcall", l_safe_pcall);
    register_function(L, "print", l_print);
    register_function(L, "vec2", l_vec2);
    register_function(L, "vec3", l_vec3);
    register_function(L, "vec4", l_vec4);
    register_function(L, "quat", l_quat);
    register_function(L, "color", l_color);
    register_function(L, "find_class", l_find_class);
    register_function(L, "wrap", l_wrap);
    register_function(L, "recorded_object", l_recorded_object);
    register_function(L, "type_name", l_type_name);
    register_function(L, "is_valid", l_is_valid);
    register_function(L, "destroy", l_destroy);
    register_function(L, "find_object", l_scene_find_object);
    register_function(L, "find_objects_of_type", l_scene_find_objects_of_type);
    register_function(L, "get_builtin_resource", l_get_builtin_resource);
    register_function(L, "every", l_every);
    register_function(L, "after", l_after);
    register_function(L, "on_update", l_on_update);
    register_function(L, "cancel", l_cancel);
    register_function(L, "cancel_all", l_cancel_all);
    register_function(L, "get_time", l_get_time);
    register_function(L, "set_tick_hook", l_set_tick_hook);
    register_function(L, "has_tick_hook", l_has_tick_hook);
    register_function(L, "main_thread", l_main_thread);
    register_function(L, "is_main_thread", l_is_main_thread);
    register_function(L, "main_thread_status", l_main_thread_status);
    register_function(L, "luabnm_capabilities", l_luabnm_capabilities);
    register_function(L, "on_game_start", l_on_game_start);
    register_lua_hooks(L);
    register_lua_reflect(L);
    l_register_stdlib(L);
    open_probe(L);
    register_lua_audio(L);
    register_lua_signal(L);
    register_lua_web(L);

    lua_newtable(L);
    lua_pushcfunction(L, l_scene_get_objects);
    lua_setfield(L, -2, "get_objects");
    lua_pushcfunction(L, l_scene_find_object);
    lua_setfield(L, -2, "find_object");
    lua_pushcfunction(L, l_scene_find_objects_of_type);
    lua_setfield(L, -2, "find_objects_of_type");
    lua_pushcfunction(L, l_scene_find_assets);
    lua_setfield(L, -2, "find_objects_of_type_all");
    lua_pushcfunction(L, l_scene_invalidate_cache);
    lua_setfield(L, -2, "invalidate_cache");
    lua_newtable(L);
    lua_pushcfunction(L, l_scene_index);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_setglobal(L, "scene");

    lua_newtable(L);
    for (auto action : {"read", "disasm", "resolve", "xrefs", "pseudo"}) {
        lua_pushstring(L, action);
        lua_pushcclosure(L, l_native_query, 1);
        lua_setfield(L, -2, action);
    }
    for (auto action : {"patch", "restore", "patches", "hook", "pause", "state", "resume", "set", "stop"}) {
        lua_pushstring(L, action);
        lua_pushcclosure(L, l_native_edit, 1);
        lua_setfield(L, -2, action);
    }
    lua_setglobal(L, "native");
    register_xr(L);
    if (luaL_loadbuffer(L, signal_follow_lua, sizeof(signal_follow_lua)-1, "signal_follow") || lua_pcall(L,0,0,0)) lua_error(L);
    if (luaL_loadbuffer(L, scene_tools_lua, sizeof(scene_tools_lua)-1, "scene_tools") || lua_pcall(L,0,1,0)) lua_error(L);
    lua_setfield(L,LUA_REGISTRYINDEX,"bnm.scene.cleanup");
    if (luaL_loadbuffer(L,mods_lua,sizeof(mods_lua)-1,"=mods")) lua_error(L);
    rt_push_error_handler(L);
    lua_pushstring(L,ws_read_package_name().c_str());
    lua_hook_mod_api(L);
    if (lua_pcall(L,3,1,0)) lua_error(L);
    lua_setfield(L,LUA_REGISTRYINDEX,"bnm.mods.cleanup");
}

static int rt_register_luabnm(lua_State* L) {
    luabnm_openlibs(L);
    return 0;
}

static lua_State* rt_ensure_state() {
    if (g_rt.state) return g_rt.state;
    lua_State* L = luaL_newstate();
    if (!L) return nullptr;
    try {
        int err = lua_cpcall(L, rt_register_luabnm, nullptr);
        if (!err) {
            lua_sethook(L, rt_deadline_hook, LUA_MASKCOUNT, 10000);
            g_rt.deadline = rt_now() + exec_timeout_seconds;
            err = luaL_loadbuffer(L, lua_prelude_source, strlen(lua_prelude_source), "=prelude");
            if (!err) err = rt_pcall(L, 0, 0, 0);
            g_rt.deadline = 0.0;
        }
        if (err) {
            const char* msg = lua_tostring(L, -1);
            try { rt_append_output(std::string("LuaInitError: ") + (msg ? msg : "unknown Lua initialization error")); } catch (...) {}
            try { lua_close(L); } catch (...) {}
            g_rt.deadline = 0.0;
            return nullptr;
        }
        g_rt.state = L;
        return L;
    } catch (...) {
        g_rt.deadline = 0.0;
        try { lua_close(L); } catch (...) {}
        throw;
    }
}

struct rt_exec_job {
    std::mutex m;
    std::condition_variable cv;
    bool done = false;
    bool abandoned = false;
    std::string out;
};

static void scene_cleanup(lua_State* L) {
    if (!L || !mt_on_main_thread()) return;
    auto previous = g_rt.deadline;
    g_rt.deadline = rt_now() + 0.25;
    lua_getfield(L,LUA_REGISTRYINDEX,"bnm.mods.cleanup");
    if (lua_isfunction(L,-1)) {
        if (rt_pcall(L,0,0,0)) {
            const char* message=lua_tostring(L,-1);
            rt_append_output(message?message:"Mod cleanup failed");
            lua_pop(L,1);
        }
    } else lua_pop(L,1);
    g_rt.deadline = rt_now() + 0.25;
    lua_getfield(L,LUA_REGISTRYINDEX,"bnm.scene.cleanup");
    if (!lua_isfunction(L,-1)) {
        lua_pop(L,1);
        g_rt.deadline=previous;
        return;
    }
    if (rt_pcall(L,0,0,0)) {
        const char* message=lua_tostring(L,-1);
        rt_append_output(message?message:"Scene cleanup failed");
        lua_pop(L,1);
    }
    g_rt.deadline=previous;
}

static void scene_cleanup_main() {
    uint64_t generation;
    {
        std::lock_guard lock(g_rt.mtx);
        if (!g_rt.state) return;
        generation=g_rt.state_generation.load();
    }
    std::string status;
    if (!mt_call_string([generation](){
        std::unique_lock lock(g_rt.mtx,std::try_to_lock);
        if (!lock.owns_lock() || generation!=g_rt.state_generation.load()) return std::string("busy");
        scene_cleanup(g_rt.state);
        return std::string("ok");
    },status,1500) || status!="ok") rt_append_output("Scene cleanup skipped: Unity main thread unavailable or Lua busy");
}

static std::string execute_lua_chunk_impl(const std::string& code, const std::string& chunk_name, bool restart) {
    std::unique_lock<std::recursive_mutex> runtime_lock(g_rt.mtx);
    lua_State* L = nullptr;
    int base = 0;
    bool stack_saved = false;
    bool output_scope = false;
    double previous_deadline = g_rt.deadline;
    const char* stage = "capture_output";
    std::string error_text;
    {
        std::lock_guard<std::mutex> out_lk(g_rt.out_mtx);
        if (g_rt.exec_depth == 0) g_rt.exec_output.clear();
        g_rt.exec_depth++;
        output_scope = true;
    }
    try {
        stage = "attach_il2cpp";
        il2cpp_thread_scope thread_scope;
        if (!BNM::CurrentIl2CppThread())
            throw std::runtime_error("IL2CPP thread attachment is unavailable");
        stage = "initialize_runtime";
        L = rt_ensure_state();
        if (!L) {
            error_text = "Error: failed to initialize Lua state";
        } else {
            if (restart) {
                stage = "restart_runtime";
                scene_cleanup(L);
                lua_scene_cache_clear();
                web_shutdown();
                signal_clear_input_callbacks(L);
                for (auto& t : g_rt.tasks) t.dead = true;
                lua_hooks_deactivate_all();
                module_cache_reset(L);
            }
            base = lua_gettop(L);
            stack_saved = true;
            stage = "compile_chunk";
            g_rt.deadline = rt_now() + exec_timeout_seconds;
            int err = luaL_loadbuffer(L, code.c_str(), code.size(), chunk_name.c_str());
            if (err) {
                const char* msg = lua_tostring(L, -1);
                error_text = std::string("SyntaxError: ") + (msg ? msg : "unknown");
            } else {
                stage = "execute_chunk";
                rt_push_error_handler(L);
                lua_insert(L, base + 1);
                err = rt_pcall(L, 0, LUA_MULTRET, base + 1);
                if (err) {
                    error_text = "RuntimeError: ";
                    if (lua_isstring(L, -1)) {
                        const char* msg = lua_tostring(L, -1);
                        error_text += msg ? msg : "unknown";
                    } else {
                        error_text += std::string(luaL_typename(L, -1)) + " error object";
                    }
                } else {
                    stage = "format_results";
                    int top = lua_gettop(L);
                    for (int i = base + 2; i <= top; i++) rt_append_output(describe_value(L, i));
                }
            }
        }
    } catch (const std::exception& e) {
        try { error_text = std::string("C++ Exception at ") + stage + ": " + e.what(); }
        catch (...) { error_text = "C++ Exception while formatting a native exception"; }
    } catch (...) {
        error_text = std::string("C++ Exception at ") + stage + ": unknown native exception";
    }
    g_rt.deadline = previous_deadline;
    if (L && stack_saved) {
        try { lua_settop(L, base); } catch (...) { error_text += "\nLua stack cleanup failed"; }
    }
    std::string out;
    if (output_scope) {
        std::lock_guard<std::mutex> out_lk(g_rt.out_mtx);
        if (g_rt.exec_depth > 0) g_rt.exec_depth--;
        out = g_rt.exec_output;
        if (g_rt.exec_depth == 0) g_rt.exec_output.clear();
    }
    if (!error_text.empty()) {
        if (!out.empty()) out += "\n";
        out += error_text;
    }
    return out;
}

static std::string execute_lua_chunk(const std::string& code, const std::string& chunk_name, bool restart, bool prefer_main) {
    if (!prefer_main || mt_on_main_thread())
        return execute_lua_chunk_impl(code, chunk_name, restart);
    if (!mt_install()) return "Error: main-thread execution refused: " + mt_last_error();
    auto job = std::make_shared<rt_exec_job>();
    auto generation = g_rt.stop_generation.load();
    if (!mt_post([job, code, chunk_name, restart, generation]() -> bool {
        std::string out;
        try {
            out = generation == g_rt.stop_generation.load() ? execute_lua_chunk_impl(code, chunk_name, restart) : "Error: cancelled before execution";
        } catch (const std::exception& e) {
            out = std::string("MainThreadLuaException: ") + (e.what() ? e.what() : "unknown");
        } catch (...) {
            out = "MainThreadLuaException: unknown native exception";
        }
        bool abandoned = false;
        {
            std::lock_guard<std::mutex> lk(job->m);
            abandoned = job->abandoned;
            job->out = std::move(out);
            job->done = true;
        }
        if (abandoned) {
            std::lock_guard<std::mutex> out_lk(g_rt.out_mtx);
            g_rt.async_output += (g_rt.async_output.empty() ? "" : "\n") + job->out;
            if (g_rt.async_output.size() > max_async_output)
                g_rt.async_output.erase(0, g_rt.async_output.size() - max_async_output);
        }
        job->cv.notify_all();
        return true;
    }, true)) return "Error: main-thread hook is unavailable: " + mt_last_error();
    std::unique_lock<std::mutex> lk(job->m);
    if (!job->cv.wait_for(lk, std::chrono::seconds(15), [&] { return job->done; })) {
        job->abandoned = true;
        return "chunk queued on the main thread and still running; output will appear in the Output panel";
    }
    return job->out;
}

static std::string execute_lua_bnm(const std::string& code, bool prefer_main = true) {
    return execute_lua_chunk(code, "=lua", false, prefer_main);
}

static std::string execute_lua_workspace(const std::string& rel_path, bool prefer_main = true) {
    std::string clean = ws_sanitize_path(rel_path.empty() ? "main.lua" : rel_path, true);
    if (clean.empty()) return "Error: invalid file path";
    std::string source;
    if (!ws_read_file(clean, source)) return "Error: file not found: " + clean;
    return execute_lua_chunk(source, "=" + clean, true, prefer_main);
}

static void stop_lua_bnm() {
    ++g_rt.stop_generation;
    g_rt.stop_requested.store(true);
    {
        std::lock_guard lock(g_rt.mtx);
        g_rt.stop_requested.store(false);
    }
    scene_cleanup_main();
    std::lock_guard<std::recursive_mutex> lk(g_rt.mtx);
    if (g_rt.state) {
        il2cpp_thread_scope thread_scope;
        if (BNM::CurrentIl2CppThread()) lua_scene_cache_clear();
        web_shutdown();
        signal_clear_input_callbacks(g_rt.state);
        for (auto& t : g_rt.tasks)
            if (t.ref != LUA_NOREF && t.ref != LUA_REFNIL) luaL_unref(g_rt.state, LUA_REGISTRYINDEX, t.ref);
        for (auto& cb : g_rt.deferred)
            if (cb.cb_ref != LUA_NOREF && cb.cb_ref != LUA_REFNIL) luaL_unref(g_rt.state, LUA_REGISTRYINDEX, cb.cb_ref);
        for (int ref : g_rt.async_refs)
            if (ref != LUA_NOREF && ref != LUA_REFNIL) luaL_unref(g_rt.state, LUA_REGISTRYINDEX, ref);
        for (int ref : g_rt.main_refs)
            if (ref != LUA_NOREF && ref != LUA_REFNIL) luaL_unref(g_rt.state, LUA_REGISTRYINDEX, ref);
    }
    g_rt.state_generation.fetch_add(1, std::memory_order_acq_rel);
    g_rt.tasks.clear();
    g_rt.deferred.clear();
    g_rt.async_refs.clear();
    g_rt.main_refs.clear();
    g_rt.main_pending_since = 0.0;
    lua_hooks_deactivate_all();
}

static bool reset_lua_bnm(std::string& error) noexcept {
    try {
        scene_cleanup_main();
        std::lock_guard<std::recursive_mutex> lk(g_rt.mtx);
        il2cpp_thread_scope thread_scope;
        if (!BNM::CurrentIl2CppThread()) {
            error = "IL2CPP thread attachment is unavailable";
            return false;
        }
        lua_scene_cache_clear();
        g_rt.state_generation.fetch_add(1, std::memory_order_acq_rel);
        lua_hooks_deactivate_all();
        g_rt.tasks.clear();
        g_rt.deferred.clear();
        g_rt.async_refs.clear();
        g_rt.main_refs.clear();
        g_rt.main_pending_since = 0.0;
        g_rt.deadline = 0.0;
        g_rt.exec_depth = 0;
        g_rt.exec_output.clear();
        if (g_rt.state) {
            web_shutdown();
            signal_clear_input_callbacks(g_rt.state);
            lua_State* old = g_rt.state;
            g_rt.state = nullptr;
            lua_close(old);
        }
        error.clear();
        return true;
    } catch (const std::exception& e) {
        try { error = e.what() ? e.what() : "native exception while resetting Lua runtime"; } catch (...) {}
    } catch (...) {
        try { error = "unknown native exception while resetting Lua runtime"; } catch (...) {}
    }
    return false;
}

static std::string poll_lua_bnm_output() {
    return rt_take_async_output();
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
