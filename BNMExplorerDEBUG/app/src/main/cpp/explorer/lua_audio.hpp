/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./lua_audio.hpp
             Decode and play audio clips
*/

#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <sys/stat.h>
#include <mutex>
#include <memory>
#include <condition_variable>
#include <chrono>
#include <cmath>
#include <initializer_list>
#include <algorithm>
#include <type_traits>
#include <string>
#include <vector>

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

extern "C" int bnm_audio_decode(const uint8_t* data, size_t size, float** out_pcm, long* out_frames, int* out_channels, int* out_rate, char* err, size_t err_size);
extern "C" void bnm_audio_free_pcm(void* ptr);

template <typename Fn>
static bool audio_run_main(Fn&& fn, std::string& error, int timeout_ms = 10000) {
    using task_type = typename std::decay<Fn>::type;
    std::shared_ptr<task_type> task;
    try {
        task = std::make_shared<task_type>(std::forward<Fn>(fn));
    } catch (const std::exception& e) {
        error = e.what() ? e.what() : "native task allocation failed";
        return false;
    } catch (...) {
        error = "native task allocation failed";
        return false;
    }
    if (mt_on_main_thread()) {
        try {
            (*task)();
            return true;
        } catch (const std::exception& e) {
            error = e.what() ? e.what() : "native error";
            return false;
        } catch (...) {
            error = "native error";
            return false;
        }
    }
    if (!mt_install()) {
        error = mt_last_error();
        if (error.empty()) error = "main-thread hook is unavailable";
        return false;
    }
    struct audio_job {
        std::mutex m;
        std::condition_variable cv;
        bool started = false;
        bool done = false;
        bool cancelled = false;
        std::string error;
    };
    std::shared_ptr<audio_job> job;
    try {
        job = std::make_shared<audio_job>();
    } catch (...) {
        error = "main-thread task allocation failed";
        return false;
    }
    bool queued = false;
    try {
        queued = mt_post([task, job]() -> bool {
            {
                std::lock_guard<std::mutex> lk(job->m);
                if (job->cancelled) {
                    job->done = true;
                    job->cv.notify_all();
                    return true;
                }
                job->started = true;
            }
            std::string task_error;
            try {
                (*task)();
            } catch (const std::exception& e) {
                task_error = e.what() ? e.what() : "native error";
            } catch (...) {
                task_error = "native error";
            }
            {
                std::lock_guard<std::mutex> lk(job->m);
                job->error = std::move(task_error);
                job->done = true;
            }
            job->cv.notify_all();
            return true;
        }, true);
    } catch (...) {
        queued = false;
    }
    if (!queued) {
        error = "main-thread task queue is unavailable";
        return false;
    }
    std::unique_lock<std::mutex> lk(job->m);
    if (!job->cv.wait_for(lk, std::chrono::milliseconds(timeout_ms), [&] { return job->done; })) {
        if (!job->started) {
            job->cancelled = true;
            error = "timed out waiting for the main thread (is the game running?)";
            return false;
        }
        job->cv.wait(lk, [&] { return job->done; });
    }
    error = job->error;
    return error.empty();
}
static void* audio_call_raw(MethodInfo* mi, void* inst, void** args, char* err, size_t err_size) {
    return invoke_raw(mi, inst, args, err, err_size);
}
static MethodInfo* audio_method(Il2CppClass* klass, const char* name, bool is_static, const char* return_type,
                                std::initializer_list<const char*> parameters) {
    for (auto* candidate : find_candidates(klass, name, (int)parameters.size())) {
        if (!method_metadata_readable(candidate) || !address_plausible((uintptr_t)candidate->methodPointer) ||
            (candidate->is_generic && !candidate->is_inflated) ||
            ((candidate->flags & 0x10) != 0) != is_static ||
            type_full_name(candidate->return_type) != return_type) continue;
        size_t index = 0;
        bool matches = true;
        for (const char* parameter : parameters) {
            if (type_full_name(bnm_method_parameter_type(candidate, (uint32_t)index++)) != parameter) {
                matches = false;
                break;
            }
        }
        if (matches) return candidate;
    }
    return nullptr;
}

