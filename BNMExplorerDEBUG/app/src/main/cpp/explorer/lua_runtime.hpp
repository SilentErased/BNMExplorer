/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                  ./lua_runtime.hpp
         Schedule Lua work and collect output
*/

#pragma once
#include <thread>
#include <algorithm>
#include <mutex>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <vector>
#include <string>
#include <functional>
#include <unordered_set>
#include <cstdio>
#include <exception>
#include <sys/stat.h>
#include <ctime>
#include "lua_objects.hpp"
#include "main_thread.hpp"
#include "workspace.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

struct lua_task {
    int id;
    int ref;
    double next_time;
    double interval;
    bool repeating;
    bool dead;
    bool game_start = false;
    bool paused = false;
    double paused_at = 0.0;
};

struct lua_task_snapshot {
    int id;
    double interval;
    double due_in;
    bool repeating;
    bool paused;
    bool game_start;
};

struct rt_deferred_cb {
    int cb_ref = 0;
    std::function<void(lua_State*)> build;
};

struct lua_runtime_state {
    lua_State* state = nullptr;
    std::recursive_mutex mtx;
    std::mutex out_mtx;
    std::vector<lua_task> tasks;
    std::vector<int> main_refs;
    std::vector<rt_deferred_cb> deferred;
    std::unordered_set<int> async_refs;
    double main_pending_since = 0.0;
    std::string exec_output;
    std::string async_output;
    int next_id = 1;
    int exec_depth = 0;
    std::atomic<bool> stop_requested{false};
    std::atomic<uint64_t> stop_generation{0};
    double deadline = 0.0;
    double last_pump = 0.0;
    bool worker_started = false;
    std::atomic<bool> main_hook_active{false};
    std::atomic<bool> prefer_main{false};
    std::atomic<bool> debug_pcall{false};
    std::atomic<bool> guard_calls{false};
    std::atomic<bool> file_log{true};
    std::atomic<uint64_t> state_generation{1};
};

static lua_runtime_state g_rt;

static int rt_pcall(lua_State* L, int nargs, int nresults, int error_handler) {
    int status = lua_pcall(L, nargs, nresults, error_handler);
    if (L && lua_gettimeout(L)) {
        lua_settimeout(L, 0);
        if (status == 0) {
            lua_pushliteral(L, "script timeout");
            status = LUA_ERRRUN;
        }
    }
    return status;
}
static const size_t max_async_output = 65536;
static const size_t max_exec_output = 262144;
static const double exec_timeout_seconds = 5.0;
static const double callback_timeout_seconds = 1.0;
static const char* rt_log_fallbacks[] = {
        "/sdcard/BNMExplorer/log.txt",
        "/storage/emulated/0/BNMExplorer/log.txt",
        "/data/local/tmp/BNMExplorer/log.txt"
};

static bool g_rt_log_probed = false;
static bool g_rt_log_failed = false;
static std::mutex g_rt_log_mtx;

static double rt_now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

static std::string rt_resolve_log_path() {
    if (!g_rt_log_path.empty()) return g_rt_log_path;
    for (const char* candidate : rt_log_fallbacks) {
        FILE* f = fopen(candidate, "a");
        if (f) {
            fclose(f);
            g_rt_log_path = candidate;
            return g_rt_log_path;
        }
    }
    return "";
}

static void rt_log_file(const std::string& line) {
    if (!g_rt.file_log.load()) return;
    std::lock_guard<std::mutex> lk(g_rt_log_mtx);
    if (g_rt_log_failed) return;
    std::string path = rt_resolve_log_path();
    if (path.empty()) {
        g_rt_log_failed = true;
        return;
    }
    struct stat st;
    if (stat(path.c_str(), &st) == 0 && st.st_size > 2 * 1024 * 1024) remove(path.c_str());
    FILE* f = fopen(path.c_str(), "a");
    if (!f) {
        g_rt_log_failed = true;
        return;
    }
    time_t t = time(nullptr);
    struct tm tmv;
    localtime_r(&t, &tmv);
    fprintf(f, "[%02d-%02d %02d:%02d:%02d] %s\n", tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec, line.c_str());
    fclose(f);
}

