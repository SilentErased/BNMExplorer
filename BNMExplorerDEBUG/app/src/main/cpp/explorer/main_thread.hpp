/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                  ./main_thread.hpp
           Run queued work on Unity frames
*/

#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <stdexcept>
#include <thread>
#include <vector>
#include <unistd.h>
#include <sys/syscall.h>
#include <dobby.h>

#include "autodetect/variant_namespace.hpp"
#include "journal.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

struct mt_task {
    std::function<bool()> fn;
    bool urgent;
};

struct il2cpp_thread_scope {
    bool attached;
    il2cpp_thread_scope() : attached(false) {
        if (!BNM::CurrentIl2CppThread()) attached = BNM::AttachIl2Cpp();
        if (!BNM::CurrentIl2CppThread()) {
            if (attached) {
                try { BNM::DetachIl2Cpp(); } catch (...) {}
                attached = false;
            }
            throw std::runtime_error("IL2CPP thread attachment is unavailable");
        }
    }
    ~il2cpp_thread_scope() noexcept {
        if (attached) {
            try { BNM::DetachIl2Cpp(); } catch (...) {}
        }
    }
    il2cpp_thread_scope(const il2cpp_thread_scope&) = delete;
    il2cpp_thread_scope& operator=(const il2cpp_thread_scope&) = delete;
};

static std::mutex g_mt_mtx;
static std::deque<mt_task> g_mt_tasks;
static std::atomic<int> g_mt_pending{0};
static std::atomic<int> g_mt_tid{0};
static std::atomic<bool> g_mt_ready{false};
static std::atomic<void*> g_mt_addresses[4] = {};
static thread_local unsigned int g_mt_pump_depth = 0;
static std::atomic<bool> g_mt_failed{false};
static std::atomic<int64_t> g_mt_last_bg{0};
static std::mutex g_mt_install_mtx;
static std::atomic<int64_t> g_mt_last_install_try{0};
static std::string g_mt_error;
static std::string g_mt_hooked_name;
static std::mutex g_native_hook_registry_mutex;
static std::vector<void*> g_native_hook_targets;

static bool native_hook_target_reserve(void* address) {
    if (!address) return false;
    std::lock_guard<std::mutex> lock(g_native_hook_registry_mutex);
    for (void* target : g_native_hook_targets)
        if (std::max((uintptr_t)target, (uintptr_t)address) - std::min((uintptr_t)target, (uintptr_t)address) < 16) return false;
    g_native_hook_targets.push_back(address);
    return true;
}

static bool native_hook_target_registered(void* address) {
    if (!address) return false;
    std::lock_guard<std::mutex> lock(g_native_hook_registry_mutex);
    for (void* target : g_native_hook_targets)
        if (target == address) return true;
    return false;
}

static void native_hook_target_release(void* address) {
    if (!address) return;
    std::lock_guard<std::mutex> lock(g_native_hook_registry_mutex);
    for (auto it = g_native_hook_targets.begin(); it != g_native_hook_targets.end(); ++it) {
        if (*it == address) {
            g_native_hook_targets.erase(it);
            return;
        }
    }
}

static void mt_capture_main_thread() noexcept {
    int current_thread_id = (int)syscall(SYS_gettid);
    int expected_thread_id = 0;
    g_mt_tid.compare_exchange_strong(expected_thread_id, current_thread_id, std::memory_order_acq_rel);
}

struct mt_pump_scope {
    mt_pump_scope() noexcept { ++g_mt_pump_depth; }
    ~mt_pump_scope() noexcept { if (g_mt_pump_depth) --g_mt_pump_depth; }
};

static int64_t mt_now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