static bool audio_init_game_object(Il2CppObject* target, Il2CppClass* expected, char* err, size_t err_size) {
    auto* ctor = audio_method(expected, ".ctor", false, "System.Void", {"System.String"});
    Il2CppClass* actual = nullptr;
    if (!ctor || bnm_method_class(ctor) != expected || !safe_copy_bytes(target, &actual, sizeof(actual)) || actual != expected) {
        snprintf(err, err_size, "GameObject(string) constructor or managed wrapper is invalid");
        return false;
    }
    if (!invoke_main_thread_allowed(ctor, err, err_size)) return false;
    auto* name = CreateMonoString("LuaBNM_Audio");
    if (!name) {
        snprintf(err, err_size, "GameObject name allocation failed");
        return false;
    }
    void* args[] = {(void*)name};
    Il2CppException* exception = nullptr;
    rt_guarded_invoke(ctor, target, args, &exception);
    if (exception == rt_cpp_exception_sentinel || exception == rt_invalid_invoke_sentinel) {
        snprintf(err, err_size, "GameObject constructor invocation failed");
        return false;
    }
    if (exception) {
        format_exception(exception, err, err_size);
        return false;
    }
    if (!unity_object_alive(target)) {
        snprintf(err, err_size, "GameObject constructor did not initialize a Unity object");
        return false;
    }
    return true;
}

static bool audio_set_source_property(Il2CppObject* target, const char* setter, const char* type,
                                      void* value, char* err, size_t err_size) {
    auto* klass = find_class_cached("UnityEngine.AudioSource", "");
    auto* method = audio_method(klass, setter, false, "System.Void", {type});
    if (!method) {
        snprintf(err, err_size, "AudioSource.%s is unavailable", setter);
        return false;
    }
    void* args[] = {value};
    audio_call_raw(method, target, args, err, err_size);
    return err[0] == '\0';
}

static bool audio_pcm_mapping_writable(const void* ptr, size_t size) {
    if (!ptr || !size) return false;
    uintptr_t cursor = reinterpret_cast<uintptr_t>(ptr) & 0x00ffffffffffffffULL;
    if (!address_plausible(cursor) || cursor > UINTPTR_MAX - size) return false;
    const uintptr_t end = cursor + size;
    auto* maps = fopen("/proc/self/maps", "r");
    if (!maps) return false;
    char line[512];
    while (cursor < end && fgets(line, sizeof(line), maps)) {
        unsigned long long first = 0, last = 0;
        char permissions[5] = {};
        if (sscanf(line, "%llx-%llx %4s", &first, &last, permissions) != 3 || last <= cursor) continue;
        if (first > cursor || permissions[0] != 'r' || permissions[1] != 'w') break;
        cursor = std::min(end, (uintptr_t)last);
    }
    fclose(maps);
    return cursor == end;
}

static uintptr_t audio_object_address(lua_State* state, int index) {
    auto* reference = (lua_ref*)test_udata(state, index, mt_ref);
    return reference && ref_is_valid(reference) ? reference->inst : 0;
}

static Il2CppObject* audio_create_clip(const char* name, long frames, int channels, int rate, char* err, size_t err_size) {
    Il2CppClass* clip_klass = find_class_cached("UnityEngine.AudioClip", "");
    if (!class_metadata_readable(clip_klass)) {
        snprintf(err, err_size, "UnityEngine.AudioClip not found or metadata is invalid");
        return nullptr;
    }
    if (!name || frames <= 0 || frames > INT32_MAX || channels <= 0 || channels > 32 || rate <= 0 || rate > 768000) {
        snprintf(err, err_size, "AudioClip.Create arguments are outside supported limits");
        return nullptr;
    }
    auto* mi = audio_method(clip_klass, "Create", true, "UnityEngine.AudioClip",
                            {"System.String", "System.Int32", "System.Int32", "System.Int32", "System.Boolean"});
    if (!mi) {
        snprintf(err, err_size, "AudioClip.Create(string, int, int, int, bool) not found");
        return nullptr;
    }
    auto* str = CreateMonoString(name);
    if (!str) {
        snprintf(err, err_size, "AudioClip name allocation failed");
        return nullptr;
    }
    int32_t f = (int32_t)frames;
    int32_t c = (int32_t)channels;
    int32_t r = (int32_t)rate;
    uint8_t stream[1] = {0};
    void* args[5] = {str, &f, &c, &r, stream};
    auto* ret = (Il2CppObject*)audio_call_raw(mi, nullptr, args, err, err_size);
    if (!managed_argument_fits(ret, clip_klass)) {
        if (!err[0]) snprintf(err, err_size, "AudioClip.Create did not return a valid clip");
        return nullptr;
    }
    return ret;
}