static void rt_append_output(const std::string& text) {
    {
        std::lock_guard<std::mutex> lk(g_rt.out_mtx);
        std::string& target = g_rt.exec_depth > 0 ? g_rt.exec_output : g_rt.async_output;
        const size_t limit = g_rt.exec_depth > 0 ? max_exec_output : max_async_output;
        if (text.size() >= limit) {
            target.assign(text,text.size()-limit,limit);
        } else {
            if (target.size()+text.size()+1>limit) {
                size_t skip=std::max(limit/8,target.size()+text.size()+1-limit);
                const auto end=target.find('\n',skip);
                target.erase(0,end==std::string::npos?skip:end+1);
            }
            if (!target.empty()) target+='\n';
            target+=text;
        }
        size_t pos=0;
        while(pos<target.size() && (static_cast<unsigned char>(target[pos])&0xc0)==0x80)++pos;
        if(pos)target.erase(0,pos);
    }
    rt_log_file(text);
}

static std::string rt_take_async_output() {
    std::lock_guard<std::mutex> lk(g_rt.out_mtx);
    std::string out;
    out.swap(g_rt.async_output);
    return out;
}

static std::string describe_value(lua_State* L, int idx) {
    int t = lua_type(L, idx);
    char buf[96];
    switch (t) {
        case LUA_TNIL: return "nil";
        case LUA_TBOOLEAN: return lua_toboolean(L, idx) ? "true" : "false";
        case LUA_TNUMBER:
            snprintf(buf, sizeof(buf), "%.14g", lua_tonumber(L, idx));
            return buf;
        case LUA_TSTRING: return lua_tostring(L, idx);
        default:
            if (luaL_getmetafield(L, idx, "__tostring")) {
                lua_pushvalue(L, idx);
                if (lua_pcall(L, 1, 1, 0) == 0) {
                    const char* s = lua_tostring(L, -1);
                    std::string out = s ? s : "?";
                    lua_pop(L, 1);
                    return out;
                }
                const char* s = lua_tostring(L, -1);
                std::string out = std::string("<__tostring error: ") + (s ? s : "unknown") + ">";
                lua_pop(L, 1);
                return out;
            }
            snprintf(buf, sizeof(buf), "%s: %p", luaL_typename(L, idx), lua_topointer(L, idx));
            return buf;
    }
}

static int l_print(lua_State* L) {
    int n = lua_gettop(L);
    std::string line;
    for (int i = 1; i <= n; i++) {
        if (i > 1) line += "\t";
        line += describe_value(L, i);
    }
    rt_append_output(line);
    return 0;
}

static int rt_traceback(lua_State* L) {
    if (!lua_isstring(L, 1)) return 1;
    const char* raw = lua_tostring(L, 1);
    std::string msg = raw ? raw : "unknown error";
    std::string tb = "\nstack traceback:";
    int level = 1;
    int shown = 0;
    lua_Debug ar;
    while (shown < 16 && lua_getstack(L, level, &ar)) {
        if (lua_getinfo(L, "Sln", &ar) && ar.short_src[0]) {
            char line[192];
            if (ar.currentline > 0)
                snprintf(line, sizeof(line), "\n    %s:%d: in %s", ar.short_src, ar.currentline,
                         ar.name && ar.namewhat[0] ? ar.name : "function");
            else
                snprintf(line, sizeof(line), "\n    %s: in %s", ar.short_src,
                         ar.what[0] == 'm' ? "main chunk" : (ar.name && ar.namewhat[0] ? ar.name : "C function"));
            tb += line;
            shown++;
        }
        level++;
    }
    if (shown == 0) tb += "    (no lua frames)";
    lua_pushfstring(L, "%s%s", msg.c_str(), tb.c_str());
    return 1;
}

static void rt_report_error(lua_State* L, const std::string& prefix) {
    std::string msg;
    if (lua_isstring(L, -1)) {
        const char* s = lua_tostring(L, -1);
        msg = s ? s : "unknown";
    } else {
        msg = std::string(luaL_typename(L, -1)) + " error object";
    }
    rt_append_output(prefix + msg);
}

