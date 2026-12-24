#include "rewind_android_input.hpp"
#include "rewind_input.hpp"
#include "rewind_package.hpp"
#include "rewind_assets.hpp"
#include "runtime_info.hpp"
#include <atomic>
#include <mutex>
#include <thread>

namespace {
enum class auto_state { unavailable, available, preparing, ready, failed };
std::atomic<auto_state> state{auto_state::unavailable};
std::atomic<const char*> reason{"application_context_not_registered"};
std::mutex files_mutex;
rewind_app_files app_files;

bool clear_exception(JNIEnv* env) {
    if (!env->ExceptionCheck()) return true;
    env->ExceptionClear();
    return false;
}

std::string java_string(JNIEnv* env, jstring value) {
    if (!value) return {};
    const char* text=env->GetStringUTFChars(value,nullptr);
    if (!text) return {};
    struct string_guard { JNIEnv* env; jstring value; const char* text; ~string_guard() { env->ReleaseStringUTFChars(value,text); } } guard{env,value,text};
    return std::string(text);
}

struct local_frame {
    JNIEnv* env;
    ~local_frame() { env->PopLocalFrame(nullptr); }
};

}

extern "C" void bnm_rewind_note_application(JNIEnv* env, jobject context, jobject info, jint) noexcept {
    if (!rewind_enabled() || !env || !context || !info ||
        state.load(std::memory_order_acquire)!=auto_state::unavailable) return;
    if (env->PushLocalFrame(64)<0) { clear_exception(env); reason.store("jni_local_frame_failed"); return; }
    local_frame frame{env};
    try {
        reason.store("application_info_unavailable");
        const auto info_class=env->GetObjectClass(info);
        if (!clear_exception(env) || !info_class) return;
        const auto context_class=env->GetObjectClass(context);
        if (!clear_exception(env) || !context_class) return;
        auto string_field=[&](const char* name) {
            auto field=env->GetFieldID(info_class,name,"Ljava/lang/String;");
            if (!clear_exception(env) || !field) return std::string{};
            auto value=static_cast<jstring>(env->GetObjectField(info,field));
            if (!clear_exception(env)) return std::string{};
            auto text=java_string(env,value);
            if (value) env->DeleteLocalRef(value);
            clear_exception(env);
            return text;
        };
        rewind_app_files files;
        reason.store("package_path_unavailable");
        auto base=string_field("sourceDir");
        if (base.empty()) return;
        files.packages.push_back(std::move(base));
        files.native_dir=string_field("nativeLibraryDir");
        reason.store("split_paths_unavailable");
        auto split_field=env->GetFieldID(info_class,"splitSourceDirs","[Ljava/lang/String;");
        if (!clear_exception(env) || !split_field) return;
        auto splits=static_cast<jobjectArray>(env->GetObjectField(info,split_field));
        if (!clear_exception(env)) return;
        if (splits) {
            const jsize count=env->GetArrayLength(splits);
            if (!clear_exception(env) || count>63) return;
            for (jsize i=0; i<count; ++i) {
                auto split=static_cast<jstring>(env->GetObjectArrayElement(splits,i));
                if (!clear_exception(env) || !split) return;
                auto path=java_string(env,split);
                env->DeleteLocalRef(split);
                if (!clear_exception(env) || path.empty()) return;
                files.packages.push_back(std::move(path));
            }
        }
        reason.store("private_cache_unavailable");
        auto get_cache=env->GetMethodID(context_class,"getCacheDir","()Ljava/io/File;");
        if (!clear_exception(env) || !get_cache) return;
        auto cache=env->CallObjectMethod(context,get_cache);
        if (!clear_exception(env) || !cache) return;
        auto cache_class=env->GetObjectClass(cache);
        if (!clear_exception(env) || !cache_class) return;
        auto absolute=env->GetMethodID(cache_class,"getAbsolutePath","()Ljava/lang/String;");
        if (!clear_exception(env) || !absolute) return;
        auto path=static_cast<jstring>(env->CallObjectMethod(cache,absolute));
        if (!clear_exception(env) || !path) return;
        files.cache_dir=java_string(env,path);
        if (!clear_exception(env) || files.cache_dir.empty()) return;
        std::lock_guard<std::mutex> lock(files_mutex);
        if (state.load(std::memory_order_relaxed)!=auto_state::unavailable) return;
        app_files=std::move(files);
        reason.store("package_paths_ready");
        state.store(auto_state::available,std::memory_order_release);
    } catch (...) {
        clear_exception(env);
        reason.store("application_registration_failed");
    }
}

const char* rewind_auto_input_reason() noexcept {
    return reason.load(std::memory_order_acquire);
}

const char* rewind_auto_input_request() noexcept {
    auto expected=auto_state::available;
    if (state.compare_exchange_strong(expected,auto_state::preparing)) {
        reason.store("reading_standard_package_inputs");
        try {
            std::thread([] {
                bool ok=false, version_pending=false;
                try {
                    rewind_app_files files;
                    { std::lock_guard<std::mutex> lock(files_mutex); files=app_files; }
                    const auto version=bnm_explorer_unity_version();
                    if (version.empty() || version=="Unavailable") { version_pending=true; reason.store("unity_version_unavailable"); }
                    else if (!rewind_input_current()) {
                        ok=rewind_register_app_files(files,version);
                        reason.store(ok?"registered":"standard_package_inputs_unavailable");
                    } else { ok=true; reason.store("registered"); }
                } catch (...) { reason.store("package_preparation_failed"); }
                state.store(ok ? auto_state::ready : (version_pending ? auto_state::available : auto_state::failed),std::memory_order_release);
            }).detach();
        } catch (...) {
            reason.store("worker_start_failed");
            state.store(auto_state::failed,std::memory_order_release);
        }
    }
    switch(state.load(std::memory_order_acquire)) {
        case auto_state::available:
        case auto_state::preparing: return "preparing";
        case auto_state::ready: return "ready";
        case auto_state::failed: return "failed";
        default: return "unavailable";
    }
}