static bool audio_fill_clip(Il2CppObject* clip, const float* pcm, long count, long offset, char* err, size_t err_size) {
    if (!clip || !unity_object_alive(clip) || !is_unity_object_class(clip->klass) || !pcm || count <= 0 || offset < 0 || offset > INT32_MAX ||
        (uint64_t)count > (uint64_t)SIZE_MAX / sizeof(float)) {
        snprintf(err, err_size, "AudioClip or PCM buffer is invalid");
        return false;
    }
    auto& m = BNM::Internal::il2cppMethods;
    Il2CppClass* single = find_class_cached("System.Single", "");
    if (!single || !m.il2cpp_array_new) {
        snprintf(err, err_size, "cannot allocate a float array");
        return false;
    }
    auto* arr = (Il2CppObject*)m.il2cpp_array_new(single, (il2cpp_array_size_t)count);
    static_assert(offsetof(Il2CppArray, max_length) == 3 * sizeof(void*));
    static_assert(offsetof(Il2CppArraySize, vector) == 4 * sizeof(void*));
    Il2CppClass* array_class = nullptr;
    il2cpp_array_size_t capacity = 0;
    uintptr_t base = (uintptr_t)arr;
    if (!arr || base > UINTPTR_MAX - offsetof(Il2CppArraySize, vector) ||
        !safe_copy_bytes(arr, &array_class, sizeof(array_class)) || !class_metadata_readable(array_class) ||
        array_class->element_class != single || array_class->rank != 1 || array_class->element_size != sizeof(float) ||
        !safe_copy_bytes((const void*)(base + offsetof(Il2CppArray, max_length)), &capacity, sizeof(capacity)) ||
        capacity != (il2cpp_array_size_t)count) {
        snprintf(err, err_size, "float array allocation or layout is invalid");
        return false;
    }
    auto* array_data = (void*)(base + offsetof(Il2CppArraySize, vector));
    size_t pcm_bytes = (size_t)count * sizeof(float);
    if (!audio_pcm_mapping_writable(array_data, pcm_bytes)) {
        snprintf(err, err_size, "float array data is not writable");
        return false;
    }
    memcpy(array_data, pcm, pcm_bytes);
    auto* mi = audio_method(clip->klass, "SetData", false, "System.Boolean", {"System.Single[]", "System.Int32"});
    if (!mi) {
        snprintf(err, err_size, "AudioClip.SetData not found");
        return false;
    }
    int32_t sample_offset = (int32_t)offset;
    void* args[2] = {arr, &sample_offset};
    void* ret = audio_call_raw(mi, clip, args, err, err_size);
    if (!ret || !is_readable_bytes(ret, sizeof(Il2CppObject) + sizeof(uint8_t))) return false;
    uint8_t ok_value = 0;
    if (!safe_copy_bytes((const uint8_t*)ret + sizeof(Il2CppObject), &ok_value, sizeof(ok_value))) return false;
    bool ok = ok_value != 0;
    if (!ok) snprintf(err, err_size, "SetData returned false");
    return ok;
}

static bool audio_set_instance_value(Il2CppObject* target, const char* name, const void* value, size_t size, char* err, size_t err_size, bool reference = false) {
    if (!target || !unity_object_alive(target) || !name || !value) {
        snprintf(err, err_size, "audio target or value is invalid");
        return false;
    }
    member_info mem = find_member(target->klass, name);
    if (mem.setter && method_metadata_readable(mem.setter) && mem.setter->methodPointer) {
        void* arg = const_cast<void*>(value);
        if (reference) memcpy(&arg, value, sizeof(arg));
        void* args[1] = {arg};
        char inner[192];
        audio_call_raw(mem.setter, target, args, inner, sizeof(inner));
        if (inner[0]) {
            snprintf(err, err_size, "%s", inner);
            return false;
        }
        return true;
    }
    if (mem.field && field_metadata_readable(mem.field) && mem.field->offset >= 0 &&
        (size_t)mem.field->offset <= (size_t)target->klass->instance_size &&
        size <= (size_t)target->klass->instance_size - (size_t)mem.field->offset) {
        memcpy((uint8_t*)target + mem.field->offset, value, size);
        return true;
    }
    snprintf(err, err_size, "member '%s' not found", name);
    return false;
}