static void rt_push_error_handler(lua_State* L) {
    lua_pushcfunction(L, rt_traceback);
}

static void rt_ensure_worker();

static int rt_deferred_dispatch(lua_State* L) {
    auto* cb = (rt_deferred_cb*)lua_touserdata(L, lua_upvalueindex(1));
    if (!cb) return luaL_error(L, "invalid deferred callback");
    lua_rawgeti(L, LUA_REGISTRYINDEX, cb->cb_ref);
    if (cb->build) cb->build(L);
    int nargs = lua_gettop(L) - 1;
    lua_call(L, nargs, 0);
    return 0;
}

static bool rt_register_async_ref(int ref, uint64_t generation) noexcept {
    if (ref == LUA_NOREF || ref == LUA_REFNIL) return false;
    try {
        std::lock_guard<std::recursive_mutex> lk(g_rt.mtx);
        if (!g_rt.state || g_rt.state_generation.load(std::memory_order_acquire) != generation) return false;
        return g_rt.async_refs.insert(ref).second;
    } catch (...) {
        return false;
    }
}

static bool rt_queue_deferred(int cb_ref, uint64_t generation, std::function<void(lua_State*)> build) noexcept {
    try {
        std::lock_guard<std::recursive_mutex> lk(g_rt.mtx);
        if (!g_rt.state || g_rt.state_generation.load(std::memory_order_acquire) != generation) return false;
        if (g_rt.async_refs.find(cb_ref) == g_rt.async_refs.end()) return false;
        rt_deferred_cb entry;
        entry.cb_ref = cb_ref;
        entry.build = std::move(build);
        bool inserted = false;
        try {
            g_rt.deferred.push_back(std::move(entry));
            inserted = true;
            rt_ensure_worker();
            g_rt.async_refs.erase(cb_ref);
            return true;
        } catch (...) {
            if (inserted && !g_rt.deferred.empty() && g_rt.deferred.back().cb_ref == cb_ref)
                g_rt.deferred.pop_back();
            return false;
        }
    } catch (...) {
        return false;
    }
}

static void rt_release_registry_ref(int ref, uint64_t generation) noexcept {
    if (ref == LUA_NOREF || ref == LUA_REFNIL) return;
    try {
        std::lock_guard<std::recursive_mutex> lk(g_rt.mtx);
        if (g_rt.state && g_rt.state_generation.load(std::memory_order_acquire) == generation && g_rt.async_refs.erase(ref) != 0)
            luaL_unref(g_rt.state, LUA_REGISTRYINDEX, ref);
    } catch (...) {
    }
}

static void rt_run_deferred(lua_State* L) {
    if (!L) return;
    std::vector<rt_deferred_cb> pending;
    {
        std::unique_lock<std::recursive_mutex> lk(g_rt.mtx, std::try_to_lock);
        if (!lk.owns_lock()) return;
        if (g_rt.deferred.empty()) return;
        pending.swap(g_rt.deferred);
    }
    for (auto& cb : pending) {
        int base = lua_gettop(L);
        double previous_deadline = g_rt.deadline;
        try {
            rt_push_error_handler(L);
            lua_pushlightuserdata(L, &cb);
            lua_pushcclosure(L, rt_deferred_dispatch, 1);
            g_rt.deadline = rt_now() + callback_timeout_seconds;
            if (rt_pcall(L, 0, 0, base + 1))
                rt_report_error(L, "AsyncCallbackError: ");
        } catch (const std::exception& e) {
            try { rt_append_output(std::string("AsyncCallbackError: ") + e.what()); } catch (...) {}
        } catch (...) {
            try { rt_append_output("AsyncCallbackError: unknown native exception"); } catch (...) {}
        }
        g_rt.deadline = previous_deadline;
        try { lua_settop(L, base); } catch (...) {}
        if (cb.cb_ref != LUA_NOREF && cb.cb_ref != LUA_REFNIL)
            luaL_unref(L, LUA_REGISTRYINDEX, cb.cb_ref);
    }
}

