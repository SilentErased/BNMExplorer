/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                 ./unity_dispatch.cpp
           Select the Unity runtime variant
*/

#include <jni.h>
#include <dlfcn.h>
#include <cstring>
#include <dobby.h>
#include <android/log.h>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <mutex>
#include <string>
#include <sstream>
#include <vector>
#include <thread>
#include <utility>

#include "Include/autodetect/unity_version.hpp"
#include "Include/autodetect/il2cpp_runtime.hpp"
#include "explorer/runtime_info.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "BNMExplorer", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "BNMExplorer", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "BNMExplorer", __VA_ARGS__)

#define bnm_entry(name) extern "C" jint JNICALL bnm_init_##name(JavaVM*, void*);
#include "bnm_entries.inc"
#undef bnm_entry

using init_function = jint (*)(JavaVM*, void*);

namespace {
std::atomic<bool> g_bnm_late_init_detected{false};
std::mutex g_runtime_info_mutex;
std::string g_runtime_unity_version = "Unavailable";
std::string g_runtime_unity_variant = "Unavailable";
}

extern "C" void BNMExplorerMarkLateInit() noexcept {
    g_bnm_late_init_detected.store(true, std::memory_order_release);
}

extern "C" bool BNMExplorerIsLateInit() noexcept {
    return g_bnm_late_init_detected.load(std::memory_order_acquire);
}

namespace {

    std::atomic<bool> initialization_started{false};
    std::atomic<bool> initialization_claimed{false};
    std::atomic<bool> initialization_complete{false};

    struct pending_initialization {
        JavaVM* vm = nullptr;
        init_function initializer = nullptr;
        std::string variant;
        std::string engine_version;
    };

    pending_initialization g_pending;
    void* (*g_original_dlopen_ext)(const char*, int, const void*) = nullptr;

    constexpr auto UNITY_MODULE_WAIT_LIMIT = std::chrono::seconds(30);
    constexpr auto UNITY_MODULE_POLL_INTERVAL = std::chrono::milliseconds(2);

    static bool run_initialization(JavaVM* vm, init_function initializer, std::string variant, std::string engine_version, bool wait_for_module);

    static void* hooked_dlopen_ext(const char* name, int flags, const void* info) {
        void* handle = g_original_dlopen_ext ? g_original_dlopen_ext(name, flags, info) : nullptr;
        if (handle && name && std::strstr(name, "libunity.so") && !initialization_claimed.load()) {
            LOGI("libunity.so was just loaded; blocking this thread until the IL2CPP hook is installed.");
            try {
                run_initialization(g_pending.vm, g_pending.initializer, g_pending.variant, g_pending.engine_version, false);
            } catch (...) {
                LOGE("Synchronous BNM initialization threw an exception.");
                initialization_claimed.store(false);
            }
            LOGI("Releasing the thread that loaded libunity.so.");
        }
        return handle;
    }

    static void install_dlopen_gate() {
        void* target = dlsym(RTLD_DEFAULT, "android_dlopen_ext");
        if (!target) {
            LOGW("android_dlopen_ext was not found; using the polling thread only.");
            return;
        }
        if (DobbyHook(target, (dobby_dummy_func_t)hooked_dlopen_ext, (dobby_dummy_func_t*)&g_original_dlopen_ext) != RT_SUCCESS) {
            g_original_dlopen_ext = nullptr;
            LOGW("Hooking android_dlopen_ext failed; using the polling thread only.");
            return;
        }
        LOGI("android_dlopen_ext hook installed; the thread loading libunity.so will wait for BNM setup.");
    }

    static init_function select_initializer(const unity_autodetect::unity_version& version) {
        using unity_autodetect::variant_name_for_version;
        const std::string variant = variant_name_for_version(version);
#define bnm_entry(name) if (variant == #name) return bnm_init_##name;
#include "bnm_entries.inc"
#undef bnm_entry
        return nullptr;
    }

    static bool run_initialization(JavaVM* vm, init_function initializer, std::string variant, std::string engine_version, bool wait_for_module) {
        bool module_seen = !wait_for_module;
        const auto module_deadline = std::chrono::steady_clock::now() + UNITY_MODULE_WAIT_LIMIT;

        unsigned polls = 0;
        while (wait_for_module && std::chrono::steady_clock::now() < module_deadline) {
            if (il2cpp_autodetect::runtime_module_loaded(polls++ % 50 == 0)) {
                module_seen = true;
                break;
            }
            std::this_thread::sleep_for(UNITY_MODULE_POLL_INTERVAL);
        }

        if (!module_seen) {
            LOGE("Timed out waiting for libil2cpp.so or libunity.so.");
            return false;
        }

        if (initialization_claimed.exchange(true)) return initialization_complete.load(std::memory_order_acquire);
        il2cpp_autodetect::begin_export_lookup();
        JNIEnv* env = nullptr;
        bool attached_here = false;
        jint attach_result = vm ? vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) : JNI_ERR;
        if (attach_result == JNI_EDETACHED) {
            attach_result = vm->AttachCurrentThread(&env, nullptr);
            attached_here = attach_result == JNI_OK;
        }