static Il2CppObject* audio_make_source(Il2CppObject* clip, float volume, bool loop, float spatial, Il2CppObject* parent_go, Il2CppObject** out_go, char* err, size_t err_size) {
    *out_go = nullptr;
    Il2CppClass* go_klass = find_class_cached("UnityEngine.GameObject", "");
    Il2CppClass* src_klass = find_class_cached("UnityEngine.AudioSource", "");
    if (!class_metadata_readable(go_klass) || !class_metadata_readable(src_klass)) {
        snprintf(err, err_size, "GameObject or AudioSource not found or metadata is invalid");
        return nullptr;
    }
    if (!managed_argument_fits(clip, find_class_cached("UnityEngine.AudioClip", "")) || (parent_go && !managed_argument_fits(parent_go, go_klass))) {
        snprintf(err, err_size, "audio clip or parent GameObject is invalid");
        return nullptr;
    }
    auto& m = BNM::Internal::il2cppMethods;
    if (!m.il2cpp_object_new) {
        snprintf(err, err_size, "il2cpp_object_new is unavailable");
        return nullptr;
    }
    Il2CppObject* go = m.il2cpp_object_new(go_klass);
    if (!go) {
        snprintf(err, err_size, "GameObject allocation failed");
        return nullptr;
    }
    *out_go = go;
    if (!audio_init_game_object(go, go_klass, err, err_size)) return nullptr;
    Il2CppObject* src = nullptr;
    {
        auto mono_type = Class(src_klass).GetMonoType();
        if (!mono_type) {
            snprintf(err, err_size, "AudioSource MonoType unavailable");
            return nullptr;
        }
        auto* mi = audio_method(go_klass, "AddComponent", false, "UnityEngine.Component", {"System.Type"});
        if (!mi) {
            snprintf(err, err_size, "GameObject.AddComponent(System.Type) not found");
            return nullptr;
        }
        void* args[1] = {(void*)mono_type};
        src = (Il2CppObject*)audio_call_raw(mi, go, args, err, err_size);
        if (!managed_argument_fits(src, src_klass)) {
            if (!err[0]) snprintf(err, err_size, "AddComponent did not return a valid AudioSource");
            return nullptr;
        }
    }
    uint8_t loop_value = loop ? 1 : 0;
    if (!audio_set_source_property(src, "set_clip", "UnityEngine.AudioClip", clip, err, err_size) ||
        !audio_set_source_property(src, "set_volume", "System.Single", &volume, err, err_size) ||
        !audio_set_source_property(src, "set_loop", "System.Boolean", &loop_value, err, err_size) ||
        !audio_set_source_property(src, "set_spatialBlend", "System.Single", &spatial, err, err_size)) return nullptr;
    if (parent_go) {
        auto* get_transform = audio_method(go_klass, "get_transform", false, "UnityEngine.Transform", {});
        auto* transform_klass = find_class_cached("UnityEngine.Transform", "");
        auto* set_parent = audio_method(transform_klass, "SetParent", false, "System.Void",
                                        {"UnityEngine.Transform", "System.Boolean"});
        if (!get_transform || !set_parent) {
            snprintf(err, err_size, "GameObject transform or Transform.SetParent is unavailable");
            return nullptr;
        }
        auto* parent_transform = (Il2CppObject*)audio_call_raw(get_transform, parent_go, nullptr, err, err_size);
        if (!managed_argument_fits(parent_transform, transform_klass)) {
            if (!err[0]) snprintf(err, err_size, "parent GameObject did not return a valid transform");
            return nullptr;
        }
        auto* self_transform = (Il2CppObject*)audio_call_raw(get_transform, go, nullptr, err, err_size);
        if (!managed_argument_fits(self_transform, transform_klass)) {
            if (!err[0]) snprintf(err, err_size, "audio GameObject did not return a valid transform");
            return nullptr;
        }
        uint8_t stay_world = 0;
        void* args[] = {parent_transform, &stay_world};
        audio_call_raw(set_parent, self_transform, args, err, err_size);
        if (err[0]) return nullptr;
    }
    auto* play = audio_method(src_klass, "Play", false, "System.Void", {});
    if (!play) {
        snprintf(err, err_size, "AudioSource.Play() unavailable");
        return nullptr;
    }
    audio_call_raw(play, src, nullptr, err, err_size);
    if (err[0]) return nullptr;
    return src;
}