static void mt_run_slice() noexcept {
    static thread_local bool busy = false;
    if (busy) return;
    busy = true;
    mt_pump_scope pump_scope;
    struct busy_reset {
        bool& value;
        ~busy_reset() { value = false; }
    } reset{busy};
    try {
        mt_capture_main_thread();
        int64_t now = mt_now_ms();
        bool bg_allowed = now - g_mt_last_bg.load() >= 10;
        auto start = std::chrono::steady_clock::now();
        size_t guard = 0;
        for (;;) {
            mt_task task;
            {
                std::lock_guard<std::mutex> lk(g_mt_mtx);
                size_t pick = g_mt_tasks.size();
                for (size_t i = 0; i < g_mt_tasks.size(); ++i) {
                    if (g_mt_tasks[i].urgent || bg_allowed) {
                        pick = i;
                        break;
                    }
                }
                if (pick == g_mt_tasks.size()) break;
                task = std::move(g_mt_tasks[pick]);
                g_mt_tasks.erase(g_mt_tasks.begin() + pick);
            }
            bool done = true;
            try {
                done = task.fn();
            } catch (...) {
                done = true;
            }
            if (!task.urgent) g_mt_last_bg.store(mt_now_ms());
            if (done) {
                g_mt_pending.fetch_sub(1);
            } else {
                try {
                    std::lock_guard<std::mutex> lk(g_mt_mtx);
                    g_mt_tasks.push_back(std::move(task));
                } catch (...) {
                    g_mt_pending.fetch_sub(1);
                }
            }
            if (!task.urgent) bg_allowed = false;
            if (++guard > 256) break;
            if (std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count() >= 2000) break;
        }
    } catch (...) {
    }
}
using mt_fn = void* (*)(void*, void*);
static const int mt_hook_slots = 4;
static std::atomic<mt_fn> g_mt_orig[mt_hook_slots] = {};
static std::atomic<bool> g_mt_installing[mt_hook_slots] = {};
static std::atomic<void (*)()> g_mt_slice_extra{nullptr};

static bool mt_hook_method_valid(MethodInfo* method, const char* expected_name, int expected_parameters) noexcept {
    if (!method || !address_plausible((uintptr_t)method) || !is_readable_bytes(method, sizeof(MethodInfo))) return false;
    if (!method->methodPointer || !address_plausible((uintptr_t)method->methodPointer) || method->is_generic) return false;
    if ((int)method->parameters_count != expected_parameters || method->parameters_count > 8) return false;
    return safe_cstring_equals(method->name, expected_name);
}

template<int N>
static mt_fn mt_original_pointer() noexcept {
    mt_fn original = g_mt_orig[N].load(std::memory_order_acquire);
    while (!original && g_mt_installing[N].load(std::memory_order_acquire)) {
        std::this_thread::yield();
        original = g_mt_orig[N].load(std::memory_order_acquire);
    }
    return original;
}

template <int N>
static void* mt_hook(void* a0, void* a1) noexcept {
    mt_capture_main_thread();
    void* result = nullptr;
    try {
        mt_fn original = mt_original_pointer<N>();
        result = original ? original(a0, a1) : nullptr;
    } catch (...) {
        return result;
    }
    try {
        if (g_mt_pending.load(std::memory_order_relaxed) > 0) mt_run_slice();
        auto extra = g_mt_slice_extra.load(std::memory_order_acquire);
        if (extra) extra();
    } catch (...) {
    }
    return result;
}
static const mt_fn g_mt_fns[mt_hook_slots] = {mt_hook<0>, mt_hook<1>, mt_hook<2>, mt_hook<3>};


static bool mt_install() {
    if (g_mt_ready.load()) return true;
    int64_t now = mt_now_ms();
    if (g_mt_failed.load() && now - g_mt_last_install_try.load() < 1500) return false;
    std::lock_guard<std::mutex> lk(g_mt_install_mtx);
    if (g_mt_ready.load()) return true;
    now = mt_now_ms();
    if (g_mt_failed.load() && now - g_mt_last_install_try.load() < 1500) return false;
    g_mt_last_install_try.store(now);
    try {
        il2cpp_thread_scope thread_scope;
        if (!BNM::CurrentIl2CppThread()) {
            g_mt_error = "IL2CPP thread attachment is unavailable";
            g_mt_failed.store(true);
            return false;
        }
        struct cand {
            const char* ns;
            const char* cls;
            const char* method;
            int params;
        };
        static const cand cands[] = {
            {"UnityEngine", "Camera", "FireOnPreCull", 1},
            {"UnityEngine", "Camera", "FireOnPreRender", 1},
            {"UnityEngine", "Canvas", "SendWillRenderCanvases", 0},
            {"UnityEngine", "Camera", "Render", 0},
        };
        int slot = 0;
        for (auto& c : cands) {
            while (slot < mt_hook_slots && g_mt_addresses[slot].load(std::memory_order_acquire)) ++slot;
            if (slot >= mt_hook_slots) break;
            try {
                Class k(c.ns, c.cls);
                if (!k.IsValid()) continue;
                for (auto& m : k.GetMethods(false)) {
                    auto* mi = m.GetInfo();
                    if (!mt_hook_method_valid(mi, c.method, c.params)) continue;
                    void* target = (void*)mi->methodPointer;
                    bool duplicate_target = false;
                    for (int i = 0; i < mt_hook_slots; ++i) {
                        if (g_mt_addresses[i].load(std::memory_order_acquire) == target) {
                            duplicate_target = true;
                            break;
                        }
                    }
                    journal_scope marker("dispatcher", c.method);
                    if (!marker.ok) { g_mt_error = "dispatcher journal blocked, check recovery"; return false; }
                    if (duplicate_target || !native_hook_target_reserve(target)) break;
                    mt_fn original = nullptr;
                    g_mt_installing[slot].store(true, std::memory_order_release);
                    int status = DobbyHook(target, (dobby_dummy_func_t)g_mt_fns[slot], (dobby_dummy_func_t*)&original);
                    if (status == RT_SUCCESS && original) {
                        g_mt_addresses[slot].store(target, std::memory_order_release);
                        g_mt_orig[slot].store(original, std::memory_order_release);
                        g_mt_installing[slot].store(false, std::memory_order_release);
                        g_mt_hooked_name += std::string(c.cls) + "." + c.method + " ";
                        slot++;
                    } else {
                        if (status == RT_SUCCESS) DobbyDestroy(target);
                        native_hook_target_release(target);
                        g_mt_installing[slot].store(false, std::memory_order_release);
                    }
                    break;
                }
            } catch (...) {
            }
        }
        if (slot == 0) {
            g_mt_failed.store(true);
            g_mt_error = "no main thread hook point found; retrying after 1.5 seconds";
            return false;
        }
        g_mt_error.clear();
        g_mt_failed.store(false);
        g_mt_ready.store(true);
        return true;
    } catch (const std::exception& e) {
        g_mt_error = e.what() ? e.what() : "main-thread hook initialization failed";
    } catch (...) {
        g_mt_error = "unknown native exception while installing main-thread hook";
    }
    g_mt_failed.store(true);
    return false;
}