static void rt_deadline_hook(lua_State* L, lua_Debug*) {
    if (g_rt.stop_requested.load() || (g_rt.deadline > 0.0 && rt_now() > g_rt.deadline)) {
        lua_settimeout(L, 1);
        luaL_error(L, "script timeout");
    }
}

static lua_task* rt_find_task(int id) {
    for (auto& t : g_rt.tasks)
        if (t.id == id) return &t;
    return nullptr;
}

static std::vector<lua_task_snapshot> rt_list_tasks() {
    std::lock_guard<std::recursive_mutex> lk(g_rt.mtx);
    std::vector<lua_task_snapshot> result;
    const double now = rt_now();
    result.reserve(g_rt.tasks.size());
    for (const auto& task : g_rt.tasks) {
        if (task.dead) continue;
        result.push_back({task.id, task.interval, task.paused ? 0.0 : std::max(0.0, task.next_time - now),
                          task.repeating, task.paused, task.game_start});
    }
    return result;
}

static bool rt_set_task_state(int id, const std::string& action) {
    std::lock_guard<std::recursive_mutex> lk(g_rt.mtx);
    lua_task* task = rt_find_task(id);
    if (!task || task->dead) return false;
    if (action == "pause") {
        if (!task->paused) {
            task->paused = true;
            task->paused_at = rt_now();
        }
        return true;
    }
    if (action == "resume") {
        if (task->paused) {
            task->next_time += std::max(0.0, rt_now() - task->paused_at);
            task->paused = false;
            task->paused_at = 0.0;
        }
        return true;
    }
    if (action == "cancel") {
        task->dead = true;
        return true;
    }
    return false;
}

static bool rt_frame_count_ready() {
    static MethodInfo* mi = nullptr;
    static bool searched = false;
    if (!searched) {
        searched = true;
        Class time_cls("UnityEngine", "Time");
        if (time_cls.IsValid()) {
            const auto& cand = find_candidates(time_cls.GetClass(), "get_frameCount", 0);
            if (!cand.empty() && method_metadata_readable(cand.front()) && cand.front()->methodPointer) mi = cand.front();
        }
    }
    if (!mi) return true;
    char err[128];
    void* ret = invoke_raw(mi, nullptr, nullptr, err, sizeof(err));
    if (!ret || !address_plausible((uintptr_t)ret)) return false;
    int32_t frame_count = 0;
    uintptr_t value_address = (uintptr_t)ret;
    if (value_address > UINTPTR_MAX - sizeof(Il2CppObject)) return false;
    if (!safe_copy_bytes((const void*)(value_address + sizeof(Il2CppObject)), &frame_count, sizeof(frame_count))) return false;
    return frame_count > 0;
}

static bool rt_should_wait_main() {
    return g_rt.prefer_main.load() && !mt_on_main_thread();
}

static void rt_pump_main_locked(lua_State* L) {
    if (!L || !mt_on_main_thread() || g_rt.main_refs.empty()) return;
    std::vector<int> refs;
    refs.swap(g_rt.main_refs);
    g_rt.main_pending_since = 0.0;
    double previous_deadline = g_rt.deadline;
    for (int ref : refs) {
        int base = lua_gettop(L);
        try {
            rt_push_error_handler(L);
            lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
            g_rt.deadline = rt_now() + callback_timeout_seconds;
            if (rt_pcall(L, 0, 0, base + 1))
                rt_report_error(L, "MainThreadError: ");
        } catch (const std::exception& e) {
            try { rt_append_output(std::string("MainThreadNativeException: ") + (e.what() ? e.what() : "unknown")); } catch (...) {}
        } catch (...) {
            try { rt_append_output("MainThreadNativeException: unknown"); } catch (...) {}
        }
        g_rt.deadline = previous_deadline;
        try { lua_settop(L, base); } catch (...) {}
        if (ref != LUA_NOREF && ref != LUA_REFNIL) luaL_unref(L, LUA_REGISTRYINDEX, ref);
    }
}

