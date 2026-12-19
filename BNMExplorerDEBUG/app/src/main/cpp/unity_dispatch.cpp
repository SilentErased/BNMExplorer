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

extern "C" JNIEXPORT jint JNICALL bnm_init_v171(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v172(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v181(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v182(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v183(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v191(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v193(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v194(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v201(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v202(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v203(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v211_pre24(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v211_24(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v212(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v213(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v221(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v222(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v231(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v232(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v600(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v605(JavaVM*, void*);
extern "C" JNIEXPORT jint JNICALL bnm_init_v606(JavaVM*, void*);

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
        int header_version = 0;
    };

    pending_initialization g_pending;
    void* (*g_original_dlopen_ext)(const char*, int, const void*) = nullptr;

    constexpr auto UNITY_MODULE_WAIT_LIMIT = std::chrono::seconds(30);
    constexpr auto UNITY_MODULE_POLL_INTERVAL = std::chrono::milliseconds(2);
    constexpr auto NAME_MAP_RETRY_LIMIT = std::chrono::milliseconds(3000);
    constexpr auto NAME_MAP_RETRY_INTERVAL = std::chrono::milliseconds(20);

    static bool run_initialization(JavaVM* vm, init_function initializer, std::string variant, std::string engine_version, int unity_header_version, bool wait_for_module);

    static void* hooked_dlopen_ext(const char* name, int flags, const void* info) {
        void* handle = g_original_dlopen_ext ? g_original_dlopen_ext(name, flags, info) : nullptr;
        if (handle && name && std::strstr(name, "libunity.so") && !initialization_claimed.load()) {
            LOGI("libunity.so was just loaded; blocking this thread until the IL2CPP hook is installed.");
            try {
                run_initialization(g_pending.vm, g_pending.initializer, g_pending.variant, g_pending.engine_version, g_pending.header_version, false);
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
        if (variant == "v171") return bnm_init_v171;
        if (variant == "v172") return bnm_init_v172;
        if (variant == "v181") return bnm_init_v181;
        if (variant == "v182") return bnm_init_v182;
        if (variant == "v183") return bnm_init_v183;
        if (variant == "v191") return bnm_init_v191;
        if (variant == "v193") return bnm_init_v193;
        if (variant == "v194") return bnm_init_v194;
        if (variant == "v201") return bnm_init_v201;
        if (variant == "v202") return bnm_init_v202;
        if (variant == "v203") return bnm_init_v203;
        if (variant == "v211_pre24") return bnm_init_v211_pre24;
        if (variant == "v211_24") return bnm_init_v211_24;
        if (variant == "v212") return bnm_init_v212;
        if (variant == "v213") return bnm_init_v213;
        if (variant == "v221") return bnm_init_v221;
        if (variant == "v222") return bnm_init_v222;
        if (variant == "v231") return bnm_init_v231;
        if (variant == "v232") return bnm_init_v232;
        if (variant == "v600") return bnm_init_v600;
        if (variant == "v605") return bnm_init_v605;
        if (variant == "v606") return bnm_init_v606;
        return nullptr;
    }

    static void collect_runtime_name_map_gaps(int unity_header_version, std::vector<std::string>& missing_names) {
        static constexpr const char* expected_names[] = {
                "il2cpp_init",
                "il2cpp_class_from_il2cpp_type",
                "il2cpp_array_new_specific",
                "il2cpp_class_from_type",
                "il2cpp_type_get_class_or_element_class",
                "il2cpp_get_corlib",
                "il2cpp_class_from_name",
                "il2cpp_assembly_get_image",
                "il2cpp_method_get_param_name",
                "il2cpp_array_class_get",
                "il2cpp_type_get_object",
                "il2cpp_object_new",
                "il2cpp_value_box",
                "il2cpp_array_new",
                "il2cpp_field_static_get_value",
                "il2cpp_field_static_set_value",
                "il2cpp_string_new",
                "il2cpp_resolve_icall",
                "il2cpp_runtime_invoke",
                "il2cpp_domain_get",
                "il2cpp_domain_get_assemblies",
                "il2cpp_thread_current",
                "il2cpp_thread_attach",
                "il2cpp_thread_detach",
                "il2cpp_gchandle_new",
                "il2cpp_gchandle_free",
                "il2cpp_gchandle_get_target",
                "il2cpp_gchandle_new_weakref",
                "il2cpp_runtime_class_init",
                "il2cpp_object_get_class",
                "il2cpp_class_get_type",
                "il2cpp_class_get_name",
                "il2cpp_class_get_namespace",
                "il2cpp_class_get_image",
                "il2cpp_class_get_parent",
                "il2cpp_class_is_valuetype",
                "il2cpp_class_is_enum",
                "il2cpp_class_get_method_from_name",
                "il2cpp_class_get_field_from_name",
                "il2cpp_string_new_len",
                "il2cpp_string_new_utf16"
        };

        missing_names.clear();
        for (const char* name : expected_names) {
            std::string runtime_name;
            if (!il2cpp_autodetect::find_runtime_name(name, runtime_name)) missing_names.emplace_back(name);
        }

        if (unity_header_version <= 174) {
            std::string runtime_name;
            if (!il2cpp_autodetect::find_runtime_name("il2cpp_domain_assembly_open", runtime_name)) {
                missing_names.emplace_back("il2cpp_domain_assembly_open");
            }
        }
    }

    static void log_scan_result(const il2cpp_autodetect::runtime_fingerprint& result) {
        for (const std::string& line : result.diagnostics) {
            LOGI("IL2CPP resolver diag: %s", line.c_str());
        }

        if (result.table_resolved) {
            LOGI("IL2CPP name map resolved: module=%s base=%p first_reference=%p delta=%lld stride=0x%zx names=%zu/%zu literals=%zu references=%zu conflicts=%zu",
                 result.module_path.c_str(),
                 reinterpret_cast<void*>(result.module_base),
                 reinterpret_cast<void*>(result.first_reference),
                 static_cast<long long>(result.name_delta),
                 result.stride,
                 result.resolved_names,
                 result.expected_names,
                 result.literal_count,
                 result.reference_count,
                 result.conflict_count);
            std::string mapped_domain_assemblies;
            if (il2cpp_autodetect::find_runtime_name("il2cpp_domain_get_assemblies", mapped_domain_assemblies)) {
                LOGI("IL2CPP export mapping: il2cpp_domain_get_assemblies -> %s", mapped_domain_assemblies.c_str());
            } else {
                LOGW("IL2CPP export mapping does not contain il2cpp_domain_get_assemblies");
            }
            return;
        }

        if (!result.module_found) {
            LOGW("libunity.so was not visible to the runtime module enumerator.");
        } else if (!result.executable_segments_found) {
            LOGW("libunity.so is loaded, but no readable executable mapping was available for scanning.");
        } else if (result.ambiguous) {
            LOGW("IL2CPP name offsets are ambiguous: several deltas have the same score; refusing to guess.");
        } else if (result.references_found) {
            LOGW("IL2CPP string references found, but names did not resolve: literals=%zu references=%zu delta=%lld score=%zu resolved=%zu/%zu.",
                 result.literal_count,
                 result.reference_count,
                 static_cast<long long>(result.name_delta),
                 result.delta_score,
                 result.resolved_names,
                 result.expected_names);
        } else {
            LOGW("libunity.so executable mappings are present, but no code references to 'il2cpp: function' strings were found: literals=%zu.",
                 result.literal_count);
        }
    }

    static bool run_initialization(JavaVM* vm, init_function initializer, std::string variant, std::string engine_version, int unity_header_version, bool wait_for_module) {
        bool module_seen = !wait_for_module;
        const auto module_deadline = std::chrono::steady_clock::now() + UNITY_MODULE_WAIT_LIMIT;

        while (wait_for_module && std::chrono::steady_clock::now() < module_deadline) {
            if (il2cpp_autodetect::is_unity_module_loaded()) {
                module_seen = true;
                break;
            }
            std::this_thread::sleep_for(UNITY_MODULE_POLL_INTERVAL);
        }

        if (!module_seen) {
            LOGE("Timed out waiting for libunity.so; BNM initialization was skipped to avoid loading with unresolved IL2CPP names.");
            return false;
        }

        if (initialization_claimed.exchange(true)) return initialization_complete.load(std::memory_order_acquire);
        LOGI("Scanning libunity.so executable mappings before BNM initialization (wait_for_module=%d).", wait_for_module ? 1 : 0);
        const auto scan_deadline = std::chrono::steady_clock::now() + NAME_MAP_RETRY_LIMIT;
        il2cpp_autodetect::runtime_fingerprint last_result;
        bool map_ready = false;

        do {
            const auto scan_start = std::chrono::steady_clock::now();
            il2cpp_autodetect::runtime_fingerprint current_result;
            const bool resolved = il2cpp_autodetect::detect_il2cpp_runtime(current_result);
            const auto scan_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - scan_start).count();
            LOGI("IL2CPP scan pass completed in %lld ms: module=%d executable=%d references=%d resolved=%d literals=%zu refs=%zu names=%zu/%zu.",
                 static_cast<long long>(scan_elapsed),
                 current_result.module_found ? 1 : 0,
                 current_result.executable_segments_found ? 1 : 0,
                 current_result.references_found ? 1 : 0,
                 current_result.table_resolved ? 1 : 0,
                 current_result.literal_count,
                 current_result.reference_count,
                 current_result.resolved_names,
                 current_result.expected_names);
            last_result = std::move(current_result);
            if (resolved) {
                map_ready = true;
                break;
            }
            if (std::chrono::steady_clock::now() >= scan_deadline) break;
            std::this_thread::sleep_for(NAME_MAP_RETRY_INTERVAL);
        } while (std::chrono::steady_clock::now() < scan_deadline);

        log_scan_result(last_result);
        std::vector<std::string> missing_names;
        collect_runtime_name_map_gaps(unity_header_version, missing_names);
        if (!map_ready) {
            LOGW("No renamed IL2CPP name map was recovered from libunity.so; continuing with exact ELF exports from libil2cpp.so. BNM will still validate required entry points before installing hooks.");
        } else if (!missing_names.empty()) {
            std::ostringstream missing;
            for (std::size_t index = 0; index < missing_names.size(); ++index) {
                if (index) missing << ", ";
                missing << missing_names[index];
            }
            LOGW("Runtime name map does not reference %zu BNM APIs (%s); the method finder will try exact ELF exports from libil2cpp.so before failing.",
                 missing_names.size(), missing.str().c_str());
        }

        LOGI("Installing the BNM MethodFinder with renamed-symbol mapping and exact ELF-export fallbacks.");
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
        LOGE("No compiled BNM runtime adapter for Unity %s.", version.engine_version.c_str());
        return JNI_VERSION_1_6;
    }

    if (initialization_started.exchange(true)) {
        LOGW("Deferred BNM initialization was already scheduled; skipping duplicate request.");
        return JNI_VERSION_1_6;
    }

    const std::string variant = unity_autodetect::variant_name_for_version(version);
    const std::string engine_version = version.engine_version;
    LOGI("Deferring BNM initialization until libunity.so is loaded; JNI_OnLoad ran before UnityPlayer native startup.");

    g_pending.vm = vm;
    g_pending.initializer = initializer;
    g_pending.variant = variant;
    g_pending.engine_version = engine_version;
    g_pending.header_version = version.bnm_unity_ver;
    install_dlopen_gate();

    try {
        std::thread([vm, initializer, variant, engine_version, header_version = version.bnm_unity_ver]() noexcept {
            while (!initialization_complete.load(std::memory_order_acquire)) {
                try {
                    if (run_initialization(vm, initializer, variant, engine_version, header_version, true)) break;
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