static std::string mt_last_error() {
    std::lock_guard<std::mutex> lk(g_mt_install_mtx);
    return g_mt_error;
}

static bool mt_on_main_thread() {
    int thread_id = g_mt_tid.load(std::memory_order_acquire);
    return thread_id != 0 && thread_id == (int)syscall(SYS_gettid);
}

static bool mt_pumping() {
    return g_mt_pump_depth != 0 && mt_on_main_thread();
}

static bool mt_owns_hook_target(void* address) {
    if (!address) return false;
    for (auto& target : g_mt_addresses)
        if (target.load(std::memory_order_acquire) == address) return true;
    return false;
}

static bool mt_post(std::function<bool()> fn, bool urgent) {
    if (!mt_install()) return false;
    try {
        std::lock_guard<std::mutex> lk(g_mt_mtx);
        g_mt_tasks.push_back({std::move(fn), urgent});
        g_mt_pending.fetch_add(1);
        return true;
    } catch (...) {
        return false;
    }
}
struct mt_string_job {
    std::mutex m;
    std::condition_variable cv;
    bool done = false;
    bool started = false;
    bool cancelled = false;
    std::string result;
    std::string error;
};

static bool mt_call_string(std::function<std::string()> fn, std::string& out, int timeout_ms) {
    if (mt_on_main_thread()) {
        try {
            out = fn();
            return true;
        } catch (const std::exception& error) {
            out = error.what() ? error.what() : "main-thread call failed";
            return false;
        } catch (...) {
            out = "main-thread call failed";
            return false;
        }
    }
    if (!mt_install()) {
        out = mt_last_error();
        return false;
    }
    auto job = std::make_shared<mt_string_job>();
    if (!mt_post([job, fn]() -> bool {
        {
            std::lock_guard<std::mutex> lk(job->m);
            if (job->cancelled) return true;
            job->started = true;
        }
        std::string result;
        std::string error;
        try {
            result = fn();
        } catch (const std::exception& exception) {
            error = exception.what() ? exception.what() : "main-thread call failed";
        } catch (...) {
            error = "main-thread call failed";
        }
        {
            std::lock_guard<std::mutex> lk(job->m);
            job->result = std::move(result);
            job->error = std::move(error);
            job->done = true;
        }
        job->cv.notify_all();
        return true;
    }, true)) {
        out = mt_last_error();
        return false;
    }
    std::unique_lock<std::mutex> lk(job->m);
    if (!job->cv.wait_for(lk, std::chrono::milliseconds(timeout_ms), [&] { return job->done; })) {
        if (!job->started) {
            job->cancelled = true;
            out = "main-thread operation timed out and was cancelled";
        } else {
            out = "main-thread operation timed out after execution started";
        }
        return false;
    }
    if (!job->error.empty()) {
        out = job->error;
        return false;
    }
    out = job->result;
    return true;
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