static lua_task* rt_due_task(size_t index, int id) {
    if (index < g_rt.tasks.size() && g_rt.tasks[index].id == id) return &g_rt.tasks[index];
    return rt_find_task(id);
}

static void rt_run_task(lua_State* L, size_t index, int id) {
    lua_task* t = rt_due_task(index, id);
    if (!L || !t || t->dead || t->paused) return;
    if (t->game_start && !rt_frame_count_ready()) {
        t->next_time = rt_now() + 0.25;
        return;
    }
    int ref = t->ref;
    int base = lua_gettop(L);
    double previous_deadline = g_rt.deadline;
    bool failed = false;
    try {
        rt_push_error_handler(L);
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        g_rt.deadline = rt_now() + callback_timeout_seconds;
        int err = rt_pcall(L, 0, 0, base + 1);
        if (err) {
            char label[64];
            snprintf(label, sizeof(label), "TaskError (task %d): ", id);
            rt_report_error(L, label);
            failed = true;
        }
    } catch (const std::exception& e) {
        failed = true;
        try { rt_append_output(std::string("TaskError (task ") + std::to_string(id) + "): " + e.what()); } catch (...) {}
    } catch (...) {
        failed = true;
        try { rt_append_output(std::string("TaskError (task ") + std::to_string(id) + "): unknown native exception"); } catch (...) {}
    }
    g_rt.deadline = previous_deadline;
    try { lua_settop(L, base); } catch (...) {}
    t = rt_due_task(index, id);
    if (!t) return;
    if (failed || !t->repeating) {
        t->dead = true;
        return;
    }
    t->next_time = rt_now() + t->interval;
}

static void rt_pump_locked() {
    lua_State* L = g_rt.state;
    if (!L) return;
    if (rt_should_wait_main()) return;
    double now = rt_now();
    struct due_task { size_t index; int id; };
    due_task due[128];
    size_t due_count = 0;
    auto& tasks = g_rt.tasks;
    for (size_t i = 0; i < tasks.size() && due_count < 128; ++i) {
        auto& t = tasks[i];
        if (!t.dead && !t.paused && now >= t.next_time) due[due_count++] = {i, t.id};
    }
    for (size_t i = 0; i < due_count; ++i) rt_run_task(L, due[i].index, due[i].id);
    tasks.erase(std::remove_if(tasks.begin(), tasks.end(), [L](const lua_task& task) {
        if (task.dead) luaL_unref(L, LUA_REGISTRYINDEX, task.ref);
        return task.dead;
    }), tasks.end());
}

static void rt_pump_from_main();
static void signal_pump_input(lua_State* L);

static void rt_worker_loop() noexcept {
    std::unique_ptr<il2cpp_thread_scope> owner;
    bool failure_reported = false;
    while (!g_mt_ready.load(std::memory_order_acquire)) {
        try {
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
            if (g_mt_ready.load(std::memory_order_acquire)) break;
            if (!owner) owner = std::make_unique<il2cpp_thread_scope>();
            mt_install();
            if (g_mt_ready.load(std::memory_order_acquire)) break;
            std::unique_lock<std::recursive_mutex> lk(g_rt.mtx, std::try_to_lock);
            if (!lk.owns_lock()) continue;
            rt_pump_locked();
            rt_run_deferred(g_rt.state);
        } catch (const std::exception& e) {
            owner.reset();
            if (!failure_reported) {
                try { rt_append_output(std::string("LuaBNM worker exception: ") + e.what()); } catch (...) {}
                failure_reported = true;
            }
        } catch (...) {
            owner.reset();
            if (!failure_reported) {
                try { rt_append_output("LuaBNM worker exception: unknown native exception"); } catch (...) {}
                failure_reported = true;
            }
        }
    }
}

static void rt_ensure_worker() {
    if (g_rt.worker_started) return;
    g_rt.worker_started = true;
    g_mt_slice_extra = rt_pump_from_main;
    if (g_mt_ready.load(std::memory_order_acquire)) return;
    try {
        std::thread(rt_worker_loop).detach();
    } catch (...) {
        g_rt.worker_started = false;
        throw;
    }
}