static void audio_destroy_source(Il2CppObject* src, Il2CppObject* go, char* err, size_t err_size) {
    if (src) {
        auto* source_class = find_class_cached("UnityEngine.AudioSource", "");
        if (!managed_argument_fits(src, source_class)) {
            snprintf(err, err_size, "audio handle source is destroyed or invalid");
        } else {
            auto* stop = audio_method(source_class, "Stop", false, "System.Void", {});
            if (stop) audio_call_raw(stop, src, nullptr, err, err_size);
            else snprintf(err, err_size, "AudioSource.Stop() unavailable");
        }
    }
    if (!go) return;
    auto* object_class = find_class_cached("UnityEngine.Object", "");
    if (!managed_argument_fits(go, object_class)) {
        if (!err[0]) snprintf(err, err_size, "audio handle object is destroyed or invalid");
        return;
    }
    auto* destroy = audio_method(object_class, "Destroy", true, "System.Void", {"UnityEngine.Object"});
    if (!destroy) {
        if (!err[0]) snprintf(err, err_size, "Object.Destroy(Object) unavailable");
        return;
    }
    void* args[] = {(void*)go};
    char cleanup_error[192] = {};
    audio_call_raw(destroy, nullptr, args, cleanup_error, sizeof(cleanup_error));
    if (cleanup_error[0] && !err[0]) snprintf(err, err_size, "%s", cleanup_error);
}