        if (attach_result != JNI_OK || !env) {
            LOGE("Could not get a JNIEnv for BNM initialization: %d", attach_result);
            initialization_claimed.store(false, std::memory_order_release);
            return false;
        }

        struct jni_thread_detacher {
            JavaVM* vm;
            bool active;
            ~jni_thread_detacher() { if (vm && active) vm->DetachCurrentThread(); }
        } detach_guard{vm, attached_here};
        LOGI("Starting BNM runtime adapter: %s for Unity %s", variant.c_str(), engine_version.c_str());
        const jint init_result = initializer(vm, nullptr);
        if (init_result == JNI_ERR) {
            LOGE("BNM runtime adapter initialization returned JNI_ERR; initialization will be retried.");
            initialization_claimed.store(false, std::memory_order_release);
            return false;
        }
        LOGI("BNM runtime adapter entry completed; this does not yet mean BNM has finished loading.");
        initialization_complete.store(true, std::memory_order_release);
        return true;
    }
}

std::string bnm_explorer_unity_version() {
    std::lock_guard<std::mutex> lock(g_runtime_info_mutex);
    return g_runtime_unity_version;
}

std::string bnm_explorer_unity_variant() {
    std::lock_guard<std::mutex> lock(g_runtime_info_mutex);
    return g_runtime_unity_variant;
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved) {
    if (!vm) return JNI_ERR;
    const char* configured_path = std::getenv("BNM_UNITY_DATA_PATH");
    std::ifstream command_line("/proc/self/cmdline", std::ios::binary);
    std::string package_name;
    if (command_line) std::getline(command_line, package_name, '\0');
    const std::size_t process_suffix = package_name.find(':');
    if (process_suffix != std::string::npos) package_name.resize(process_suffix);

    unity_autodetect::unity_version version;
    if (!unity_autodetect::detect_unity_version(package_name, configured_path ? configured_path : "", version)) {
        LOGE("Unity version was not found. BNM initialization was skipped.");
        return JNI_VERSION_1_6;
    }

    {
        std::lock_guard<std::mutex> lock(g_runtime_info_mutex);
        g_runtime_unity_version = version.engine_version;
        g_runtime_unity_variant = unity_autodetect::variant_name_for_version(version);
    }

    LOGI("Unity engine=%s player=%s header=%s variant=%s source=%s kind=%s",
         version.engine_version.c_str(),
         version.player_version.c_str(),
         unity_autodetect::header_name_for_version(version.bnm_unity_ver).c_str(),
         unity_autodetect::variant_name_for_version(version).c_str(),
         version.source_path.c_str(),
         version.source_kind.c_str());

    if (!version.supported_header) {
        LOGE("Unity version %s has no matching IL2CPP header in this build.", version.engine_version.c_str());
        return JNI_VERSION_1_6;
    }

    const init_function initializer = select_initializer(version);
    if (!initializer) {
        LOGE("Build lacks adapter %s for Unity %s. Select that version or all.", unity_autodetect::variant_name_for_version(version).c_str(), version.engine_version.c_str());
        return JNI_VERSION_1_6;
    }

    if (initialization_started.exchange(true)) {
        LOGW("Deferred BNM initialization was already scheduled; skipping duplicate request.");
        return JNI_VERSION_1_6;
    }

    const std::string variant = unity_autodetect::variant_name_for_version(version);
    const std::string engine_version = version.engine_version;
    LOGI("Deferring BNM initialization until libil2cpp.so or libunity.so is loaded; JNI_OnLoad ran before UnityPlayer native startup.");

    g_pending.vm = vm;
    g_pending.initializer = initializer;
    g_pending.variant = variant;
    g_pending.engine_version = engine_version;
    install_dlopen_gate();

    try {
        std::thread([vm, initializer, variant, engine_version]() noexcept {
            while (!initialization_complete.load(std::memory_order_acquire)) {
                try {
                    if (run_initialization(vm, initializer, variant, engine_version, true)) break;
                } catch (const std::exception& error) {
                    LOGE("Deferred BNM initialization exception: %s", error.what());
                    initialization_claimed.store(false, std::memory_order_release);
                } catch (...) {
                    LOGE("Deferred BNM initialization exception: unknown native exception");
                    initialization_claimed.store(false, std::memory_order_release);
                }
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }).detach();
    } catch (const std::exception& error) {
        LOGE("Failed to start deferred BNM initialization thread: %s", error.what());
        initialization_started.store(false);
        return JNI_VERSION_1_6;
    }

    static_cast<void>(reserved);
    return JNI_VERSION_1_6;
}