static void rt_pump_from_main() {
    mt_pump_scope pump_scope;
    mt_capture_main_thread();
    try {
        std::unique_lock<std::recursive_mutex> lk(g_rt.mtx, std::try_to_lock);
        if (!lk.owns_lock()) return;
        double now = rt_now();
        if (now - g_rt.last_pump < 0.004) return;
        g_rt.last_pump = now;
        rt_pump_locked();
        rt_run_deferred(g_rt.state);
        rt_pump_main_locked(g_rt.state);
        signal_pump_input(g_rt.state);
    } catch (const std::exception& e) {
        try { rt_append_output(std::string("LuaBNM main pump exception: ") + e.what()); } catch (...) {}
    } catch (...) {
        try { rt_append_output("LuaBNM main pump exception: unknown native exception"); } catch (...) {}
    }
}

static std::atomic<void (*)(void*)> g_tick_original{nullptr};
static std::atomic<void*> g_tick_address{nullptr};
static std::atomic<const char*> tick_phase{""};
static thread_local bool inside_tick = false;

static void tick_trampoline(void* self) noexcept {
    try {
        auto original = g_tick_original.load(std::memory_order_acquire);
        if (original) original(self);
    } catch (...) {
    }
    try {
        const bool previous = inside_tick;
        inside_tick = true;
        rt_pump_from_main();
        inside_tick = previous;
    } catch (...) {
    }
}

static int add_task(lua_State* L, double delay, double interval, bool repeating, bool game_start = false) {
    luaL_checktype(L, -1, LUA_TFUNCTION);
    if (g_rt.tasks.size() >= 128) return luaL_error(L, "Lua task limit reached");
    lua_task t;
    t.id = g_rt.next_id++;
    t.ref = luaL_ref(L, LUA_REGISTRYINDEX);
    t.next_time = rt_now() + delay;
    t.interval = interval;
    t.repeating = repeating;
    t.dead = false;
    t.game_start = game_start;
    bool inserted = false;
    try {
        g_rt.tasks.push_back(t);
        inserted = true;
        rt_ensure_worker();
    } catch (...) {
        if (inserted && !g_rt.tasks.empty() && g_rt.tasks.back().id == t.id)
            g_rt.tasks.pop_back();
        if (t.ref != LUA_NOREF && t.ref != LUA_REFNIL)
            luaL_unref(L, LUA_REGISTRYINDEX, t.ref);
        throw;
    }
    lua_pushnumber(L, t.id);
    return 1;
}

static int l_every(lua_State* L) {
    double seconds = luaL_checknumber(L, 1);
    if (!std::isfinite(seconds)) return luaL_argerror(L, 1, "finite delay expected");
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_settop(L, 2);
    lua_remove(L, 1);
    if (seconds < 0) seconds = 0;
    return add_task(L, seconds, seconds, true);
}

static int l_after(lua_State* L) {
    double seconds = luaL_checknumber(L, 1);
    if (!std::isfinite(seconds)) return luaL_argerror(L, 1, "finite delay expected");
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_settop(L, 2);
    lua_remove(L, 1);
    if (seconds < 0) seconds = 0;
    return add_task(L, seconds, 0.0, false);
}

static int l_on_update(lua_State* L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_settop(L, 1);
    return add_task(L, 0.0, 0.0, true);
}

static int l_on_game_start(lua_State* L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_settop(L, 1);
    return add_task(L, 0.1, 0.25, false, true);
}

static int l_is_main_thread(lua_State* L) {
    lua_pushboolean(L, mt_on_main_thread() ? 1 : 0);
    return 1;
}