static bool audio_route_mic(Il2CppObject* clip, bool loop, bool restore, char* err, size_t err_size) {
    if (!restore && (!clip || !unity_object_alive(clip))) {
        snprintf(err, err_size, "audio clip is invalid");
        return false;
    }
    Il2CppClass* tagger = find_class_cached("GorillaTagger", "");
    if (!tagger) {
        snprintf(err, err_size, "GorillaTagger not found in this game");
        return false;
    }
    Il2CppObject* instance = nullptr;
    const auto& instance_get = find_candidates(tagger, "get_Instance", 0);
    if (!instance_get.empty()) {
        instance = (Il2CppObject*)audio_call_raw(instance_get.front(), nullptr, nullptr, err, err_size);
        err[0] = '\0';
    }
    if (!instance || !address_plausible((uintptr_t)instance)) {
        member_info inst_m = find_member(tagger, "Instance");
        if (inst_m.field && field_metadata_readable(inst_m.field)) {
            auto& m = BNM::Internal::il2cppMethods;
            if (!m.il2cpp_field_static_get_value) {
                snprintf(err, err_size, "static Instance field access is unavailable");
                return false;
            }
            uint8_t slot[16];
            memset(slot, 0, sizeof(slot));
            if (m.il2cpp_runtime_class_init && inst_m.field->parent) m.il2cpp_runtime_class_init(inst_m.field->parent);
            m.il2cpp_field_static_get_value(inst_m.field, slot);
            memcpy(&instance, slot, sizeof(instance));
        }
    }
    if (!instance || !unity_object_alive(instance)) {
        snprintf(err, err_size, "GorillaTagger.Instance is not available");
        return false;
    }
    if (!class_metadata_readable(instance->klass)) {
        snprintf(err, err_size, "GorillaTagger.Instance metadata is invalid");
        return false;
    }
    Il2CppObject* recorder = nullptr;
    member_info rec_m = find_member(instance->klass, "myRecorder");
    if (rec_m.getter && rec_m.getter->methodPointer) {
        recorder = (Il2CppObject*)audio_call_raw(rec_m.getter, instance, nullptr, err, err_size);
        err[0] = '\0';
    } else if (rec_m.field && field_metadata_readable(rec_m.field) && rec_m.field->offset >= 0 &&
               (size_t)rec_m.field->offset <= (size_t)instance->klass->instance_size &&
               sizeof(recorder) <= (size_t)instance->klass->instance_size - (size_t)rec_m.field->offset) {
        memcpy(&recorder, (uint8_t*)instance + rec_m.field->offset, sizeof(recorder));
    }
    if (!recorder || !unity_object_alive(recorder)) {
        snprintf(err, err_size, "GorillaTagger.myRecorder is not available");
        return false;
    }
    if (!class_metadata_readable(recorder->klass)) {
        snprintf(err, err_size, "GorillaTagger.myRecorder metadata is invalid");
        return false;
    }
    if (restore) {
        int32_t type_player = 0;
        void* null_clip = nullptr;
        uint8_t loop_off = 0;
        if (!audio_set_instance_value(recorder, "SourceType", &type_player, 4, err, err_size)) return false;
        if (!audio_set_instance_value(recorder, "AudioClip", &null_clip, sizeof(void*), err, err_size, true)) return false;
        if (!audio_set_instance_value(recorder, "LoopAudioClip", &loop_off, 1, err, err_size)) return false;
    } else {
        int32_t type_mic = 1;
        uint8_t loop_on = loop ? 1 : 0;
        if (!audio_set_instance_value(recorder, "SourceType", &type_mic, 4, err, err_size)) return false;
        if (!audio_set_instance_value(recorder, "AudioClip", &clip, sizeof(void*), err, err_size, true)) return false;
        if (!audio_set_instance_value(recorder, "LoopAudioClip", &loop_on, 1, err, err_size)) return false;
    }
    MethodInfo* restart = nullptr;
    for (auto* cand : find_candidates(recorder->klass, "RestartRecording", 1)) {
        if (cand->methodPointer) {
            restart = cand;
            break;
        }
    }
    if (!restart) {
        snprintf(err, err_size, "RestartRecording(bool) not found on the recorder");
        return false;
    }
    uint8_t flag = 1;
    void* args[1] = {&flag};
    audio_call_raw(restart, recorder, args, err, err_size);
    return err[0] == '\0';
}

static int l_audio_read_source(lua_State* L, std::string& bytes) {
    size_t size = 0;
    const char* data = luaL_checklstring(L, 1, &size);
    std::string clean = size<=240 && !memchr(data,0,size) ? ws_sanitize_path(std::string(data,size), false) : std::string{};
    if (!clean.empty()) {
        std::string full = ws_workspace_dir() + "/" + clean;
        struct stat st;
        if (stat(full.c_str(), &st) == 0 && S_ISREG(st.st_mode)) {
            if (!ws_read_file(clean, bytes)) return luaL_error(L, "audio: failed to read workspace file '%s'", clean.c_str());
            return 0;
        }
    }
    if (size > 8 * 1024 * 1024) return luaL_error(L, "audio: inline data is limited to 8 MB, put the file in the workspace and pass its path");
    bytes.assign(data, size);
    return 0;
}

static int l_audio_push_error(lua_State* L, const char* err) {
    lua_pushnil(L);
    lua_pushstring(L, err);
    return 2;
}

static int l_audio_decode(lua_State* L) {
    std::string bytes;
    if (l_audio_read_source(L, bytes)) return 2;
    float* pcm = nullptr;
    long frames = 0;
    int channels = 0;
    int rate = 0;
    char err[256] = {0};
    if (!bnm_audio_decode((const uint8_t*)bytes.data(), bytes.size(), &pcm, &frames, &channels, &rate, err, sizeof(err)))
        return l_audio_push_error(L, err);
    std::unique_ptr<float, decltype(&bnm_audio_free_pcm)> owned_pcm(pcm, bnm_audio_free_pcm);
    lua_newtable(L);
    lua_pushlstring(L, (const char*)owned_pcm.get(), (size_t)frames * channels * sizeof(float));
    lua_setfield(L, -2, "data");
    lua_pushnumber(L, rate);
    lua_setfield(L, -2, "rate");
    lua_pushnumber(L, channels);
    lua_setfield(L, -2, "channels");
    lua_pushnumber(L, frames);
    lua_setfield(L, -2, "frames");
    return 1;
}

static int l_audio_load(lua_State* L) {
    std::string bytes;
    if (l_audio_read_source(L, bytes)) return 2;
    std::string name = lua_isstring(L, 2) ? lua_tostring(L, 2) : "lua_clip";
    float* pcm = nullptr;
    long frames = 0;
    int channels = 0;
    int rate = 0;
    char err[256] = {0};
    if (!bnm_audio_decode((const uint8_t*)bytes.data(), bytes.size(), &pcm, &frames, &channels, &rate, err, sizeof(err)))
        return l_audio_push_error(L, err);
    std::unique_ptr<float, decltype(&bnm_audio_free_pcm)> owned_pcm(pcm, bnm_audio_free_pcm);
    Il2CppObject* clip = nullptr;
    std::string job_error;
    audio_run_main([&]() {
        clip = audio_create_clip(name.c_str(), frames, channels, rate, err, sizeof(err));
        if (clip && !audio_fill_clip(clip, owned_pcm.get(), frames * channels, 0, err, sizeof(err))) {
            if (!err[0]) snprintf(err, sizeof(err), "AudioClip.SetData failed");
            char cleanup_error[128] = {};
            audio_destroy_source(nullptr, clip, cleanup_error, sizeof(cleanup_error));
            clip = nullptr;
        }
    }, job_error);
    owned_pcm.reset();
    if (!job_error.empty()) return l_audio_push_error(L, job_error.c_str());
    if (!clip) return l_audio_push_error(L, err);
    push_object(L, clip);
    return 1;
}

static int l_audio_play(lua_State* L) {
    uintptr_t clip_addr = audio_object_address(L, 1);
    if (!clip_addr) return l_audio_push_error(L, "live audio clip reference expected");
    float volume = 1.0f;
    float spatial = 0.0f;
    bool loop = false;
    uintptr_t parent = 0;
    if (lua_istable(L, 2)) {
        lua_getfield(L, 2, "volume");
        if (lua_isnumber(L, -1)) volume = (float)lua_tonumber(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, 2, "loop");
        loop = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        lua_getfield(L, 2, "spatial_blend");
        if (!lua_isnumber(L, -1)) {
            lua_pop(L, 1);
            lua_getfield(L, 2, "spatialBlend");
        }
        if (lua_isnumber(L, -1)) spatial = (float)lua_tonumber(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, 2, "parent");
        if (!lua_isnil(L, -1) && !lua_isnone(L, -1)) {
            parent = audio_object_address(L, -1);
            if (!parent) {
                lua_pop(L, 1);
                return l_audio_push_error(L, "parent must be a live GameObject reference");
            }
        }
        lua_pop(L, 1);
    }
    if (!std::isfinite(volume) || !std::isfinite(spatial))
        return l_audio_push_error(L, "audio volume and spatial blend must be finite");
    char err[256] = {0};
    Il2CppObject* src = nullptr;
    Il2CppObject* go = nullptr;
    std::string job_error;
    audio_run_main([&]() {
        src = audio_make_source((Il2CppObject*)clip_addr, volume, loop, spatial, (Il2CppObject*)parent, &go, err, sizeof(err));
        if (!src && go && unity_object_alive(go)) {
            char cleanup_error[128] = {};
            audio_destroy_source(nullptr, go, cleanup_error, sizeof(cleanup_error));
        }
    }, job_error);
    if (!job_error.empty()) return l_audio_push_error(L, job_error.c_str());
    if (!src) return l_audio_push_error(L, err[0] ? err : "failed to create the audio source");
    lua_newtable(L);
    push_object(L, (Il2CppObject*)clip_addr);
    lua_setfield(L, -2, "clip");
    push_object(L, src);
    lua_setfield(L, -2, "src");
    push_object(L, go);
    lua_setfield(L, -2, "go");
    return 1;
}