static int l_main_thread_status(lua_State* L) {
    lua_newtable(L);
    lua_pushboolean(L, g_mt_ready.load(std::memory_order_acquire));
    lua_setfield(L, -2, "ready");
    lua_pushboolean(L, mt_on_main_thread());
    lua_setfield(L, -2, "on_main_thread");
    lua_pushboolean(L, mt_pumping());
    lua_setfield(L, -2, "pumping");
    lua_pushboolean(L, g_rt.main_hook_active.load(std::memory_order_acquire));
    lua_setfield(L, -2, "tick_hook_installed");
    lua_pushstring(L, tick_phase.load());
    lua_setfield(L, -2, "tick_phase");
    lua_pushboolean(L, inside_tick);
    lua_setfield(L, -2, "inside_tick");
    lua_pushinteger(L, g_mt_pending.load(std::memory_order_relaxed));
    lua_setfield(L, -2, "pending");
    lua_pushinteger(L, g_mt_tid.load(std::memory_order_acquire));
    lua_setfield(L, -2, "thread_id");
    {
        std::lock_guard<std::mutex> lock(g_mt_install_mtx);
        lua_pushlstring(L, g_mt_hooked_name.data(), g_mt_hooked_name.size());
        lua_setfield(L, -2, "hooked_methods");
        lua_pushlstring(L, g_mt_error.data(), g_mt_error.size());
        lua_setfield(L, -2, "error");
    }
    return 1;
}

static int l_main_thread(lua_State* L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_settop(L, 1);
    if (!mt_install()) { std::string error = mt_last_error(); return luaL_error(L, "main-thread hook is unavailable: %s", error.c_str()); }
    lua_pushvalue(L, 1);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    bool inserted = false;
    try {
        std::lock_guard<std::recursive_mutex> lk(g_rt.mtx);
        g_rt.main_refs.push_back(ref);
        inserted = true;
        g_rt.main_pending_since = rt_now();
        rt_ensure_worker();
    } catch (...) {
        if (inserted) {
            std::lock_guard<std::recursive_mutex> lk(g_rt.mtx);
            auto it = std::find(g_rt.main_refs.begin(), g_rt.main_refs.end(), ref);
            if (it != g_rt.main_refs.end()) g_rt.main_refs.erase(it);
        }
        luaL_unref(L, LUA_REGISTRYINDEX, ref);
        return luaL_error(L, "unable to queue main-thread callback");
    }
    return 0;
}

static int l_cancel(lua_State* L) {
    int id = (int)luaL_checknumber(L, 1);
    lua_task* t = rt_find_task(id);
    if (t) t->dead = true;
    lua_pushboolean(L, t != nullptr);
    return 1;
}

static int l_cancel_all(lua_State* L) {
    for (auto& t : g_rt.tasks) t.dead = true;
    return 0;
}

static int l_get_time(lua_State* L) {
    lua_pushnumber(L, rt_now());
    return 1;
}