static int l_audio_stop(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_pushliteral(L, "src");
    lua_rawget(L, 1);
    uintptr_t src_addr = audio_object_address(L, -1);
    lua_pop(L, 1);
    lua_pushliteral(L, "go");
    lua_rawget(L, 1);
    uintptr_t go_addr = audio_object_address(L, -1);
    lua_pop(L, 1);
    if (!src_addr || !go_addr) return l_audio_push_error(L, "live audio.play handle expected");
    char err[256] = {0};
    std::string job_error;
    audio_run_main([&]() {
        auto* source = (Il2CppObject*)src_addr;
        auto* game_object = (Il2CppObject*)go_addr;
        auto* source_class = find_class_cached("UnityEngine.AudioSource", "");
        auto* go_class = find_class_cached("UnityEngine.GameObject", "");
        if (!managed_argument_fits(source, source_class) || !managed_argument_fits(game_object, go_class)) {
            snprintf(err, sizeof(err), "audio handle source or GameObject is destroyed or invalid");
            return;
        }
        auto* get_game_object = audio_method(source_class, "get_gameObject", false, "UnityEngine.GameObject", {});
        if (!get_game_object || audio_call_raw(get_game_object, source, nullptr, err, sizeof(err)) != game_object) {
            if (!err[0]) snprintf(err, sizeof(err), "audio handle source does not belong to its GameObject");
            return;
        }
        audio_destroy_source(source, game_object, err, sizeof(err));
    }, job_error);
    if (!job_error.empty() || err[0]) {
        lua_pushboolean(L, 0);
        lua_pushstring(L, job_error.empty() ? err : job_error.c_str());
        return 2;
    }
    lua_pushboolean(L, 1);
    return 1;
}

static int l_audio_route_mic(lua_State* L) {
    bool is_ref = false;
    uintptr_t clip_addr = ref_address_at(L, 1, is_ref);
    if (!clip_addr || !address_plausible(clip_addr)) return l_audio_push_error(L, "audio clip reference expected");
    bool loop = lua_toboolean(L, 2) != 0;
    char err[256] = {0};
    std::string job_error;
    bool ok = false;
    audio_run_main([&]() {
        ok = audio_route_mic((Il2CppObject*)clip_addr, loop, false, err, sizeof(err));
    }, job_error);
    if (!job_error.empty()) return l_audio_push_error(L, job_error.c_str());
    if (!ok) return l_audio_push_error(L, err[0] ? err : "routing failed");
    lua_pushboolean(L, 1);
    return 1;
}

static int l_audio_restore_mic(lua_State* L) {
    char err[256] = {0};
    std::string job_error;
    bool ok = false;
    audio_run_main([&]() {
        ok = audio_route_mic(nullptr, false, true, err, sizeof(err));
    }, job_error);
    if (!job_error.empty()) return l_audio_push_error(L, job_error.c_str());
    if (!ok) return l_audio_push_error(L, err[0] ? err : "restore failed");
    lua_pushboolean(L, 1);
    return 1;
}

static int l_audio_formats(lua_State* L) {
    lua_newtable(L);
    lua_pushstring(L, "wav");
    lua_rawseti(L, -2, 1);
    lua_pushstring(L, "ogg");
    lua_rawseti(L, -2, 2);
    lua_pushstring(L, "mp3");
    lua_rawseti(L, -2, 3);
    return 1;
}

static void register_lua_audio(lua_State* L) {
    lua_newtable(L);
    lua_pushcfunction(L, l_audio_decode);
    lua_setfield(L, -2, "decode");
    lua_pushcfunction(L, l_audio_load);
    lua_setfield(L, -2, "load");
    lua_pushcfunction(L, l_audio_play);
    lua_setfield(L, -2, "play");
    lua_pushcfunction(L, l_audio_stop);
    lua_setfield(L, -2, "stop");
    lua_pushcfunction(L, l_audio_route_mic);
    lua_setfield(L, -2, "route_to_mic");
    lua_pushcfunction(L, l_audio_restore_mic);
    lua_setfield(L, -2, "restore_mic");
    lua_pushcfunction(L, l_audio_formats);
    lua_setfield(L, -2, "formats");
    lua_setglobal(L, "audio");
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