static int l_set_tick_hook(lua_State* L) {
    const char* full_name = luaL_checkstring(L, 1);
    const char* method_name = luaL_checkstring(L, 2);
    const char* asm_name = lua_gettop(L) >= 3 && lua_isstring(L, 3) ? lua_tostring(L, 3) : "";
    if (g_rt.main_hook_active.load()) return luaL_error(L, "tick hook is already installed");
    il2cpp_thread_scope thread_scope;
    if (!BNM::CurrentIl2CppThread()) return luaL_error(L, "IL2CPP thread attachment is unavailable");
    Il2CppClass* k = find_class_cached(full_name, asm_name);
    if (!k) return luaL_error(L, "class '%s' not found", full_name);
    const auto& cand = find_candidates(k, method_name, 0);
    MethodInfo* mi = nullptr;
    for (auto* candidate : cand) {
        if (!method_metadata_readable(candidate) || !candidate->methodPointer || candidate->is_generic || !candidate->return_type) continue;
        if (candidate->flags & 0x10) continue;
        if (kind_from_type(candidate->return_type) != value_kind::nothing) continue;
        if (mi) return luaL_error(L, "method '%s' is ambiguous; use a unique instance method", method_name);
        mi = candidate;
    }
    if (!mi) return luaL_error(L, "instance void method '%s' without arguments not found", method_name);
    if (!MethodBase(mi).IsValid()) return luaL_error(L, "method '%s' is invalid", method_name);
    void (*original)(void*) = (void (*)(void*))mi->methodPointer;
    if (!original) return luaL_error(L, "method '%s' has no original body", method_name);
    if (mt_owns_hook_target((void*)mi->methodPointer)) return luaL_error(L, "tick hook target is already reserved by the main-thread dispatcher");
    if (g_tick_address.load(std::memory_order_acquire) == (void*)mi->methodPointer || native_hook_target_registered((void*)mi->methodPointer)) return luaL_error(L, "tick hook target is already registered by another hook");
    journal_scope marker("tick");
    if (!marker.ok) return luaL_error(L, "tick hook paused, check recovery and workspace storage");
    if (!native_hook_target_reserve((void*)mi->methodPointer)) return luaL_error(L, "tick hook target was registered concurrently by another hook");
    g_tick_original.store(original, std::memory_order_release);
    void (*hook_original)(void*) = nullptr;
    if (!InvokeHook(MethodBase(mi), tick_trampoline, hook_original) || !hook_original) {
        g_tick_original.store(nullptr, std::memory_order_release);
        g_tick_address.store(nullptr, std::memory_order_release);
        native_hook_target_release((void*)mi->methodPointer);
        return luaL_error(L, "failed to hook '%s'", method_name);
    }
    g_tick_original.store(hook_original, std::memory_order_release);
    g_tick_address.store((void*)mi->methodPointer, std::memory_order_release);
    tick_phase.store(!strcmp(method_name,"Update") ? "update" : !strcmp(method_name,"LateUpdate") ? "late_update" :
        !strcmp(method_name,"FixedUpdate") ? "fixed_update" : "");
    g_rt.main_hook_active.store(true, std::memory_order_release);
    lua_pushboolean(L, 1);
    return 1;
}

static int l_has_tick_hook(lua_State* L) {
    lua_pushboolean(L, g_rt.main_hook_active.load());
    return 1;
}

static void* rt_guarded_invoke(MethodInfo* mi, void* inst, void** args, Il2CppException** exc) noexcept {
    if (exc) *exc = nullptr;
    auto invoke = BNM::Internal::il2cppMethods.il2cpp_runtime_invoke;
    if (!mi || !mi->methodPointer || !invoke) {
        if (exc) *exc = rt_invalid_invoke_sentinel;
        snprintf(g_last_native_exception, sizeof(g_last_native_exception), "IL2CPP runtime invocation is unavailable");
        return nullptr;
    }
    try {
        return invoke(mi, inst, args, exc);
    } catch (const std::exception& e) {
        if (exc) *exc = rt_cpp_exception_sentinel;
        snprintf(g_last_native_exception, sizeof(g_last_native_exception), "%s", e.what() ? e.what() : "unknown C++ exception");
    } catch (...) {
        if (exc) *exc = rt_cpp_exception_sentinel;
        snprintf(g_last_native_exception, sizeof(g_last_native_exception), "unknown C++ exception from IL2CPP runtime invocation");
    }
    return nullptr;
}

static int l_safe_pcall(lua_State* L) {
    int base = lua_gettop(L);
    luaL_checktype(L, 1, LUA_TFUNCTION);
    int status;
    if (g_rt.debug_pcall.load()) {
        rt_push_error_handler(L);
        lua_insert(L, 1);
        status = lua_pcall(L, base - 1, LUA_MULTRET, 1);
        if (lua_gettimeout(L)) {
            lua_settop(L, 0);
            lua_pushliteral(L, "script timeout");
            return lua_error(L);
        }
        if (status) {
            lua_pushboolean(L, 0);
            lua_insert(L, 2);
            lua_remove(L, 1);
            rt_report_error(L, "PcallError: ");
            return 2;
        }
        lua_remove(L, 1);
        lua_pushboolean(L, 1);
        lua_insert(L, 1);
        return lua_gettop(L);
    }
    status = lua_pcall(L, base - 1, LUA_MULTRET, 0);
    if (lua_gettimeout(L)) {
        lua_settop(L, 0);
        lua_pushliteral(L, "script timeout");
        return lua_error(L);
    }
    lua_pushboolean(L, status == 0);
    lua_insert(L, 1);
    return lua_gettop(L);
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
