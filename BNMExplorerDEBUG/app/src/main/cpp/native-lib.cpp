#include <charconv>
/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./native-lib.cpp
     Initialize BNM and register explorer routes
*/

#include <jni.h>
#include <thread>
#include <string>
#include <vector>
#include <sstream>
#include <cstring>
#include <cstdlib>
#include <map>
#include <mutex>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <dlfcn.h>
#include <unistd.h>
#include <fcntl.h>
#include <algorithm>
#include <unordered_set>
#include <unordered_map>
#include <initializer_list>
#include <deque>
#include <memory>
#include <shared_mutex>
#include <cstddef>
#include <cctype>
#include <array>
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <utility>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <dobby.h>
#include <android/log.h>
#include "Include/BNMResolve.hpp"
#include "Include/autodetect/il2cpp_runtime.hpp"
#include "autodetect/variant_namespace.hpp"
#include "extern/BNM-Android/src/private/Internals.hpp"
#include "Include/httplib.h"
#include "explorer/lua_docs.hpp"
#include "explorer/explorer_html.hpp"
#include "explorer/rewind_assets.hpp"
#include "explorer/rewind_input.hpp"
#include "explorer/rewind_android_input.hpp"

#include "explorer/probe_match.hpp"
#include "explorer/luabnm.hpp"
#include "explorer/calls_diagnostics.hpp"
#include "explorer/calls_capture.hpp"
#include "explorer/native_guard.hpp"
#include "explorer/workspace_api.hpp"
#include <sys/prctl.h>
#include "explorer/manager.hpp"
#include "explorer/fs_access.hpp"
#include "explorer/signal_capture.hpp"
#include "explorer/signal_frame_store.hpp"
#include "explorer/signal_ws_server.hpp"

#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, "BNMExplorer", __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "BNMExplorer", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "BNMExplorer", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "BNMExplorer", __VA_ARGS__)

extern "C" bool BNMExplorerIsLateInit() noexcept;

namespace BNM_APP_NAMESPACE {

    using namespace BNM;
    using namespace BNM::IL2CPP;
    using namespace BNM::Structures::Unity;

    struct vector3_int { int32_t x; int32_t y; int32_t z; };
    struct vector2_int { int32_t x; int32_t y; };

    static int g_port = 4192;

    static double now_seconds() {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    static bool signal_handle_input_payload(const std::string& body, size_t& accepted, std::string& error) {
        accepted = 0;
        if (body.size() > 16384) {
            error = "input payload is too large";
            return false;
        }
        auto payload = nlohmann::json::parse(body, nullptr, false);
        if (payload.is_discarded()) {
            error = "invalid JSON";
            return false;
        }
        nlohmann::json events;
        if (payload.is_array()) {
            events = payload;
        } else if (payload.is_object()) {
            auto events_it = payload.find("events");
            events = events_it == payload.end() ? nlohmann::json::array() : *events_it;
        } else {
            error = "payload must be an object or array";
            return false;
        }
        if (!events.is_array()) {
            error = "events must be an array";
            return false;
        }
        static const std::unordered_set<std::string> valid_types = {
            "key_down", "key_up", "mouse_move", "mouse_down", "mouse_up", "mouse_wheel"
        };
        for (const auto& item : events) {
            if (!item.is_object() || accepted >= 128) continue;
            auto type_it = item.find("type");
            if (type_it == item.end() || !type_it->is_string()) continue;
            signal_input_event event;
            event.type = type_it->get<std::string>();
            if (valid_types.find(event.type) == valid_types.end()) continue;
            auto read_text = [&item](const char* name) {
                auto value = item.find(name);
                return value != item.end() && value->is_string() ? value->get<std::string>() : std::string();
            };
            event.key = read_text("key");
            event.code = read_text("code");
            if (event.key.size() > 64 || event.code.size() > 64) continue;
            if ((event.type == "key_down" || event.type == "key_up") && event.key.empty()) continue;
            auto read_number = [&item](const char* name, double fallback) {
                auto value = item.find(name);
                return value != item.end() && value->is_number() ? value->get<double>() : fallback;
            };
            event.button = static_cast<int>(std::clamp(read_number("button", -1.0), -1.0, 31.0));
            if ((event.type == "mouse_down" || event.type == "mouse_up") && event.button < 0) continue;
            event.x = std::clamp(read_number("x", 0.0), 0.0, 1.0);
            event.y = std::clamp(read_number("y", 0.0), 0.0, 1.0);
            event.dx = std::clamp(read_number("dx", 0.0), -10000.0, 10000.0);
            event.dy = std::clamp(read_number("dy", 0.0), -10000.0, 10000.0);
            event.timestamp = now_seconds();
            signal_queue_input(std::move(event));
            ++accepted;
        }
        error.clear();
        return true;
    }

    static void attach_thread() {
        BNM::AttachIl2Cpp();
    }

    static int g_probe_fds[2] = {-1, -1};
    static std::mutex g_probe_mtx;

    static bool is_readable(const void* ptr, size_t size) {
        if (!is_valid_pointer(ptr) || size == 0 || size > 4096) return false;
        std::lock_guard<std::mutex> lk(g_probe_mtx);
        if (g_probe_fds[0] < 0) {
            if (pipe2(g_probe_fds, O_CLOEXEC | O_NONBLOCK) != 0) {
                g_probe_fds[0] = -1;
                g_probe_fds[1] = -1;
                return false;
            }
        }
        ssize_t w = write(g_probe_fds[1], ptr, size);
        if (w < 0) return false;
        char sink[256];
        ssize_t left = w;
        while (left > 0) {
            ssize_t r = read(g_probe_fds[0], sink, std::min<size_t>(sizeof(sink), (size_t)left));
            if (r <= 0) break;
            left -= r;
        }
        return (size_t)w == size;
    }

    static std::string js_esc(const char* s) {
        if (!s) return "";
        std::string o;
        for (const char* p = s; *p; ++p) {
            unsigned char c = (unsigned char)*p;
            if      (c == '"')  o += "\\\"";
            else if (c == '\\') o += "\\\\";
            else if (c == '\n') o += "\\n";
            else if (c == '\r') o += "\\r";
            else if (c == '\t') o += "\\t";
            else if (c < 0x20) { char buf[8]; snprintf(buf, sizeof(buf), "\\u%04x", c); o += buf; }
            else                 o += *p;
        }
        return o;
    }

    static std::string js_esc(const std::string& s) { return js_esc(s.c_str()); }

    static std::string type_name(const Il2CppType* t) {
        if (!t || !is_valid_pointer(t)) return "?";
        try {
            Class c(t);
            if (!c.IsValid()) return "?";
            auto* r = c.GetClass();
            if (!r || !is_valid_pointer(r) || !is_valid_pointer(r->name)) return "?";
            std::string n = r->name;
            if (r->namespaze && is_valid_pointer(r->namespaze) && r->namespaze[0] != '\0')
                n = std::string(r->namespaze) + "." + n;
            return n;
        } catch (...) { return "?"; }
    }

    typedef const Il2CppType* (*Il2CppMethodGetParamFn)(const MethodInfo*, uint32_t);
    static Il2CppMethodGetParamFn g_il2cpp_method_get_param = nullptr;
    static bool g_il2cpp_method_get_param_searched = false;

    static const Il2CppType* get_param_type(const MethodInfo* mi, int i) {
        if (!mi || !is_valid_pointer(mi) || i < 0 || i >= (int)mi->parameters_count) return nullptr;
        const Il2CppType* parameter_type = bnm_method_parameter_type(mi, static_cast<uint32_t>(i));
        if (is_valid_pointer(parameter_type)) return parameter_type;
        if (!g_il2cpp_method_get_param_searched) {
            g_il2cpp_method_get_param_searched = true;
            g_il2cpp_method_get_param = (Il2CppMethodGetParamFn)dlsym(RTLD_DEFAULT, "il2cpp_method_get_param");
        }
        if (g_il2cpp_method_get_param) {
            const Il2CppType* t = g_il2cpp_method_get_param(mi, (uint32_t)i);
            if (is_valid_pointer(t)) return t;
        }
        return nullptr;
    }

    static std::string get_param_type_name(const MethodInfo* mi, int i) {
        const Il2CppType* t = get_param_type(mi, i);
        if (!t) return "?";
        return type_name(t);
    }

    static std::string get_param_name(const MethodInfo* mi, int i) {
        if (!mi || !is_valid_pointer(mi)) return "arg" + std::to_string(i);
        try {
            if (BNM::Internal::il2cppMethods.il2cpp_method_get_param_name) {
                const char* n = BNM::Internal::il2cppMethods.il2cpp_method_get_param_name(mi, (uint32_t)i);
                if (n && is_valid_pointer(n) && n[0] != '\0') return n;
            }
        } catch(...) {}
        return "arg" + std::to_string(i);
    }

    struct loop_entry {
        std::string addr;
        std::string asm_;
        std::string ns;
        std::string cls;
        std::string name;
        std::string ftype;
        bool is_prop;
        std::string val;
        int interval_ms;
        std::atomic<bool> active{true};
    };

    static std::mutex g_loop_mtx;
    static std::map<std::string, std::shared_ptr<loop_entry>> g_loops;

    struct log_entry {
        std::string msg;
        int level;
        double timestamp;
    };
    static std::mutex g_log_mtx;
    static std::vector<log_entry> g_log_buffer;
    static const size_t g_log_max = 500;
    static std::atomic<bool> g_log_hooked{false};

    static void add_log_entry(const std::string& msg, int level) {
        std::lock_guard<std::mutex> lk(g_log_mtx);
        if (g_log_buffer.size() >= g_log_max) g_log_buffer.erase(g_log_buffer.begin());
        g_log_buffer.push_back({msg, level, now_seconds()});
    }

    static void hook_debug_log() {
        if (g_log_hooked.exchange(true)) return;
        try {
            Class debug_cls("UnityEngine", "Debug");
            if (!debug_cls.IsValid()) return;
        } catch(...) {}
    }

    static std::string logs_json() {
        std::lock_guard<std::mutex> lk(g_log_mtx);
        std::ostringstream j;
        j << "[";
        bool first = true;
        for (auto& e : g_log_buffer) {
            if (!first) j << ","; first = false;
            j << "{\"msg\":\"" << js_esc(e.msg) << "\",\"level\":" << e.level << ",\"t\":" << std::fixed << e.timestamp << "}";
        }
        j << "]";
        return j.str();
    }

    static std::string json_val(const std::string& json, const std::string& key) {
        std::string qk = "\"" + key + "\":";
        auto pos = json.find(qk);
        if (pos == std::string::npos) return "";
        pos += qk.length();
        while (pos < json.length() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\r' || json[pos] == '\n')) pos++;
        if (pos >= json.length()) return "";
        if (json[pos] == '"') {
            pos++;
            size_t end = pos;
            bool esc = false;
            while (end < json.length()) {
                if (json[end] == '\\' && !esc) esc = true;
                else if (json[end] == '"' && !esc) break;
                else esc = false;
                end++;
            }
            if (end >= json.length()) return "";
            std::string raw = json.substr(pos, end - pos);
            std::string out;
            for (size_t i = 0; i < raw.length(); i++) {
                if (raw[i] == '\\' && i + 1 < raw.length()) {
                    char n = raw[i + 1];
                    if      (n == '"')  { out += '"';  i++; }
                    else if (n == '\\') { out += '\\'; i++; }
                    else if (n == 'n')  { out += '\n'; i++; }
                    else if (n == 'r')  { out += '\r'; i++; }
                    else if (n == 't')  { out += '\t'; i++; }
                    else out += raw[i];
                } else out += raw[i];
            }
            return out;
        }
        if (json[pos] == '[' || json[pos] == '{') {
            char open_ch = json[pos];
            char close_ch = (open_ch == '[') ? ']' : '}';
            int depth = 0;
            size_t end = pos;
            bool in_q = false, esc = false;
            while (end < json.length()) {
                char c = json[end];
                if (c == '"' && !esc) in_q = !in_q;
                else if (!in_q) {
                    if (c == open_ch) depth++;
                    else if (c == close_ch) {
                        depth--;
                        if (depth == 0) { end++; break; }
                    }
                }
                if (c == '\\' && !esc) esc = true; else esc = false;
                end++;
            }
            return json.substr(pos, end - pos);
        }
        auto end = json.find_first_of(",}\r\n", pos);
        if (end == std::string::npos) end = json.length();
        std::string v = json.substr(pos, end - pos);
        while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r' || v.back() == '\n')) v.pop_back();
        return v;
    }

    static MethodBase find_objs_method() {
        static MethodBase m;
        if (m.IsValid()) return m;
        Class oc("UnityEngine", "Object");
        for (auto& mt : oc.GetMethods(false)) {
            auto* mi = mt.GetInfo();
            if (mi && is_valid_pointer(mi) && mi->name && is_valid_pointer(mi->name) && strcmp(mi->name, "FindObjectsOfType") == 0 && mi->parameters_count == 1) {
                std::string pn = get_param_type_name(mi, 0);
                if (pn.find("Type") != std::string::npos) {
                    m = mt; break;
                }
            }
        }
        return m;
    }

    static bool method_has_pointer(const MethodBase& method) {
        auto* info = method.GetInfo();
        return info && is_readable_bytes(info, sizeof(MethodInfo)) && info->methodPointer &&
               is_valid_pointer((const void*)info->methodPointer);
    }

    static bool scene_copy_object_array(Array<Il2CppObject*>* source, std::vector<Il2CppObject*>& output) {
        output.clear();
        if (!source || !is_valid_pointer(source)) return false;
        struct scene_array_header {
            Il2CppObject object;
            decltype(source->bounds) bounds;
            decltype(source->capacity) capacity;
        } header{};
        if (!safe_copy_bytes(source, &header, sizeof(header))) return false;
        size_t count = (size_t)header.capacity;
        if (count >= 250000) return false;
        if (count == 0) return true;
        uintptr_t base = (uintptr_t)source;
        if (base > UINTPTR_MAX - sizeof(header)) return false;
        uintptr_t items_address = base + sizeof(header);
        if (count > (UINTPTR_MAX - items_address) / sizeof(Il2CppObject*)) return false;
        output.reserve(count);
        constexpr size_t chunk_items = 256;
        for (size_t offset = 0; offset < count; offset += chunk_items) {
            Il2CppObject* chunk[chunk_items] = {};
            size_t chunk_count = std::min(chunk_items, count - offset);
            uintptr_t chunk_address = items_address + offset * sizeof(Il2CppObject*);
            if (!safe_copy_bytes((const void*)chunk_address, chunk, chunk_count * sizeof(Il2CppObject*))) {
                output.clear();
                return false;
            }
            output.insert(output.end(), chunk, chunk + chunk_count);
        }
        return true;
    }

    static MethodBase find_resources_objects_all_method() {
        static MethodBase method;
        if (method.IsValid() && method_has_pointer(method)) return method;
        Class resources_cls("UnityEngine", "Resources");
        if (!resources_cls.IsValid()) return {};
        for (auto& candidate : resources_cls.GetMethods(false)) {
            auto* info = candidate.GetInfo();
            if (!info || !is_valid_pointer(info) || !is_readable(info, sizeof(MethodInfo)) || !info->name || !is_valid_pointer(info->name) ||
                strcmp(info->name, "FindObjectsOfTypeAll") != 0 || info->parameters_count != 1 ||
                info->is_generic || !method_has_pointer(candidate)) continue;
            std::string parameter = get_param_type_name(info, 0);
            if (parameter == "System.Type" || parameter == "Type" ||
                parameter.find("System.Type") != std::string::npos) {
                method = candidate;
                break;
            }
        }
        return method;
    }

    static MethodBase find_destroy_object_method() {
        static MethodBase method;
        if (method.IsValid() && method_has_pointer(method)) return method;
        Class object_cls("UnityEngine", "Object");
        if (!object_cls.IsValid()) return {};
        for (auto& candidate : object_cls.GetMethods(false)) {
            auto* info = candidate.GetInfo();
            if (!info || !is_valid_pointer(info) || !is_readable(info, sizeof(MethodInfo)) || !info->name || !is_valid_pointer(info->name) ||
                strcmp(info->name, "Destroy") != 0 || info->parameters_count != 1 ||
                info->is_generic || !method_has_pointer(candidate)) continue;
            std::string parameter = get_param_type_name(info, 0);
            if (parameter == "UnityEngine.Object" || parameter == "Object" ||
                parameter.find("UnityEngine.Object") != std::string::npos) {
                method = candidate;
                break;
            }
        }
        return method;
    }

    static MethodBase find_objs_method_inactive() {
        static MethodBase m;
        if (m.IsValid()) return m;
        Class oc("UnityEngine", "Object");
        for (auto& mt : oc.GetMethods(false)) {
            auto* mi = mt.GetInfo();
            if (mi && is_valid_pointer(mi) && mi->name && is_valid_pointer(mi->name) && strcmp(mi->name, "FindObjectsOfType") == 0 && mi->parameters_count == 2 && !mi->is_generic) {
                std::string pn = get_param_type_name(mi, 0);
                std::string pb = get_param_type_name(mi, 1);
                if (pn.find("Type") != std::string::npos && pb.find("Boolean") != std::string::npos) {
                    m = mt; break;
                }
            }
        }
        return m;
    }

    static Il2CppObject* sys_type_of(const std::string& aqn) {
        Class tc("System", "Type", Image("mscorlib.dll"));
        if (!tc.IsValid()) return nullptr;
        Method<Il2CppObject*> gt(tc.GetMethod("GetType", 1));
        return gt.IsValid() ? gt(CreateMonoString(aqn.c_str())) : nullptr;
    }

    static bool is_unity_object_instance(Il2CppObject* obj);

    static bool is_object_alive(Il2CppObject* obj) {
        if (!obj || !is_valid_pointer(obj)) return false;
        Il2CppObject object_snapshot{};
        if (!safe_copy_bytes(obj, &object_snapshot, sizeof(object_snapshot))) return false;
        Il2CppClass* klass = object_snapshot.klass;
        if (!klass || !is_valid_pointer(klass)) return false;
        Il2CppClass class_snapshot{};
        if (!safe_copy_bytes(klass, &class_snapshot, sizeof(class_snapshot))) return false;
        char class_name[256] = {};
        if (!safe_copy_cstring(class_snapshot.name, class_name, sizeof(class_name)) || class_name[0] == '\0') return false;
        bool unity_object = false;
        Il2CppClass* current = klass;
        for (size_t depth = 0; current && depth < 64; ++depth) {
            if (!is_valid_pointer(current)) return false;
            Il2CppClass current_snapshot{};
            if (!safe_copy_bytes(current, &current_snapshot, sizeof(current_snapshot))) return false;
            char current_name[256] = {};
            char current_namespace[256] = {};
            if (!safe_copy_cstring(current_snapshot.name, current_name, sizeof(current_name))) return false;
            if (current_snapshot.namespaze && !safe_copy_cstring(current_snapshot.namespaze, current_namespace, sizeof(current_namespace))) return false;
            if (strcmp(current_name, "Object") == 0 && strcmp(current_namespace, "UnityEngine") == 0) {
                unity_object = true;
                break;
            }
            current = current_snapshot.parent;
        }
        if (!unity_object) return true;
        const int cached_ptr_offset = unity_cached_ptr_offset();
        const size_t instance_size = class_snapshot.instance_size > 0 ? static_cast<size_t>(class_snapshot.instance_size) : 0;
        if (cached_ptr_offset < static_cast<int>(sizeof(Il2CppObject)) || instance_size <= static_cast<size_t>(cached_ptr_offset) ||
            sizeof(void*) > instance_size - static_cast<size_t>(cached_ptr_offset)) return false;
        const uintptr_t base = reinterpret_cast<uintptr_t>(obj);
        if (base > UINTPTR_MAX - static_cast<size_t>(cached_ptr_offset)) return false;
        void* cached_ptr = nullptr;
        if (!safe_copy_bytes(reinterpret_cast<const void*>(base + static_cast<size_t>(cached_ptr_offset)), &cached_ptr, sizeof(cached_ptr))) return false;
        return cached_ptr != nullptr;
    }

    static bool is_unity_object_instance(Il2CppObject* obj) {
        if (!obj || !is_valid_pointer(obj)) return false;
        Il2CppObject object_snapshot{};
        if (!safe_copy_bytes(obj, &object_snapshot, sizeof(object_snapshot))) return false;
        Il2CppClass* current = object_snapshot.klass;
        for (size_t depth = 0; current && depth < 64; ++depth) {
            if (!is_valid_pointer(current)) return false;
            Il2CppClass snapshot{};
            if (!safe_copy_bytes(current, &snapshot, sizeof(snapshot))) return false;
            char class_name[256] = {};
            char namespace_name[256] = {};
            if (!safe_copy_cstring(snapshot.name, class_name, sizeof(class_name))) return false;
            if (snapshot.namespaze && !safe_copy_cstring(snapshot.namespaze, namespace_name, sizeof(namespace_name))) return false;
            if (strcmp(class_name, "Object") == 0 && strcmp(namespace_name, "UnityEngine") == 0) return true;
            current = snapshot.parent;
        }
        return false;
    }

    static bool il2cpp_class_has_base(Il2CppClass* klass, const char* namespaze, const char* name) {
        if (!klass || !is_valid_pointer(klass) || !namespaze || !name) return false;
        Il2CppClass* current = klass;
        for (size_t depth = 0; current && depth < 64; ++depth) {
            if (!is_valid_pointer(current)) return false;
            Il2CppClass snapshot{};
            if (!safe_copy_bytes(current, &snapshot, sizeof(snapshot))) return false;
            char current_name[256] = {};
            char current_namespace[256] = {};
            if (!safe_copy_cstring(snapshot.name, current_name, sizeof(current_name))) return false;
            if (snapshot.namespaze && !safe_copy_cstring(snapshot.namespaze, current_namespace, sizeof(current_namespace))) return false;
            if (strcmp(current_name, name) == 0 && strcmp(current_namespace, namespaze) == 0) return true;
            current = snapshot.parent;
        }
        return false;
    }

    static Il2CppObject* resolve_component_by_addr(uintptr_t addr) {
        if (!addr || !is_valid_pointer((void*)addr)) return nullptr;
        Il2CppObject* obj = (Il2CppObject*)addr;
        if (!is_object_alive(obj)) return nullptr;
        return obj;
    }

    static std::string assemblies_json() {
        attach_thread();
        std::ostringstream j;
        j << "[";
        bool first = true;
        for (auto& img : Image::GetImages()) {
            auto* d = img.GetInfo();
            if (!d || !is_readable_bytes(d, sizeof(Il2CppImage))) continue;
            const auto image_name = reflect_safe_string(d->name);
            if (image_name.empty()) continue;
            if (!first) j << ",";
            first = false;
            j << "\"" << js_esc(image_name) << "\"";
        }
        j << "]";
        return j.str();
    }

    static std::string classes_json(const std::string& asm_) {
        attach_thread();
        Image img(assembly_file_name(asm_));
        if (!img.IsValid()) return "[]";
        std::ostringstream j;
        j << "[";
        bool first = true;
        for (auto& cls : img.GetClasses(false)) {
            try {
                auto* r = cls.GetClass();
                if (!class_metadata_readable(r)) continue;
                const auto name = reflect_safe_string(r->name);
                if (name.empty()) continue;
                if (!first) j << ",";
                first = false;
                j << "{\"name\":\"" << js_esc(name) << "\",\"ns\":\"" << js_esc(reflect_ns(r))
                  << "\",\"t\":\"" << reflect_class_kind(r) << "\"}";
            } catch(...) {}
        }
        j << "]";
        return j.str();
    }

    static std::string all_classes_json() {
        attach_thread();
        std::ostringstream j;
        j << "[";
        bool first = true;
        for (auto& img : Image::GetImages()) {
            auto* d = img.GetInfo();
            if (!img.IsValid() || !d || !is_valid_pointer(d) || !d->name || !is_valid_pointer(d->name)) continue;
            std::string a = d->name;
            for (auto& cls : img.GetClasses(false)) {
                try {
                    auto* r = cls.GetClass();
                    if (!cls.IsValid() || !r || !is_valid_pointer(r) || !r->name || !is_valid_pointer(r->name)) continue;
                    if (!first) j << ",";
                    first = false;
                    std::string t = "class";
                    if (r->enumtype) t = "enum";
                    else if (bnm_class_is_value_type(r)) t = "struct";
                    else if (r->flags & 0x20) t = "interface";
                    std::string ns = (r->namespaze && is_valid_pointer(r->namespaze)) ? r->namespaze : "";
                    j << "{\"name\":\"" << js_esc(r->name) << "\",\"ns\":\"" << js_esc(ns) << "\",\"t\":\"" << t << "\",\"a\":\"" << js_esc(a) << "\"}";
                } catch(...) {}
            }
        }
        j << "]";
        return j.str();
    }

    template<typename T>
    static nlohmann::json snapshot_number(const void* ptr) {
        T value{};
        if (!safe_copy_bytes(ptr, &value, sizeof(value))) return nullptr;
        return value;
    }

    static nlohmann::json snapshot_scalar(const void* ptr, value_kind kind) {
        switch (kind) {
            case value_kind::boolean: {
                uint8_t value = 0;
                if (!safe_copy_bytes(ptr, &value, 1)) return nullptr;
                return value != 0;
            }
            case value_kind::int8: return snapshot_number<int8_t>(ptr);
            case value_kind::uint8: return snapshot_number<uint8_t>(ptr);
            case value_kind::int16: return snapshot_number<int16_t>(ptr);
            case value_kind::uint16: return snapshot_number<uint16_t>(ptr);
            case value_kind::int32: return snapshot_number<int32_t>(ptr);
            case value_kind::uint32: return snapshot_number<uint32_t>(ptr);
            case value_kind::int64: return snapshot_number<int64_t>(ptr);
            case value_kind::uint64: return snapshot_number<uint64_t>(ptr);
            case value_kind::float32: return snapshot_number<float>(ptr);
            case value_kind::float64: return snapshot_number<double>(ptr);
            default: return nullptr;
        }
    }

    static nlohmann::json snapshot_field(Il2CppClass* owner, FieldInfo* field, Il2CppObject* object) {
        if (!field_metadata_readable(field) || !owner || field->offset < 0 || field->type->byref || (field->type->attrs & 0x40)) return nullptr;
        bool shared = (field->type->attrs & 0x10) != 0;
        auto* base = shared ? (uint8_t*)owner->static_fields : (uint8_t*)object;
        if (!base) return nullptr;
        size_t length = shared ? owner->static_fields_size : owner->instance_size;
        size_t offset = field->offset;
        auto kind = kind_from_type(field->type);
        if (kind == value_kind::enumeration) kind = enum_underlying_kind(field->type);
        auto width = kind_size(kind);
        if (!width || offset > length || width > length - offset) return nullptr;
        auto* ptr = base + offset;
        if (kind == value_kind::string || kind == value_kind::object) {
            Il2CppObject* ref = nullptr;
            if (!safe_copy_bytes(ptr, &ref, sizeof(ref)) || !ref) return nullptr;
            if (kind == value_kind::string) {
                std::string text;
                if (safe_managed_string_to_utf8((BNM::Structures::Mono::String*)ref, text, 512)) return text;
                return nullptr;
            }
            Il2CppClass* klass = nullptr;
            if (!safe_copy_bytes(ref, &klass, sizeof(klass)) || !class_metadata_readable(klass)) return nullptr;
            char addr[32];
            snprintf(addr, sizeof(addr), "0x%llX", (unsigned long long)(uintptr_t)ref);
            return reflect_full_name(klass) + " @ " + addr;
        }
        if (kind == value_kind::vec2 || kind == value_kind::vec3 || kind == value_kind::vec4 || kind == value_kind::color) {
            auto values = nlohmann::json::array();
            for (size_t i = 0; i < width; i += sizeof(float)) values.push_back(snapshot_number<float>(ptr+i));
            return values;
        }
        return snapshot_scalar(ptr, kind);
    }

    static void snapshot_members(nlohmann::json& out, Il2CppObject* object, bool numeric = false, bool strings = false) {
        out["fields"] = nlohmann::json::array();
        out["props"] = nlohmann::json::array();
        out["truncated"] = false;
        int remaining = 128;
        auto deadline = now_seconds() + 0.002;
        for (auto* k = object->klass; class_metadata_readable(k); k = k->parent) {
            Class owner(k);
            for (auto& f : owner.GetFields(false)) {
                if (--remaining < 0 || now_seconds() > deadline) { out["truncated"] = true; return; }
                auto* fi = f.GetInfo();
                if (!field_metadata_readable(fi) || (fi->type->attrs & 0x10)) continue;
                if (numeric) {
                    auto kind = kind_from_type(fi->type);
                    if (kind == value_kind::enumeration) kind = enum_underlying_kind(fi->type);
                    if (strings) {
                        if (kind!=value_kind::string || fi->offset<(int)sizeof(Il2CppObject)) continue;
                        auto value=snapshot_field(k,fi,object);
                        if (!value.is_string()) continue;
                        const auto& text=value.get_ref<const std::string&>();
                        if (text.size()>128 || text.find(char(0))!=std::string::npos) continue;
                        out["fields"].push_back({{"name",reflect_safe_string(fi->name)},{"type",reflect_type_name(fi->type)},
                            {"offset",fi->offset},{"decl",reflect_full_name(k)},{"val",text},{"hex","s"+text},{"kind","string"}});
                        continue;
                    }
                    auto width = kind_size(kind);
                    if (!width || width > 8 || fi->offset < (int)sizeof(Il2CppObject) || fi->type->byref ||
                        size_t(fi->offset)+width > k->instance_size || (fi->type->attrs & 0x40)) continue;
                    auto* ptr = reinterpret_cast<uint8_t*>(object)+fi->offset;
                    alignas(8) uint8_t bytes[8]{};
                    if (!safe_copy_bytes(ptr,bytes,width)) continue;
                    auto value = snapshot_scalar(bytes,kind);
                    if (!value.is_number()) continue;
                    auto decimal=value.dump();
                    if (decimal=="null") continue;
                    static constexpr char digits[]="0123456789ABCDEF";
                    std::string hex(width*2,'0');
                    for (size_t n=0;n<width;n++) {
                        hex[2*n]=digits[bytes[n]>>4];
                        hex[2*n+1]=digits[bytes[n]&15];
                    }
                    out["fields"].push_back({{"name",reflect_safe_string(fi->name)},{"type",reflect_type_name(fi->type)},
                        {"offset",fi->offset},{"decl",reflect_full_name(k)},{"val",decimal},{"hex",hex},
                        {"kind",kind==value_kind::float32?"float":kind==value_kind::float64?"double":
                            kind==value_kind::int32?"int":kind==value_kind::int64?"long":kind==value_kind::uint8?"byte":"other"}});
                    continue;
                }
                out["fields"].push_back({{"name",reflect_safe_string(fi->name)},{"type",reflect_type_name(fi->type)},
                    {"static",false},{"offset",fi->offset},{"decl",reflect_full_name(k)},{"val",snapshot_field(k,fi,object)}});
            }
            if (numeric) continue;
            for (auto& p : owner.GetProperties(false)) {
                if (--remaining < 0 || now_seconds() > deadline) { out["truncated"] = true; return; }
                auto* pi = p._data;
                if (!reflect_property_readable(pi)) continue;
                auto hit = reflect_property_hit(k,pi);
                if (hit.is_static) continue;
                out["props"].push_back({{"name",hit.name},{"type",hit.type},{"static",false},{"g",bool(pi->get)},{"s",bool(pi->set)}});
            }
        }
    }

    static Il2CppObject* scene_invoke(MethodBase,void*,void**);
    static nlohmann::json probe_scripts() {
        Class script("UnityEngine","MonoBehaviour");
        if (!script.IsValid() || !script.GetMonoType()) return {{"error","MonoBehaviour type missing"}};
        void* args[] = {(void*)script.GetMonoType()};
        auto* all = reinterpret_cast<Array<Il2CppObject*>*>(scene_invoke(find_objs_method(),nullptr,args));
        std::vector<Il2CppObject*> objects;
        if (!scene_copy_object_array(all,objects)) return {{"error","Cannot enumerate active scripts"}};
        nlohmann::json result;
        auto& addresses = result["addresses"] = nlohmann::json::array();
        for (auto* object : objects) {
            if (addresses.size() >= 8192) break;
            char addr[32];
            snprintf(addr,sizeof(addr),"%llX",(unsigned long long)(uintptr_t)object);
            addresses.push_back(addr);
        }
        result["total"] = objects.size();
        return result;
    }

    static void probe_filter(nlohmann::json& data,const ProbeQuery& q,const nlohmann::json& prior) {
        auto& fields=data["fields"];
        auto end=std::remove_if(fields.begin(),fields.end(),[&](const nlohmann::json& f){
            auto it=prior.find(std::to_string(f.at("offset").get<int>()));
            return !q.matches(f.at("kind"),f.at("val"),f.at("hex"),
                it!=prior.end() && it->is_string()?it->get<std::string>():"");
        });
        fields.erase(end,fields.end());
    }

    static nlohmann::json probe_object_info(uintptr_t addr,const ProbeQuery& query,const nlohmann::json& prior) {
        auto* object = reinterpret_cast<Il2CppObject*>(addr);
        if (!unity_object_alive(object)) return {{"ok",false}};
        auto* k = object->klass;
        nlohmann::json data = {{"ok",true},{"cls",reflect_safe_string(k->name)},{"ns",reflect_safe_string(k->namespaze)}};
        if (k->image && is_readable_bytes(k->image,sizeof(Il2CppImage))) data["asm"] = reflect_safe_string(k->image->name);
        snapshot_members(data,object,true);
        probe_filter(data,query,prior);
        return data;
    }

    static int probe_snapshot(lua_State* L) {
        if(!mt_on_main_thread()) return luaL_error(L,"probe requires the Unity main thread");
        journal_scope scope("inspect","probe");
        if(!scope.ok) { lua_pushnil(L); lua_pushliteral(L,"Inspection paused"); return 2; }
        if(lua_gettop(L)==0) {
            l_json_to_lua(L,probe_scripts(),0);
            return 1;
        }
        ProbeQuery q;
        if(!q.parse(luaL_checkstring(L,2),luaL_checkstring(L,3),luaL_checkstring(L,4))) {
            lua_pushnil(L); lua_pushliteral(L,"Invalid scan query"); return 2;
        }
        if(lua_isnil(L,1)) { lua_pushboolean(L,1); return 1; }
        auto* obj=(Il2CppObject*)(uintptr_t)strtoull(luaL_checkstring(L,1),nullptr,16);
        if(!unity_object_alive(obj)) {lua_newtable(L); return 1;}
        nlohmann::json data,prior=nlohmann::json::object();
        snapshot_members(data,obj,true,q.type=="string");
        if(lua_istable(L,5)) {
            lua_pushnil(L);
            while(lua_next(L,5)) {
                if(lua_type(L,-2)==LUA_TSTRING && lua_isstring(L,-1))
                    prior[lua_tostring(L,-2)]=lua_tostring(L,-1);
                lua_pop(L,1);
            }
        }
        probe_filter(data,q,prior);
        l_json_to_lua(L,data["fields"],0);
        if(!data["fields"].empty()) push_object(L,obj); else lua_pushnil(L);
        lua_pushboolean(L,data["truncated"].get<bool>());
        return 3;
    }

    static std::string class_detail_json(const std::string& a, const std::string& ns, const std::string& cn, bool values) {
        attach_thread();
        if (cn.empty()) return "{}";
        try {
            auto* r = find_class_cached(ns.empty() ? cn : ns + "." + cn, a);
            if (!class_metadata_readable(r)) return R"({"error":"Class missing or ambiguous. Use list_classes and pass its namespace and assembly."})";
            Class cls(r);
            auto actual_ns = reflect_ns(r);
            auto actual_assembly = reflect_class_asm(r);
            std::map<std::string,nlohmann::json> backing;
            std::unique_ptr<journal_scope> guard;
            if (values) {
                guard = std::make_unique<journal_scope>("inspect","static fields");
                if (!guard->ok) values = false;
            }

            std::ostringstream j;
            j << "{\"name\":\"" << js_esc(cn) << "\",\"ns\":\"" << js_esc(actual_ns) << "\",\"asm\":\"" << js_esc(actual_assembly) << "\",";
            j << "\"type\":\"" << reflect_class_kind(r) << "\",\"static\":" << ((r->flags & 0x180) == 0x180 ? "true" : "false") << ",\"values\":" << (values ? "true" : "false") << ",";
            j << (class_metadata_readable(r->parent) ? "\"parent\":\"" + js_esc(reflect_safe_string(r->parent->name)) + "\"," : "\"parent\":null,");

            j << "\"fields\":[";
            bool first = true;
            for (auto& f : cls.GetFields(false)) {
                try {
                    auto* fi = f.GetInfo();
                    if (!f.IsValid() || !field_metadata_readable(fi)) continue;
                    if (!first) j << ",";
                    first = false;
                    const auto fn = reflect_safe_string(fi->name);
                    std::string ft = (type_metadata_readable(fi->type)) ? type_name(fi->type) : "?";
                    bool is_s = type_metadata_readable(fi->type) && (fi->type->attrs & 0x10);
                    auto val = values && is_s ? snapshot_field(r,fi,nullptr) : nlohmann::json(nullptr);
                    if (is_s) backing[fn] = val;
                    j << "{\"name\":\"" << js_esc(fn) << "\",\"type\":\"" << js_esc(ft) << "\",\"s\":" << (is_s ? "true" : "false") << ",\"off\":" << fi->offset << ",\"offset\":" << reflect_field_hit(r, fi).offset << ",\"size\":" << lua_type_storage_size(fi->type) << ",\"static\":" << (is_s ? "true" : "false") << ",\"val\":" << val.dump(-1,' ',false,nlohmann::json::error_handler_t::replace) << "}";
                } catch(...) {}
            }

            j << "],\"methods\":[";
            first = true;
            for (auto& m : cls.GetMethods(false)) {
                try {
                    auto* mi = m.GetInfo();
                    if (!m.IsValid() || !method_metadata_readable(mi)) continue;
                    if (!first) j << ",";
                    first = false;
                    char ab[32] = {};
                    if (mi->methodPointer) snprintf(ab, sizeof(ab), "%llX", (unsigned long long)(uintptr_t)mi->methodPointer);
                    std::string ret_t = (type_metadata_readable(mi->return_type)) ? type_name(mi->return_type) : "?";
                    bool is_s = (mi->flags & 0x10) != 0;
                    j << "{\"name\":\"" << js_esc(reflect_safe_string(mi->name)) << "\",\"ret\":\"" << js_esc(ret_t) << "\",\"s\":" << (is_s ? "true" : "false") << ",\"static\":" << (is_s ? "true" : "false") << ",\"addr\":\"" << ab << "\",\"params\":[";
                    int pcount = (int)mi->parameters_count;
                    for (int i = 0; i < pcount; i++) {
                        if (i > 0) j << ",";
                        std::string pt = get_param_type_name(mi, i);
                        std::string pn = get_param_name(mi, i);
                        j << "{\"n\":\"" << js_esc(pn) << "\",\"t\":\"" << js_esc(pt) << "\"}";
                    }
                    j << "]}";
                } catch(...) {}
            }

            j << "],\"props\":[";
            first = true;
            for (auto& p : cls.GetProperties(false)) {
                try {
                    auto* pi = p._data;
                    if (!p.IsValid() || !reflect_property_readable(pi)) continue;
                    if (!first) j << ",";
                    first = false;
                    const auto pn = reflect_safe_string(pi->name);
                    std::string pt = (method_metadata_readable(pi->get) && type_metadata_readable(pi->get->return_type)) ? type_name(pi->get->return_type) : "?";
                    auto* accessor = pi->get ? pi->get : pi->set;
                    bool shared = accessor && method_metadata_readable(accessor) && (accessor->flags & 0x10);
                    auto it = backing.find("<"+pn+">k__BackingField");
                    bool backed = shared && it != backing.end();
                    j << "{\"name\":\"" << js_esc(pn) << "\",\"type\":\"" << js_esc(pt) << "\",\"g\":" << (pi->get ? "true" : "false") << ",\"s\":" << (pi->set ? "true" : "false") << ",\"static\":" << (shared ? "true" : "false") << ",\"val\":" << (backed ? it->second.dump(-1,' ',false,nlohmann::json::error_handler_t::replace) : "null") << ",\"backed\":" << (backed ? "true" : "false") << "}";
                } catch(...) {}
            }
            j << "],\"events\":[";
            first = true;
            const auto* events = reinterpret_cast<const EventInfo*>(r->events);
            if (events && is_readable_bytes(events, sizeof(EventInfo) * r->event_count)) {
                for (size_t i = 0; i < r->event_count; ++i) {
                    EventInfo event{};
                    if (!safe_copy_bytes(events + i, &event, sizeof(event))) break;
                    const auto name = reflect_safe_string(event.name);
                    if (name.empty()) continue;
                    if (!first) j << ",";
                    first = false;
                    j << "{\"name\":\"" << js_esc(name) << "\"}";
                }
            }
            j << "]}";
            return j.str();
        } catch(...) {
            return "{}";
        }
    }


    static bool is_valid_object(Il2CppObject* o) {
        return is_object_alive(o);
    }

    static std::string class_short_name(Il2CppClass* k) {
        if (!k || !is_valid_pointer(k) || !is_valid_pointer(k->name)) return "?";
        std::string n = k->name;
        auto bt = n.find('`');
        if (bt != std::string::npos) n = n.substr(0, bt);
        return n;
    }

    static std::string class_full_name(Il2CppClass* k) {
        if (!k || !is_valid_pointer(k) || !is_valid_pointer(k->name)) return "?";
        std::string n = k->name;
        if (k->namespaze && is_valid_pointer(k->namespaze) && k->namespaze[0] != '\0')
            n = std::string(k->namespaze) + "." + n;
        return n;
    }

    static bool class_inherits(Il2CppClass* k, const char* ns, const char* name) {
        int guard = 0;
        for (; k && is_valid_pointer(k) && guard < 32; k = k->parent, guard++) {
            if (!is_valid_pointer(k->name) || !is_valid_pointer(k->namespaze)) continue;
            if (strcmp(k->name, name) == 0 && strcmp(k->namespaze, ns) == 0) return true;
        }
        return false;
    }

    static bool is_string_object(Il2CppObject* o) {
        if (!o || !is_valid_pointer(o->klass) || !is_valid_pointer(o->klass->name)) return false;
        return strcmp(o->klass->name, "String") == 0 && is_valid_pointer(o->klass->namespaze) && strcmp(o->klass->namespaze, "System") == 0;
    }

    static std::string unity_object_name(Il2CppObject* o) {
        try {
            static Method<BNM::Structures::Mono::String*> gn(Class("UnityEngine", "Object").GetMethod("get_name"));
            if (gn.IsValid() && is_object_alive(o)) {
                auto* s = gn[o]();
                if (s) return s->str();
            }
        } catch(...) {}
        return "";
    }

    static uintptr_t object_game_object(Il2CppObject* o) {
        if (!is_valid_object(o)) return 0;
        try {
            if (class_inherits(o->klass, "UnityEngine", "GameObject")) return (uintptr_t)o;
            if (class_inherits(o->klass, "UnityEngine", "Component")) {
                static Method<Il2CppObject*> gg(Class("UnityEngine", "Component").GetMethod("get_gameObject"));
                if (gg.IsValid() && is_object_alive(o)) {
                    Il2CppObject* go = gg[o]();
                    if (go && is_valid_object(go)) return (uintptr_t)go;
                }
            }
        } catch(...) {}
        return 0;
    }

    struct collection_info {
        std::string kind;
        int count = 0;
        Il2CppObject* items = nullptr;
        Il2CppClass* elem_class = nullptr;
        bool listable = false;
    };

    static bool read_int_field(Il2CppObject* o, std::initializer_list<const char*> names, int& out) {
        Class c(o->klass);
        for (const char* n : names) {
            for (Class cur = c; cur.IsValid() && cur.GetClass(); cur = cur.GetParent()) {
                Field<int> f = cur.GetField(n);
                if (f.IsValid()) {
                    auto* field = f.GetInfo();
                    if (!field_metadata_readable(field) || (field->type->attrs & 0x10) ||
                        field->offset < (int)sizeof(Il2CppObject) || (size_t)field->offset + sizeof(out) > o->klass->instance_size) return false;
                    return safe_copy_bytes((uint8_t*)o+field->offset,&out,sizeof(out));
                }
            }
        }
        return false;
    }

    static bool read_ref_field(Il2CppObject* o, std::initializer_list<const char*> names, Il2CppObject*& out) {
        Class c(o->klass);
        for (const char* n : names) {
            for (Class cur = c; cur.IsValid() && cur.GetClass(); cur = cur.GetParent()) {
                Field<Il2CppObject*> f = cur.GetField(n);
                if (f.IsValid()) {
                    auto* field = f.GetInfo();
                    if (!field_metadata_readable(field) || (field->type->attrs & 0x10) ||
                        field->offset < (int)sizeof(Il2CppObject) || (size_t)field->offset + sizeof(out) > o->klass->instance_size) return false;
                    return safe_copy_bytes((uint8_t*)o+field->offset,&out,sizeof(out));
                }
            }
        }
        return false;
    }

    static int array_length(Il2CppObject* arr) {
        if (!arr || !is_readable(arr, 32)) return 0;
        auto* a = (Array<uint8_t>*)arr;
        int n = (int)a->capacity;
        if (n < 0 || n > 10000000) return 0;
        return n;
    }

    static bool get_collection_info(Il2CppObject* o, collection_info& ci) {
        ci = collection_info();
        if (!is_valid_object(o)) return false;
        Il2CppClass* k = o->klass;
        std::string n = k->name;
        try {
            if (n.size() > 2 && n.compare(n.size() - 2, 2, "[]") == 0 && k->element_class) {
                ci.kind = "Array";
                ci.items = o;
                ci.count = array_length(o);
                ci.elem_class = k->element_class;
                ci.listable = true;
                return true;
            }
            if (n.compare(0, 6, "List`1") == 0) {
                ci.kind = "List";
                read_int_field(o, {"_size", "size"}, ci.count);
                Il2CppObject* items = nullptr;
                read_ref_field(o, {"_items", "items"}, items);
                if (items && is_valid_object(items)) {
                    ci.items = items;
                    ci.elem_class = items->klass->element_class;
                }
                ci.listable = true;
                return true;
            }
            if (n.compare(0, 12, "Dictionary`2") == 0) {
                ci.kind = "Dictionary";
                int total = 0, freed = 0;
                if (read_int_field(o, {"_count"}, total)) {
                    read_int_field(o, {"_freeCount","freeCount"}, freed);
                    ci.count = total - freed;
                } else {
                    read_int_field(o, {"count"}, ci.count);
                    if (read_int_field(o, {"freeCount"}, freed)) ci.count -= freed;
                }
                ci.listable = true;
                return true;
            }
            static const char* count_only[][2] = {
                    {"HashSet`1", "HashSet"}, {"Queue`1", "Queue"}, {"Stack`1", "Stack"},
                    {"LinkedList`1", "LinkedList"}, {"SortedList`2", "SortedList"}, {"SortedDictionary`2", "SortedDictionary"}
            };
            for (auto& e : count_only) {
                if (n == e[0]) {
                    ci.kind = e[1];
                    read_int_field(o, {"_count", "m_count", "count", "_size", "size"}, ci.count);
                    return true;
                }
            }
        } catch(...) {}
        return false;
    }

    static std::string object_summary(Il2CppObject* o) {
        if (!is_valid_object(o)) return "";
        Il2CppClass* k = o->klass;
        try {
            if (is_string_object(o)) {
                auto* s = (BNM::Structures::Mono::String*)o;
                std::string v = s->str();
                if (v.size() > 80) v = v.substr(0, 80) + "...";
                return "\"" + v + "\"";
            }
            collection_info ci;
            if (get_collection_info(o, ci)) {
                std::string label;
                if (ci.kind == "Array") label = class_full_name(k);
                else {
                    label = ci.kind;
                    if (ci.elem_class) label += "<" + class_full_name(ci.elem_class) + ">";
                }
                return label + " [" + std::to_string(ci.count) + "]";
            }
            if (is_unity_object_instance(o)) {
                std::string nm = unity_object_name(o);
                std::string cn = class_short_name(k);
                return nm.empty() ? cn : nm + " (" + cn + ")";
            }
        } catch(...) {}
        return class_full_name(k);
    }

    static std::string object_ref_string(Il2CppObject* o) {
        if (!o || !is_valid_pointer(o)) return "0x0";
        char buf[32];
        snprintf(buf, sizeof(buf), "0x%llX", (unsigned long long)(uintptr_t)o);
        std::string sm = object_summary(o);
        if (sm.empty()) return buf;
        return std::string(buf) + " (" + sm + ")";
    }

    static std::string object_kind(Il2CppObject* o) {
        if (!is_valid_object(o)) return "invalid";
        if (is_string_object(o)) return "string";
        if (class_inherits(o->klass, "UnityEngine", "GameObject")) return "gameobject";
        if (class_inherits(o->klass, "UnityEngine", "Component")) return "component";
        collection_info ci;
        if (get_collection_info(o, ci)) return ci.listable ? "collection" : "counted";
        if (is_unity_object_instance(o)) return "unity_object";
        return "object";
    }

    static bool read_value_at(Il2CppClass* ec, uint8_t* p, std::string& out, Il2CppObject*& ref) {
        ref = nullptr;
        out = "?";
        if (!ec || !is_valid_pointer(ec) || !is_valid_pointer(ec->name)) return false;
        alignas(16) uint8_t bytes[16]{};
        size_t width = lua_type_storage_size(l_class_type(ec));
        if (!width || !safe_copy_bytes(p,bytes,std::min(width,sizeof(bytes)))) { out = "<unreadable>"; return false; }
        p = bytes;
        bool is_value = bnm_class_is_value_type(ec) || ec->enumtype;
        std::string nm = ec->name;
        char b[160];
        if (ec->enumtype) { out = snapshot_scalar(p,enum_underlying_kind(ec)).dump(); return out!="null"; }
        if (is_value) {
            if (nm == "Int32") out = std::to_string(*(int32_t*)p);
            else if (nm == "UInt32") out = std::to_string(*(uint32_t*)p);
            else if (nm == "Int64") out = std::to_string(*(int64_t*)p);
            else if (nm == "UInt64") out = std::to_string(*(uint64_t*)p);
            else if (nm == "Int16") out = std::to_string(*(int16_t*)p);
            else if (nm == "UInt16" || nm == "Char") out = std::to_string(*(uint16_t*)p);
            else if (nm == "Byte") out = std::to_string(*(uint8_t*)p);
            else if (nm == "SByte") out = std::to_string(*(int8_t*)p);
            else if (nm == "Boolean") out = (*(uint8_t*)p) ? "true" : "false";
            else if (nm == "IntPtr" || nm == "UIntPtr") { snprintf(b, sizeof(b), "0x%llX", (unsigned long long)*(uint64_t*)p); out = b; }
            else if (nm == "Single") { snprintf(b, sizeof(b), "%g", *(float*)p); out = b; }
            else if (nm == "Double") { snprintf(b, sizeof(b), "%g", *(double*)p); out = b; }
            else if (nm == "Vector3") { float* f = (float*)p; snprintf(b, sizeof(b), "[%g, %g, %g]", f[0], f[1], f[2]); out = b; }
            else if (nm == "Vector2") { float* f = (float*)p; snprintf(b, sizeof(b), "[%g, %g]", f[0], f[1]); out = b; }
            else if (nm == "Vector4" || nm == "Quaternion" || nm == "Color") { float* f = (float*)p; snprintf(b, sizeof(b), "[%g, %g, %g, %g]", f[0], f[1], f[2], f[3]); out = b; }
            else if (nm == "Vector3Int") { int32_t* f = (int32_t*)p; snprintf(b, sizeof(b), "[%d, %d, %d]", f[0], f[1], f[2]); out = b; }
            else if (nm == "Vector2Int") { int32_t* f = (int32_t*)p; snprintf(b, sizeof(b), "[%d, %d]", f[0], f[1]); out = b; }
            else out = "{" + class_full_name(ec) + "}";
            return true;
        }
        Il2CppObject* r = *(Il2CppObject**)p;
        ref = r;
        if (!r) { out = "null"; return true; }
        if (!is_valid_object(r)) { out = "<invalid>"; ref = nullptr; return false; }
        out = object_summary(r);
        return true;
    }

    static std::string collection_item_json(const std::string& label, Il2CppClass* ec, uint8_t* p) {
        std::string v;
        Il2CppObject* ref = nullptr;
        read_value_at(ec, p, v, ref);
        std::ostringstream j;
        j << "{\"i\":\"" << js_esc(label) << "\",\"t\":\"" << js_esc(class_full_name(ec)) << "\",\"v\":\"" << js_esc(v) << "\"";
        if (ref && is_valid_object(ref)) {
            char ab[32];
            snprintf(ab, sizeof(ab), "%llX", (unsigned long long)(uintptr_t)ref);
            j << ",\"addr\":\"" << ab << "\",\"kind\":\"" << object_kind(ref) << "\"";
        } else {
            j << ",\"addr\":\"\",\"kind\":\"value\"";
        }
        j << "}";
        return j.str();
    }

    static uint32_t array_stride(Il2CppObject* arr, Il2CppClass* ec) {
        uint32_t st = arr && arr->klass ? arr->klass->element_size : 0;
        if (st == 0 && ec) {
            bool is_value = bnm_class_is_value_type(ec) || ec->enumtype;
            st = is_value ? (ec->instance_size > sizeof(Il2CppObject) ? ec->instance_size - (uint32_t)sizeof(Il2CppObject) : 4) : (uint32_t)sizeof(void*);
        }
        return st;
    }

    static uint8_t* array_data(Il2CppObject* arr) {
        return (uint8_t*)((Array<uint8_t>*)arr)->m_Items;
    }

    static std::string dictionary_items_json(Il2CppObject* o, int count, int max_items, bool& truncated) {
        std::ostringstream j;
        bool first = true;
        int emitted = 0;
        Il2CppObject* entries = nullptr;
        if (read_ref_field(o, {"_entries", "entries"}, entries) && entries && is_valid_object(entries)) {
            Il2CppClass* ec = entries->klass->element_class;
            uint32_t stride = array_stride(entries, ec);
            int used = 0;
            if (!read_int_field(o, {"_count","count"}, used)) { truncated = count > 0; return {}; }
            int len = std::min(array_length(entries), used);
            truncated = count > max_items;
            int off_hash = -1, off_key = -1, off_val = -1, off_next = -1;
            bool signed_hash = false;
            Il2CppClass* kc = nullptr;
            Il2CppClass* vc = nullptr;
            int min_off = 1 << 30;
            Class ecl(ec);
            for (auto& f : ecl.GetFields(false)) {
                auto* fi = f.GetInfo();
                if (!f.IsValid() || !fi || !is_valid_pointer(fi) || !is_valid_pointer(fi->name) || !fi->type || (fi->type->attrs & 0x10)) continue;
                if ((int)fi->offset < min_off) min_off = (int)fi->offset;
            }
            int adj = min_off >= (int)sizeof(Il2CppObject) && min_off != (1 << 30) ? (int)sizeof(Il2CppObject) : 0;
            for (auto& f : ecl.GetFields(false)) {
                auto* fi = f.GetInfo();
                if (!f.IsValid() || !fi || !is_valid_pointer(fi) || !is_valid_pointer(fi->name) || !fi->type || (fi->type->attrs & 0x10)) continue;
                std::string fname = fi->name;
                Class fc(fi->type);
                if (fname == "hashCode") { off_hash = (int)fi->offset - adj; signed_hash = fi->type->type == IL2CPP_TYPE_I4; }
                else if (fname == "next") off_next = (int)fi->offset - adj;
                else if (fname == "key") { off_key = (int)fi->offset - adj; kc = fc.GetClass(); }
                else if (fname == "value") { off_val = (int)fi->offset - adj; vc = fc.GetClass(); }
            }
            if (off_key >= 0 && off_val >= 0 && kc && vc && stride > 0 && (size_t)off_key < stride && (size_t)off_val < stride) {
                uint8_t* base = array_data(entries);
                for (int i = 0; i < len; i++) {
                    if (emitted >= count) break;
                    if (emitted >= max_items) { truncated = true; break; }
                    uint8_t* e = base + (size_t)i * stride;
                    if (!is_readable(e, std::min<uint32_t>(stride, 64))) break;
                    int32_t marker = 0;
                    int marker_offset = signed_hash ? off_hash : off_next;
                    if (marker_offset < 0 || (size_t)marker_offset + sizeof(marker) > stride ||
                        !safe_copy_bytes(e + marker_offset,&marker,sizeof(marker))) { truncated = true; break; }
                    if (signed_hash ? marker < 0 : marker < -1) continue;
                    std::string kv;
                    Il2CppObject* kr = nullptr;
                    read_value_at(kc, e + off_key, kv, kr);
                    if (!first) j << ",";
                    first = false;
                    j << collection_item_json(kv, vc, e + off_val);
                    emitted++;
                }
            }
            if (emitted < count) truncated = true;
            return j.str();
        }
        Il2CppObject* key_slots = nullptr;
        Il2CppObject* val_slots = nullptr;
        Il2CppObject* link_slots = nullptr;
        int touched = 0;
        if (read_ref_field(o, {"keySlots"}, key_slots) && read_ref_field(o, {"valueSlots"}, val_slots) &&
            key_slots && val_slots && is_valid_object(key_slots) && is_valid_object(val_slots)) {
            read_ref_field(o, {"linkSlots"}, link_slots);
            read_int_field(o, {"touchedSlots"}, touched);
            Il2CppClass* kc = key_slots->klass->element_class;
            Il2CppClass* vc = val_slots->klass->element_class;
            uint32_t ks = array_stride(key_slots, kc), vs = array_stride(val_slots, vc);
            uint32_t ls = link_slots && is_valid_object(link_slots) ? array_stride(link_slots, link_slots->klass->element_class) : 0;
            int len = std::min(touched, std::min(array_length(key_slots), array_length(val_slots)));
            for (int i = 0; i < len && emitted < count; i++) {
                if (emitted >= max_items) { truncated = true; break; }
                if (ls >= 4) {
                    uint8_t* lp = array_data(link_slots) + (size_t)i * ls;
                    if (!is_readable(lp, 4)) break;
                    if ((*(uint32_t*)lp & 0x80000000u) == 0) continue;
                }
                std::string kv;
                Il2CppObject* kr = nullptr;
                read_value_at(kc, array_data(key_slots) + (size_t)i * ks, kv, kr);
                if (!first) j << ",";
                first = false;
                j << collection_item_json(kv, vc, array_data(val_slots) + (size_t)i * vs);
                emitted++;
            }
        }
        return j.str();
    }

    static std::string collection_json(uintptr_t addr) {
        attach_thread();
        Il2CppObject* o = (Il2CppObject*)addr;
        collection_info ci;
        if (!addr || !get_collection_info(o, ci)) return "{\"ok\":false,\"error\":\"Not a supported collection\"}";
        std::ostringstream j;
        const int max_items = 300;
        bool truncated = false;
        j << "{\"ok\":true,\"kind\":\"" << ci.kind << "\",\"type\":\"" << js_esc(class_full_name(o->klass)) << "\",\"count\":" << ci.count
          << ",\"elem\":\"" << js_esc(ci.elem_class ? class_full_name(ci.elem_class) : "") << "\",\"items\":[";
        try {
            if (ci.kind == "Dictionary") {
                j << dictionary_items_json(o, ci.count, max_items, truncated);
            } else if (ci.items && ci.elem_class) {
                int len = std::min(ci.count, array_length(ci.items));
                uint32_t stride = array_stride(ci.items, ci.elem_class);
                uint8_t* base = array_data(ci.items);
                bool first = true;
                for (int i = 0; i < len; i++) {
                    if (i >= max_items) { truncated = true; break; }
                    if (!first) j << ",";
                    first = false;
                    j << collection_item_json(std::to_string(i), ci.elem_class, base + (size_t)i * stride);
                }
            }
        } catch(...) {}
        j << "],\"truncated\":" << (truncated ? "true" : "false") << "}";
        return j.str();
    }

    static std::string object_info_json(uintptr_t addr, bool fields) {
        attach_thread();
        Il2CppObject* o = (Il2CppObject*)addr;
        if (!addr || !is_valid_object(o)) return R"({"ok":false,"error":"Object unavailable. Refresh instances."})";
        Il2CppClass* k = o->klass;
        std::string asm_name = (k->image && is_valid_pointer(k->image) && k->image->name && is_valid_pointer(k->image->name)) ? k->image->name : "";
        std::string ns = (k->namespaze && is_valid_pointer(k->namespaze)) ? k->namespaze : "";
        std::string nm = k->name;
        char ab[32];
        snprintf(ab, sizeof(ab), "%llX", (unsigned long long)addr);
        char gb[32] = {};
        uintptr_t go = object_game_object(o);
        if (go) snprintf(gb, sizeof(gb), "%llX", (unsigned long long)go);
        nlohmann::json info = {{"ok",true},{"addr",ab},{"kind",object_kind(o)},{"go",gb},{"asm",asm_name},{"ns",ns},{"cls",nm},{"summary",object_summary(o)}};
        if (fields) snapshot_members(info,o);
        return info.dump(-1,' ',false,nlohmann::json::error_handler_t::replace);
    }

    struct invoke_result { bool ok; std::string val, err; };

    static invoke_result invoke_method(const std::string& body) {
        attach_thread();
        invoke_result res = {false, "", ""};
        const auto request = nlohmann::json::parse(body,nullptr,false);
        if (!request.is_object()) return {false,"","Expected a JSON object with class and method."};
        auto a = ws_json_string(request,"asm"), ns = ws_json_string(request,"ns");
        auto cn = ws_json_string(request,"cls"), mn = ws_json_string(request,"method");
        bool is_static = request.contains("static") && (request["static"] == true || request["static"] == 1 ||
            request["static"] == "true" || request["static"] == "1");
        auto instance = ws_json_string(request,"instance");
        uintptr_t inst_addr = strtoull(instance.c_str(),nullptr,16);
        if (cn.empty() || mn.empty()) return {false,"","Supply cls and method from /api/class."};
        auto* klass = find_class_cached(ns.empty() ? cn : ns+"."+cn,a);
        if (!class_metadata_readable(klass)) return {false,"","Class unavailable. Check assembly and namespace."};
        if (!is_static) {
            auto* target = (Il2CppObject*)inst_addr;
            if (!is_object_alive(target)) return {false,"","Instance unavailable. Refresh instances."};
            bool valid = false;
            for (auto* owner = target->klass; class_metadata_readable(owner); owner = owner->parent)
                if (owner == klass) { valid = true; break; }
            if (!valid) return {false,"","Instance does not belong to this class. Refresh instances."};
        }
        std::vector<std::string> arg_t, arg_v, wanted;
        if (request.contains("args")) {
            if (!request["args"].is_array() || request["args"].size() > 64)
                return {false,"","Pass an args array of at most 64 typed values."};
            for (const auto& entry : request["args"]) {
                if (!entry.is_object() || !entry.contains("v") || ws_json_string(entry,"t").empty())
                    return {false,"","Each argument needs t (type) and v (value)."};
                arg_t.push_back(ws_json_string(entry,"t"));
                arg_v.push_back(entry["v"].is_string() ? ws_json_string(entry,"v") : entry["v"].dump());
                wanted.push_back(sig_normalize(arg_t.back()));
            }
        }
        MethodInfo* mi = nullptr;
        for (auto* candidate : find_candidates(klass,mn.c_str(),(int)wanted.size())) {
            if (candidate->is_generic || ((candidate->flags & 0x10) != 0) != is_static) continue;
            bool matches = true;
            for (size_t i = 0; i < wanted.size(); ++i) {
                auto name = get_param_type_name(candidate,i);
                if (sig_normalize(name) != wanted[i] || (arg_t[i].find('.') != std::string::npos && name != arg_t[i] &&
                    type_full_name(get_param_type(candidate,i)) != arg_t[i])) { matches = false; break; }
            }
            if (matches) { mi = candidate; break; }
        }
        if (!mi || !mi->methodPointer)
            return {false,"","No compiled non-generic overload. Check static, argument types and parameter count in /api/class."};
        for (size_t i = 0; i < arg_t.size(); ++i) {
            auto* type = get_param_type(mi,i);
            if (!type_metadata_readable(type) || type->byref || type->type == IL2CPP_TYPE_BYREF)
                return {false,"","Unsupported by-reference argument. Use a typed Lua method handle."};
            auto kind = kind_from_type(type);
            if (kind == value_kind::enumeration) kind = enum_underlying_kind(type);
            switch (kind) {
                case value_kind::int8: arg_t[i]="System.SByte"; break;
                case value_kind::uint8: arg_t[i]="System.Byte"; break;
                case value_kind::int16: arg_t[i]="System.Int16"; break;
                case value_kind::uint16: arg_t[i]="System.UInt16"; break;
                case value_kind::int32: arg_t[i]="System.Int32"; break;
                case value_kind::uint32: arg_t[i]="System.UInt32"; break;
                case value_kind::int64: arg_t[i]="System.Int64"; break;
                case value_kind::uint64: arg_t[i]="System.UInt64"; break;
                case value_kind::boolean: arg_t[i]="System.Boolean"; break;
                case value_kind::float32: arg_t[i]="System.Single"; break;
                case value_kind::float64: arg_t[i]="System.Double"; break;
                case value_kind::string: arg_t[i]="System.String"; break;
                case value_kind::object: arg_t[i]="reference"; break;
                default:
                    arg_t[i]=get_param_type_name(mi,i);
                    if (kind!=value_kind::vec2 && kind!=value_kind::vec3 && kind!=value_kind::vec4 && kind!=value_kind::color &&
                        arg_t[i]!="UnityEngine.Vector2Int" && arg_t[i]!="UnityEngine.Vector3Int")
                        return {false,"","Unsupported value type. Use new_struct and a Lua method handle."};
            }
        }
        std::vector<void*> runtime_args;
        std::vector<int32_t> vi;
        std::vector<uint32_t> vui;
        std::vector<int64_t> vi64;
        std::vector<uint64_t> vui64;
        std::vector<float> vf;
        std::vector<double> vd;
        std::vector<uint8_t> vb;
        std::vector<int8_t> vs8;
        std::vector<int16_t> vs16;
        std::vector<uint16_t> vus16;
        std::vector<Vector3> vv3;
        std::vector<Vector2> vv2;
        std::vector<Color> vc;
        std::vector<Vector4> vv4;
        std::vector<vector3_int> vv3i;
        std::vector<vector2_int> vv2i;
        std::vector<void*> vptrs;

        vi.reserve(arg_t.size());
        vui.reserve(arg_t.size());
        vi64.reserve(arg_t.size());
        vui64.reserve(arg_t.size());
        vf.reserve(arg_t.size());
        vd.reserve(arg_t.size());
        vb.reserve(arg_t.size());
        vs8.reserve(arg_t.size());
        vs16.reserve(arg_t.size());
        vus16.reserve(arg_t.size());
        vv3.reserve(arg_t.size());
        vv2.reserve(arg_t.size());
        vc.reserve(arg_t.size());
        vv4.reserve(arg_t.size());
        vv3i.reserve(arg_t.size());
        vv2i.reserve(arg_t.size());
        vptrs.reserve(arg_t.size());
        for (size_t i = 0; i < arg_t.size(); i++) {
            auto& t = arg_t[i]; auto& v = arg_v[i];
            if (t=="System.Int32"||t=="Int32"||t=="int") {
                vi.push_back(std::stoi(v.empty()?"0":v)); runtime_args.push_back(&vi.back());
            } else if (t=="System.UInt32"||t=="UInt32"||t=="uint") {
                vui.push_back((uint32_t)std::stoul(v.empty()?"0":v)); runtime_args.push_back(&vui.back());
            } else if (t=="System.Int64"||t=="Int64"||t=="long") {
                vi64.push_back(std::stoll(v.empty()?"0":v)); runtime_args.push_back(&vi64.back());
            } else if (t=="System.UInt64"||t=="UInt64"||t=="ulong") {
                vui64.push_back(std::stoull(v.empty()?"0":v)); runtime_args.push_back(&vui64.back());
            } else if (t=="System.Single"||t=="Single"||t=="float") {
                vf.push_back(std::stof(v.empty()?"0":v)); runtime_args.push_back(&vf.back());
            } else if (t=="System.Double"||t=="Double"||t=="double") {
                vd.push_back(std::stod(v.empty()?"0":v)); runtime_args.push_back(&vd.back());
            } else if (t=="System.Boolean"||t=="Boolean"||t=="bool") {
                vb.push_back((uint8_t)(v=="true"||v=="1"?1:0)); runtime_args.push_back(&vb.back());
            } else if (t=="System.Byte"||t=="Byte"||t=="byte") {
                vb.push_back((uint8_t)std::stoul(v.empty()?"0":v)); runtime_args.push_back(&vb.back());
            } else if (t=="System.SByte"||t=="SByte"||t=="sbyte") {
                vs8.push_back((int8_t)std::stoi(v.empty()?"0":v)); runtime_args.push_back(&vs8.back());
            } else if (t=="System.Int16"||t=="Int16"||t=="short") {
                vs16.push_back((int16_t)std::stoi(v.empty()?"0":v)); runtime_args.push_back(&vs16.back());
            } else if (t=="System.UInt16"||t=="UInt16"||t=="ushort") {
                vus16.push_back((uint16_t)std::stoul(v.empty()?"0":v)); runtime_args.push_back(&vus16.back());
            } else if (t=="UnityEngine.Vector3"||t=="Vector3") {
                float x=0,y=0,z=0; sscanf(v.c_str(),"[%f,%f,%f]",&x,&y,&z); vv3.push_back({x,y,z}); runtime_args.push_back(&vv3.back());
            } else if (t=="UnityEngine.Vector2"||t=="Vector2") {
                float x=0,y=0; sscanf(v.c_str(),"[%f,%f]",&x,&y); vv2.push_back({x,y}); runtime_args.push_back(&vv2.back());
            } else if (t=="UnityEngine.Vector3Int"||t=="Vector3Int") {
                int x=0,y=0,z=0; sscanf(v.c_str(),"[%d,%d,%d]",&x,&y,&z); vv3i.push_back({x,y,z}); runtime_args.push_back(&vv3i.back());
            } else if (t=="UnityEngine.Vector2Int"||t=="Vector2Int") {
                int x=0,y=0; sscanf(v.c_str(),"[%d,%d]",&x,&y); vv2i.push_back({x,y}); runtime_args.push_back(&vv2i.back());
            } else if (t=="UnityEngine.Color"||t=="Color") {
                float r=1,g=1,b=1,aa=1; sscanf(v.c_str(),"[%f,%f,%f,%f]",&r,&g,&b,&aa); vc.push_back({r,g,b,aa}); runtime_args.push_back(&vc.back());
            } else if (t=="UnityEngine.Vector4"||t=="Vector4"||t=="UnityEngine.Quaternion"||t=="Quaternion") {
                float x=0,y=0,z=0,w=0; sscanf(v.c_str(),"[%f,%f,%f,%f]",&x,&y,&z,&w); vv4.push_back({x,y,z,w}); runtime_args.push_back(&vv4.back());
            } else if (t=="System.String"||t=="String"||t=="string") {
                runtime_args.push_back(CreateMonoString(v));
            } else {
                uintptr_t ptr = (uintptr_t)strtoull(v.empty()?"0":v.c_str(), nullptr, 16);
                if (t!="reference") return {false,"","Unsupported argument layout. Check the signature."};
                if (ptr) {
                    auto* obj = (Il2CppObject*)ptr;
                    if (!is_object_alive(obj)) return {false,"","Invalid object argument. Refresh instances."};
                    Class param(get_param_type(mi,i));
                    bool fits = false;
                    for (auto* owner = obj->klass; class_metadata_readable(owner); owner=owner->parent)
                        if (param.IsValid() && param.GetClass()==owner) { fits=true; break; }
                    if (!fits) return {false,"","Object type mismatch. Pass an instance of the declared class."};
                } else if (!v.empty() && v!="0" && v!="0x0" && v!="null")
                    return {false,"","Expected a live hex address or null."};
                vptrs.push_back((void*)ptr);
                runtime_args.push_back(vptrs.back());
            }
        }

        void* inst = is_static ? nullptr : (void*)inst_addr;
        std::string rtn = (mi->return_type && is_valid_pointer(mi->return_type)) ? type_name(mi->return_type) : "?";
        std::ostringstream out;

        Il2CppException* exc = nullptr;
        void* ret = BNM::Internal::il2cppMethods.il2cpp_runtime_invoke(mi, inst, runtime_args.empty() ? nullptr : runtime_args.data(), &exc);

        if (exc) {
            BNM::Structures::Mono::String* exc_msg = nullptr;
            try {
                auto exc_cls = Class(((Il2CppObject*)exc)->klass);
                if (exc_cls.IsValid()) {
                    auto msg_method = exc_cls.GetMethod("get_Message", 0);
                    if (msg_method.IsValid()) {
                        auto* msg_mi = msg_method.GetInfo();
                        if (msg_mi && msg_mi->methodPointer) {
                            Il2CppException* inner = nullptr;
                            auto* msg_ret = (Il2CppObject*)BNM::Internal::il2cppMethods.il2cpp_runtime_invoke(msg_mi, exc, nullptr, &inner);
                            if (msg_ret && !inner) exc_msg = (BNM::Structures::Mono::String*)msg_ret;
                        }
                    }
                }
            } catch(...) {}
            res.err = exc_msg ? exc_msg->str() : "IL2CPP execution exception occurred";
            return res;
        }

        if (ret && kind_from_type(mi->return_type) == value_kind::enumeration) {
            auto value = snapshot_scalar((uint8_t*)ret + sizeof(Il2CppObject),enum_underlying_kind(mi->return_type));
            if (!value.is_number_integer()) return {false,"","Enum layout unavailable. Inspect the value__ field."};
            return {true,value.dump(),""};
        }
        if (rtn=="System.Void"||rtn=="Void"||rtn=="void"||rtn=="?") {
            out << "void";
        } else if (rtn=="System.Single"||rtn=="Single"||rtn=="float") {
            float v = ret ? *(float*)((uint8_t*)ret + sizeof(Il2CppObject)) : 0;
            out << v;
        } else if (rtn=="System.Double"||rtn=="Double"||rtn=="double") {
            double v = ret ? *(double*)((uint8_t*)ret + sizeof(Il2CppObject)) : 0;
            out << v;
        } else if (rtn=="System.Int32"||rtn=="Int32"||rtn=="int") {
            int v = ret ? *(int*)((uint8_t*)ret + sizeof(Il2CppObject)) : 0;
            out << v;
        } else if (rtn=="System.UInt32"||rtn=="UInt32"||rtn=="uint") {
            uint32_t v = ret ? *(uint32_t*)((uint8_t*)ret + sizeof(Il2CppObject)) : 0;
            out << v;
        } else if (rtn=="System.Int64"||rtn=="Int64"||rtn=="long") {
            int64_t v = ret ? *(int64_t*)((uint8_t*)ret + sizeof(Il2CppObject)) : 0;
            out << v;
        } else if (rtn=="System.UInt64"||rtn=="UInt64"||rtn=="ulong") {
            uint64_t v = ret ? *(uint64_t*)((uint8_t*)ret + sizeof(Il2CppObject)) : 0;
            out << v;
        } else if (rtn=="System.Boolean"||rtn=="Boolean"||rtn=="bool") {
            bool v = ret ? *(bool*)((uint8_t*)ret + sizeof(Il2CppObject)) : false;
            out << (v?"true":"false");
        } else if (rtn=="System.Byte"||rtn=="Byte"||rtn=="byte") {
            uint8_t v = ret ? *(uint8_t*)((uint8_t*)ret + sizeof(Il2CppObject)) : 0;
            out << (int)v;
        } else if (rtn=="System.SByte"||rtn=="SByte"||rtn=="sbyte") {
            int8_t v = ret ? *(int8_t*)((uint8_t*)ret + sizeof(Il2CppObject)) : 0;
            out << (int)v;
        } else if (rtn=="UnityEngine.Vector3"||rtn=="Vector3") {
            Vector3 v = ret ? *(Vector3*)((uint8_t*)ret + sizeof(Il2CppObject)) : Vector3{0,0,0};
            char buf[128]; snprintf(buf,sizeof(buf),"[%.4f, %.4f, %.4f]",v.x,v.y,v.z); out<<buf;
        } else if (rtn=="UnityEngine.Vector2"||rtn=="Vector2") {
            Vector2 v = ret ? *(Vector2*)((uint8_t*)ret + sizeof(Il2CppObject)) : Vector2{0,0};
            char buf[128]; snprintf(buf,sizeof(buf),"[%.4f, %.4f]",v.x,v.y); out<<buf;
        } else if (rtn=="UnityEngine.Color"||rtn=="Color") {
            Color v = ret ? *(Color*)((uint8_t*)ret + sizeof(Il2CppObject)) : Color{0,0,0,0};
            char buf[128]; snprintf(buf,sizeof(buf),"[%.4f, %.4f, %.4f, %.4f]",v.r,v.g,v.b,v.a); out<<buf;
        } else if (rtn=="System.String"||rtn=="String"||rtn=="string") {
            auto* s = (BNM::Structures::Mono::String*)ret;
            out << (s ? s->str() : "null");
        } else {
            if (!ret) out << "null";
            else out << rtn << " @ " << object_ref_string((Il2CppObject*)ret);
        }
        res.ok = true; res.val = out.str();
        return res;
    }

    static std::string instances_json(const std::string& a, const std::string& ns, const std::string& cn, bool include_inactive) {
        attach_thread();
        if (cn.empty()) return "{\"instances\":[]}";
        std::string full = ns.empty() ? cn : ns + "." + cn;
        std::string a_no_ext = assembly_file_name(a);
        auto dp = a_no_ext.find(".dll");
        if (dp != std::string::npos) a_no_ext = a_no_ext.substr(0, dp);

        Il2CppObject* st = sys_type_of(full + ", " + a_no_ext);
        if (!st && a.empty()) st = sys_type_of(full);
        if (!st) {
            Class c(find_class_cached(full,a));
            if (c.IsValid()) st = (Il2CppObject*)c.GetMonoType();
        }
        if (!st) return "{\"instances\":[],\"error\":\"Class not found / System.Type missing\"}";

        auto fm = find_objs_method();
        if (!fm.IsValid()) return "{\"instances\":[],\"error\":\"FindObjectsOfType missing\"}";

        std::ostringstream j;
        j << "{\"instances\":[";
        try {
            Array<Il2CppObject*>* arr = nullptr;
            if (include_inactive) {
                auto fm_inactive = find_objs_method_inactive();
                if (fm_inactive.IsValid()) {
                    try { arr = Method<Array<Il2CppObject*>*>(fm_inactive)(st, true); } catch(...) { arr = nullptr; }
                }
            }
            if (!arr) arr = Method<Array<Il2CppObject*>*>(fm)(st);
            if (arr && arr->capacity > 0) {
                bool first = true;
                Method<BNM::Structures::Mono::String*> gn(Class("UnityEngine","Object").GetMethod("get_name"));
                for (decltype(arr->capacity) i = 0; i < arr->capacity; i++) {
                    Il2CppObject* obj = arr->m_Items[i];
                    if (!obj || !is_valid_pointer(obj) || !is_readable(obj, 0x18)) continue;
                    if (!is_object_alive(obj)) continue;
                    if (!first) j << ",";
                    first = false;
                    std::string name = cn;
                    if (is_unity_object_instance(obj) && gn.IsValid()) {
                        auto* s = gn[obj]();
                        if (s) name = s->str();
                    }
                    char addr[32]; snprintf(addr, sizeof(addr), "%llX", (unsigned long long)(uintptr_t)obj);
                    j << "{\"addr\":\"" << addr << "\",\"name\":\"" << js_esc(name) << "\"}";
                }
            }
        } catch(...) {}
        j << "]}";
        return j.str();
    }

    static std::string find_instances_json(const std::string& type_name) {
        attach_thread();
        if (type_name.empty()) return "{\"instances\":[]}";

        std::string clean_type = type_name;
        if (clean_type.back() == '*') clean_type.pop_back();
        while (!clean_type.empty() && (clean_type.back() == ' ' || clean_type.back() == '&')) clean_type.pop_back();

        if (clean_type == "UnityEngine.GameObject" || clean_type == "GameObject") {
            auto fm = find_objs_method();
            if (!fm.IsValid()) return "{\"instances\":[]}";
            Il2CppObject* st = sys_type_of("UnityEngine.GameObject, UnityEngine.CoreModule");
            if (!st) st = sys_type_of("UnityEngine.GameObject, UnityEngine");
            if (!st) st = sys_type_of("UnityEngine.GameObject");
            if (!st) return "{\"instances\":[]}";
            Method<BNM::Structures::Mono::String*> gn(Class("UnityEngine","Object").GetMethod("get_name"));
            Method<bool> ga(Class("UnityEngine","GameObject").GetMethod("get_activeSelf"));
            std::ostringstream j;
            j << "{\"instances\":[";
            bool first = true;
            try {
                auto* arr = Method<Array<Il2CppObject*>*>(fm)(st);
                if (arr && arr->capacity > 0) {
                    for (decltype(arr->capacity) i = 0; i < arr->capacity; i++) {
                        Il2CppObject* go = arr->m_Items[i];
                        if (!go || !is_valid_pointer(go)) continue;
                        std::string name = "GameObject";
                        bool active = true;
                        if (gn.IsValid()) { auto* s = gn[go](); if (s) name = s->str(); }
                        if (ga.IsValid()) active = ga[go]();
                        if (!first) j << ","; first = false;
                        char addr[32]; snprintf(addr, sizeof(addr), "%llX", (unsigned long long)(uintptr_t)go);
                        j << "{\"addr\":\"" << addr << "\",\"name\":\"" << js_esc(name) << "\",\"active\":" << (active ? "true" : "false") << "}";
                    }
                }
            } catch(...) {}
            j << "]}";
            return j.str();
        }

        if (clean_type == "UnityEngine.Transform" || clean_type == "Transform" || clean_type == "UnityEngine.RectTransform" || clean_type == "RectTransform") {
            auto fm = find_objs_method();
            if (!fm.IsValid()) return "{\"instances\":[]}";
            Il2CppObject* st = sys_type_of("UnityEngine.Transform, UnityEngine.CoreModule");
            if (!st) st = sys_type_of("UnityEngine.Transform, UnityEngine");
            if (!st) st = sys_type_of("UnityEngine.Transform");
            if (!st) return "{\"instances\":[]}";
            Method<Il2CppObject*> cg(Class("UnityEngine","Component").GetMethod("get_gameObject"));
            Method<BNM::Structures::Mono::String*> gn(Class("UnityEngine","Object").GetMethod("get_name"));
            std::ostringstream j;
            j << "{\"instances\":[";
            bool first = true;
            try {
                auto* arr = Method<Array<Il2CppObject*>*>(fm)(st);
                if (arr && arr->capacity > 0) {
                    for (decltype(arr->capacity) i = 0; i < arr->capacity; i++) {
                        Il2CppObject* tr = arr->m_Items[i];
                        if (!tr || !is_valid_pointer(tr)) continue;
                        std::string name = "Transform";
                        if (cg.IsValid()) {
                            Il2CppObject* go = cg[tr]();
                            if (go && is_valid_pointer(go) && gn.IsValid()) { auto* s = gn[go](); if (s) name = s->str() + " (Transform)"; }
                        }
                        if (!first) j << ","; first = false;
                        char addr[32]; snprintf(addr, sizeof(addr), "%llX", (unsigned long long)(uintptr_t)tr);
                        j << "{\"addr\":\"" << addr << "\",\"name\":\"" << js_esc(name) << "\",\"active\":true}";
                    }
                }
            } catch(...) {}
            j << "]}";
            return j.str();
        }

        Il2CppObject* st = sys_type_of(clean_type + ", UnityEngine.CoreModule");
        if (!st) st = sys_type_of(clean_type + ", UnityEngine.PhysicsModule");
        if (!st) st = sys_type_of(clean_type + ", UnityEngine.UI");
        if (!st) st = sys_type_of(clean_type + ", UnityEngine");
        if (!st) st = sys_type_of(clean_type + ", Assembly-CSharp");
        if (!st) st = sys_type_of(clean_type);
        if (!st) {
            for (auto& img : Image::GetImages()) {
                if (!img.IsValid()) continue;
                for (auto& cls : img.GetClasses(false)) {
                    auto* r = cls.GetClass();
                    if (!r || !is_valid_pointer(r) || !r->name || !is_valid_pointer(r->name)) continue;
                    std::string full = (r->namespaze && is_valid_pointer(r->namespaze) && r->namespaze[0]) ? std::string(r->namespaze) + "." + r->name : r->name;
                    if (full == clean_type || std::string(r->name) == clean_type) {
                        st = (Il2CppObject*)cls.GetMonoType();
                        break;
                    }
                }
                if (st) break;
            }
        }

        if (!st) return "{\"instances\":[]}";

        auto fm = find_objs_method();
        if (!fm.IsValid()) return "{\"instances\":[]}";

        std::ostringstream j;
        j << "{\"instances\":[";
        bool first = true;
        try {
            auto* arr = Method<Array<Il2CppObject*>*>(fm)(st);
            if (arr && arr->capacity > 0) {
                Method<BNM::Structures::Mono::String*> gn(Class("UnityEngine","Object").GetMethod("get_name"));
                Method<Il2CppObject*> cg(Class("UnityEngine","Component").GetMethod("get_gameObject"));
                for (decltype(arr->capacity) i = 0; i < arr->capacity; i++) {
                    Il2CppObject* obj = arr->m_Items[i];
                    if (!obj || !is_valid_pointer(obj)) continue;
                    std::string name = clean_type;
                    if (is_unity_object_instance(obj) && gn.IsValid()) {
                        auto* s = gn[obj]();
                        if (s) name = s->str();
                    }
                    if (cg.IsValid()) {
                        try {
                            Il2CppObject* go = cg[obj]();
                            if (go && is_valid_pointer(go) && gn.IsValid()) {
                                auto* s = gn[go]();
                                if (s) name = s->str() + " (" + clean_type + ")";
                            }
                        } catch(...) {}
                    }
                    if (!first) j << ","; first = false;
                    char addr[32]; snprintf(addr, sizeof(addr), "%llX", (unsigned long long)(uintptr_t)obj);
                    j << "{\"addr\":\"" << addr << "\",\"name\":\"" << js_esc(name) << "\",\"active\":true}";
                }
            }
        } catch(...) {}
        j << "]}";
        return j.str();
    }

    static std::mutex g_scene_cache_mutex;
    static std::string g_scene_cache;
    static double g_scene_cache_updated = 0.0;
    static uint64_t g_scene_revision = 1;

    static void invalidate_scene_cache() {
        std::lock_guard<std::mutex> lock(g_scene_cache_mutex);
        g_scene_cache.clear();
        g_scene_cache_updated = 0.0;
        ++g_scene_revision;
    }

    static uint64_t scene_cache_revision() {
        std::lock_guard<std::mutex> lock(g_scene_cache_mutex);
        return g_scene_revision;
    }

    static std::mutex g_scene_registry_mutex;
    static std::unordered_set<uintptr_t> g_scene_registry;
    static bool g_scene_registry_ready = false;

    static bool scene_registry_contains(uintptr_t address) {
        if (!address) return false;
        std::lock_guard<std::mutex> lock(g_scene_registry_mutex);
        return g_scene_registry_ready && g_scene_registry.find(address) != g_scene_registry.end();
    }

    static bool scene_object_is_registered(Il2CppObject* object) {
        if (!object || !is_object_alive(object)) return false;
        Il2CppObject object_snapshot{};
        if (!safe_copy_bytes(object, &object_snapshot, sizeof(object_snapshot)) || !object_snapshot.klass) return false;
        if (il2cpp_class_has_base(object_snapshot.klass, "UnityEngine", "GameObject"))
            return scene_registry_contains((uintptr_t)object);
        if (!il2cpp_class_has_base(object_snapshot.klass, "UnityEngine", "Component")) return false;
        static Method<Il2CppObject*> get_game_object(Class("UnityEngine", "Component").GetMethod("get_gameObject", 0));
        if (!method_has_pointer(get_game_object)) return false;
        try {
            Il2CppObject* game_object = get_game_object[object]();
            return game_object && is_object_alive(game_object) && scene_registry_contains((uintptr_t)game_object);
        } catch (...) {
            return false;
        }
    }

    static void scene_registry_invalidate() {
        std::lock_guard<std::mutex> lock(g_scene_registry_mutex);
        g_scene_registry.clear();
        g_scene_registry_ready = false;
    }

    static void scene_registry_publish(std::unordered_set<uintptr_t>&& fresh) {
        std::lock_guard<std::mutex> lock(g_scene_registry_mutex);
        g_scene_registry.swap(fresh);
        g_scene_registry_ready = true;
    }

    static bool scene_registry_ready() {
        std::lock_guard<std::mutex> lock(g_scene_registry_mutex);
        return g_scene_registry_ready;
    }

    static bool is_protected_unity_object(int scene_handle, int hide_flags) {
        return scene_handle == 0 || (hide_flags & (4 | 16 | 32)) != 0;
    }

    static std::string scene_json(bool force_refresh = false) {
        attach_thread();
        {
            std::lock_guard<std::mutex> lock(g_scene_cache_mutex);
            if (!force_refresh && !g_scene_cache.empty() && now_seconds() - g_scene_cache_updated < 8.0) {
                LOGD("[Scene] Cache hit bytes=%zu age=%.3f", g_scene_cache.size(), now_seconds() - g_scene_cache_updated);
                return g_scene_cache;
            }
        }

        Il2CppObject* game_object_type = sys_type_of("UnityEngine.GameObject, UnityEngine.CoreModule");
        if (!game_object_type) game_object_type = sys_type_of("UnityEngine.GameObject, UnityEngine");
        if (!game_object_type) game_object_type = sys_type_of("UnityEngine.GameObject");
        if (!game_object_type) {
            LOGE("[Scene] Could not resolve System.Type for UnityEngine.GameObject");
            return "{\"error\":\"Could not resolve System.Type for UnityEngine.GameObject\"}";
        }

        MethodBase resources_find_all = find_resources_objects_all_method();
        Array<Il2CppObject*>* all_objects = nullptr;
        std::vector<Il2CppObject*> scene_objects;
        bool scene_enumeration_valid = false;
        if (resources_find_all.IsValid() && method_has_pointer(resources_find_all)) {
            try {
                all_objects = Method<Array<Il2CppObject*>*>(resources_find_all)(game_object_type);
                if (scene_copy_object_array(all_objects, scene_objects)) {
                    scene_enumeration_valid = true;
                    LOGD("[Scene] Resources.FindObjectsOfTypeAll array=%p count=%zu", all_objects, scene_objects.size());
                } else {
                    LOGW("[Scene] Resources.FindObjectsOfTypeAll returned an invalid or unreadable array");
                }
            } catch(...) {
                LOGE("[Scene] Resources.FindObjectsOfTypeAll invocation failed");
                all_objects = nullptr;
                scene_objects.clear();
            }
        } else {
            LOGW("[Scene] Resources.FindObjectsOfTypeAll(Type) not resolved");
        }

        bool using_resources = !scene_objects.empty();
        if (!using_resources) {
            LOGW("[Scene] Resources.FindObjectsOfTypeAll unavailable or empty; falling back to Object.FindObjectsOfType");
            all_objects = nullptr;
            MethodBase find_inactive = find_objs_method_inactive();
            if (!find_inactive.IsValid() || !method_has_pointer(find_inactive)) find_inactive = find_objs_method();
            if (find_inactive.IsValid() && method_has_pointer(find_inactive)) {
                try {
                    auto* info = find_inactive.GetInfo();
                    if (info && info->parameters_count == 2)
                        all_objects = Method<Array<Il2CppObject*>*>(find_inactive)(game_object_type, true);
                    else
                        all_objects = Method<Array<Il2CppObject*>*>(find_inactive)(game_object_type);
                    if (!scene_copy_object_array(all_objects, scene_objects)) {
                        LOGE("[Scene] FindObjectsOfType returned an invalid or unreadable array");
                        all_objects = nullptr;
                    } else {
                        scene_enumeration_valid = true;
                    }
                } catch(...) {
                    LOGE("[Scene] FindObjectsOfType fallback invocation failed");
                    all_objects = nullptr;
                    scene_objects.clear();
                }
            }
        }
        if (!scene_enumeration_valid) {
            LOGE("[Scene] No usable Unity GameObject enumeration method or array was available");
            return "{\"error\":\"Unity GameObject enumeration is unavailable\"}";
        }

        Method<BNM::Structures::Mono::String*> get_name(Class("UnityEngine", "Object").GetMethod("get_name", 0));
        Method<bool> get_active(Class("UnityEngine", "GameObject").GetMethod("get_activeSelf", 0));
        Method<Il2CppObject*> get_transform(Class("UnityEngine", "GameObject").GetMethod("get_transform", 0));
        Method<Il2CppObject*> get_parent(Class("UnityEngine", "Transform").GetMethod("get_parent", 0));
        Method<Il2CppObject*> get_game_object(Class("UnityEngine", "Component").GetMethod("get_gameObject", 0));
        Method<BNM::UnityEngine::SceneManagement::Scene> get_scene(Class("UnityEngine", "GameObject").GetMethod("get_scene", 0));
        Method<int> get_hide_flags(Class("UnityEngine", "Object").GetMethod("get_hideFlags", 0));

        bool scene_filter_available = false;
        if (method_has_pointer(get_scene)) {
            size_t inspected = 0;
            for (Il2CppObject* candidate : scene_objects) {
                if (++inspected > 256) break;
                if (!candidate || !is_valid_pointer(candidate) || !is_readable_bytes(candidate, sizeof(Il2CppObject))) continue;
                Il2CppClass* candidate_class = nullptr;
                if (!safe_copy_bytes(candidate, &candidate_class, sizeof(candidate_class)) || !class_metadata_readable(candidate_class)) continue;
                if (!il2cpp_class_has_base(candidate_class, "UnityEngine", "GameObject") || !unity_object_alive(candidate)) continue;
                try {
                    if (get_scene[candidate]().m_Handle != 0) {
                        scene_filter_available = true;
                        break;
                    }
                } catch (...) {
                }
            }
        }
        if (!scene_filter_available)
            LOGW("[Scene] Scene handle filtering disabled because no valid loaded-scene handle was found");

        std::ostringstream json;
        json << "[";
        size_t emitted = 0;
        size_t excluded = 0;
        size_t hidden_without_scene = 0;
        std::unordered_set<uintptr_t> fresh_registry;
        try {
            if (!scene_objects.empty()) {
                bool first = true;
                for (Il2CppObject* go : scene_objects) {
                    if (!go || !is_valid_pointer(go) || !is_readable_bytes(go, sizeof(Il2CppObject))) continue;
                    Il2CppClass* go_class = nullptr;
                    if (!safe_copy_bytes(go, &go_class, sizeof(go_class)) || !class_metadata_readable(go_class)) continue;
                    if (!il2cpp_class_has_base(go_class, "UnityEngine", "GameObject")) continue;
                    if (!unity_object_alive(go)) continue;

                    bool scene_valid = !scene_filter_available;
                    bool scene_query_available = scene_filter_available;
                    int hide_flags = 0;
                    if (scene_query_available) {
                        try {
                            auto scene = get_scene[go]();
                            scene_valid = scene.m_Handle != 0;
                        } catch(...) {
                            scene_query_available = false;
                            scene_valid = true;
                        }
                    }
                    if (method_has_pointer(get_hide_flags)) {
                        try { hide_flags = get_hide_flags[go](); } catch(...) {}
                    }
                    bool hidden_runtime_object = hide_flags != 0;
                    std::string name = "Unknown";
                    bool active = false;
                    if (method_has_pointer(get_name)) {
                        auto* value = get_name[go]();
                        if (value && is_valid_pointer(value)) safe_managed_string_to_utf8(value, name);
                    }
                    if (method_has_pointer(get_active)) active = get_active[go]();

                    bool diagnostic_name = name.find("BloodMoon") != std::string::npos ||
                                           name.find("Bloodmoon") != std::string::npos ||
                                           name.find("Beam") != std::string::npos ||
                                           name.find("OfflineVRRig") != std::string::npos;
                    if (diagnostic_name) {
                        LOGD("[Scene] Target name=%s addr=%p sceneValid=%d hideFlags=0x%X activeSelf=%d",
                             name.c_str(), go, scene_valid ? 1 : 0, hide_flags, active ? 1 : 0);
                    }
                    if (scene_filter_available && scene_query_available && !scene_valid && !hidden_runtime_object) {
                        if (diagnostic_name)
                            LOGW("[Scene] Target excluded from tree name=%s addr=%p sceneValid=0 hideFlags=0x%X",
                                 name.c_str(), go, hide_flags);
                        ++excluded;
                        continue;
                    }
                    if (scene_filter_available && !scene_valid) ++hidden_without_scene;

                    uintptr_t parent_addr = 0;
                    if (method_has_pointer(get_transform) && method_has_pointer(get_parent) && method_has_pointer(get_game_object)) {
                        Il2CppObject* transform = get_transform[go]();
                        if (transform && is_valid_pointer(transform) && is_readable_bytes(transform, sizeof(Il2CppObject))) {
                            Il2CppObject* parent_transform = get_parent[transform]();
                            if (parent_transform && is_valid_pointer(parent_transform) && is_readable_bytes(parent_transform, sizeof(Il2CppObject))) {
                                Il2CppObject* parent_go = get_game_object[parent_transform]();
                                if (parent_go && is_valid_pointer(parent_go) && is_readable_bytes(parent_go, sizeof(Il2CppObject))) parent_addr = (uintptr_t)parent_go;
                            }
                        }
                    }

                    fresh_registry.insert((uintptr_t)go);
                    if (!first) json << ",";
                    first = false;
                    json << "{\"addr\":\"" << std::hex << (uintptr_t)go
                         << "\",\"name\":\"" << js_esc(name)
                         << "\",\"active\":" << (active ? "true" : "false")
                         << ",\"parent\":\"" << std::hex << parent_addr
                         << "\",\"hidden\":" << (!scene_valid ? "true" : "false") << "}";
                    ++emitted;
                }
            }
        } catch(...) {
            LOGE("[Scene] Failed while serializing GameObjects");
        }
        json << "]";
        std::string result = json.str();
        scene_registry_publish(std::move(fresh_registry));
        {
            std::lock_guard<std::mutex> lock(g_scene_cache_mutex);
            if (g_scene_cache != result) ++g_scene_revision;
            g_scene_cache = result;
            g_scene_cache_updated = now_seconds();
        }
        LOGD("[Scene] Enumeration source=%s total=%zu emitted=%zu hiddenNoScene=%zu excluded=%zu bytes=%zu",
             using_resources ? "Resources.FindObjectsOfTypeAll" : "FindObjectsOfType",
             scene_objects.size(), emitted, hidden_without_scene, excluded, result.size());
        return result;
    }

    static std::string read_field_raw(const std::string& ft, Class& cls, Il2CppObject* inst, const std::string& name, MethodBase* getter, bool is_static, bool& ok, const Il2CppType* tp = nullptr) {
        ok = false;
        if (!is_static && (!inst || !is_valid_pointer(inst))) return "";
        if (getter) {
            auto* info = getter->GetInfo();
            if (!info || !is_valid_pointer(info) || !info->methodPointer ||
                !is_valid_pointer((const void*)info->methodPointer)) return "";
        }
        try {
            if (ft=="System.Single"||ft=="Single"||ft=="float") {
                float v = 0;
                if (getter) { Method<float> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<float> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.Double"||ft=="Double"||ft=="double") {
                double v = 0;
                if (getter) { Method<double> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<double> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.Int32"||ft=="Int32"||ft=="int") {
                int v = 0;
                if (getter) { Method<int> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.UInt32"||ft=="UInt32"||ft=="uint") {
                uint32_t v = 0;
                if (getter) { Method<uint32_t> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<uint32_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.Int64"||ft=="Int64"||ft=="long") {
                int64_t v = 0;
                if (getter) { Method<int64_t> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<int64_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.UInt64"||ft=="UInt64"||ft=="ulong") {
                uint64_t v = 0;
                if (getter) { Method<uint64_t> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<uint64_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.Int16"||ft=="Int16"||ft=="short") {
                int16_t v = 0;
                if (getter) { Method<int16_t> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<int16_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.UInt16"||ft=="UInt16"||ft=="ushort") {
                uint16_t v = 0;
                if (getter) { Method<uint16_t> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<uint16_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.Byte"||ft=="Byte"||ft=="byte") {
                uint8_t v = 0;
                if (getter) { Method<uint8_t> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<uint8_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.SByte"||ft=="SByte"||ft=="sbyte") {
                int8_t v = 0;
                if (getter) { Method<int8_t> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<int8_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="System.Boolean"||ft=="Boolean"||ft=="bool") {
                bool v = false;
                if (getter) { Method<bool> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<bool> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return v ? "true" : "false";
            } else if (ft=="System.String"||ft=="String"||ft=="string") {
                BNM::Structures::Mono::String* s = nullptr;
                if (getter) { Method<BNM::Structures::Mono::String*> m(*getter); if(!is_static) m.SetInstance(inst); s = m(); }
                else { Field<BNM::Structures::Mono::String*> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);s=f();} }
                ok = true; return s ? "\"" + js_esc(s->str()) + "\"" : "\"\"";
            } else if (ft=="UnityEngine.Vector3"||ft=="Vector3") {
                Vector3 v = {0,0,0};
                if (getter) { Method<Vector3> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<Vector3> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return "[" + std::to_string(v.x) + "," + std::to_string(v.y) + "," + std::to_string(v.z) + "]";
            } else if (ft=="UnityEngine.Color"||ft=="Color") {
                Color c = {0,0,0,0};
                if (getter) { Method<Color> m(*getter); if(!is_static) m.SetInstance(inst); c = m(); }
                else { Field<Color> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);c=f();} }
                ok = true; return "[" + std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "," + std::to_string(c.a) + "]";
            } else if (ft=="UnityEngine.Vector2"||ft=="Vector2") {
                Vector2 v = {0,0};
                if (getter) { Method<Vector2> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<Vector2> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return "[" + std::to_string(v.x) + "," + std::to_string(v.y) + "]";
            } else if (ft=="UnityEngine.Vector4"||ft=="Vector4"||ft=="UnityEngine.Quaternion"||ft=="Quaternion") {
                Vector4 v = {0,0,0,0};
                if (getter) { Method<Vector4> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<Vector4> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::string("{\"x\":") + std::to_string(v.x) + ",\"y\":" + std::to_string(v.y) + ",\"z\":" + std::to_string(v.z) + ",\"w\":" + std::to_string(v.w) + "}";
            } else if (ft=="UnityEngine.LayerMask"||ft=="LayerMask") {
                int v = 0;
                if (getter) { Method<int> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return std::to_string(v);
            } else if (ft=="UnityEngine.Rect"||ft=="Rect") {
                Rect v = {0,0,0,0};
                if (getter) { Method<Rect> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<Rect> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true;
                return std::string("{\"x\":") + std::to_string(v.x) + ",\"y\":" + std::to_string(v.y) + ",\"w\":" + std::to_string(v.w) + ",\"h\":" + std::to_string(v.h) + "}";
            } else if (ft=="UnityEngine.Vector3Int"||ft=="Vector3Int") {
                vector3_int v = {0,0,0};
                if (getter) { Method<vector3_int> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<vector3_int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return "[" + std::to_string(v.x) + "," + std::to_string(v.y) + "," + std::to_string(v.z) + "]";
            } else if (ft=="UnityEngine.Vector2Int"||ft=="Vector2Int") {
                vector2_int v = {0,0};
                if (getter) { Method<vector2_int> m(*getter); if(!is_static) m.SetInstance(inst); v = m(); }
                else { Field<vector2_int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);v=f();} }
                ok = true; return "[" + std::to_string(v.x) + "," + std::to_string(v.y) + "]";
            } else {
                if (tp && is_valid_pointer(tp) && bnm_type_is_value_type(tp)) {
                    Class tc(tp);
                    auto* tk = tc.IsValid() ? tc.GetClass() : nullptr;
                    if (tk && tk->enumtype) {
                        int ev = 0;
                        if (getter) { Method<int> m(*getter); if(!is_static) m.SetInstance(inst); ev = m(); }
                        else { Field<int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);ev=f();} }
                        ok = true;
                        return std::to_string(ev);
                    }
                    return "";
                }
                Il2CppObject* obj_val = nullptr;
                if (getter) {
                    Method<Il2CppObject*> m(*getter);
                    if (!is_static) m.SetInstance(inst);
                    obj_val = m();
                } else {
                    Field<Il2CppObject*> f = cls.GetField(name.c_str());
                    if (f.IsValid()) {
                        if (!is_static) f.SetInstance(inst);
                        obj_val = f();
                    }
                }
                ok = true;
                if (!obj_val || !is_valid_pointer(obj_val)) return "\"0x0\"";
                return "\"" + js_esc(object_ref_string(obj_val)) + "\"";
            }
        } catch(...) {}
        return "";
    }

    static std::string sanitize_json_numbers(const std::string& in) {
        std::string out;
        out.reserve(in.size());
        bool in_str = false;
        for (size_t i = 0; i < in.size(); i++) {
            char c = in[i];
            if (in_str) {
                out += c;
                if (c == '\\' && i + 1 < in.size()) out += in[++i];
                else if (c == '"') in_str = false;
                continue;
            }
            if (c == '"') {
                in_str = true;
                out += c;
                continue;
            }
            if (in.compare(i, 4, "-nan") == 0) { out += '0'; i += 3; continue; }
            if (in.compare(i, 4, "-inf") == 0) { out += '0'; i += 3; continue; }
            if (in.compare(i, 3, "nan") == 0) { out += '0'; i += 2; continue; }
            if (in.compare(i, 3, "inf") == 0) { out += '0'; i += 2; continue; }
            if (c == ',' && i + 1 < in.size() && in[i + 1] >= '0' && in[i + 1] <= '9' && i > 0 && in[i - 1] >= '0' && in[i - 1] <= '9' && !out.empty() && out.find('.') == std::string::npos && in.find('[') == std::string::npos && in.find('{') == std::string::npos) {
                out += '.';
                continue;
            }
            out += c;
        }
        return out;
    }

    static std::string read_field(const std::string& ft, Class& cls, Il2CppObject* inst, const std::string& name, MethodBase* getter, bool is_static, bool& ok, const Il2CppType* tp = nullptr) {
        return sanitize_json_numbers(read_field_raw(ft, cls, inst, name, getter, is_static, ok, tp));
    }

    static void write_field(const std::string& ft, Class& cls, Il2CppObject* inst, const std::string& name, MethodBase* setter, const std::string& v, bool is_static = false) {
        if (!is_static && (!inst || !is_valid_pointer(inst))) return;
        if (setter) {
            auto* info = setter->GetInfo();
            if (!info || !is_valid_pointer(info) || !info->methodPointer ||
                !is_valid_pointer((const void*)info->methodPointer)) return;
        }
        try {
            if (ft=="System.Single"||ft=="Single"||ft=="float") {
                float val = std::stof(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<float> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.Double"||ft=="Double"||ft=="double") {
                double val = std::stod(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<double> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.Int32"||ft=="Int32"||ft=="int") {
                int val = std::stoi(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.UInt32"||ft=="UInt32"||ft=="uint") {
                uint32_t val = (uint32_t)std::stoul(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<uint32_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.Int64"||ft=="Int64"||ft=="long") {
                int64_t val = std::stoll(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<int64_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.UInt64"||ft=="UInt64"||ft=="ulong") {
                uint64_t val = std::stoull(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<uint64_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.Int16"||ft=="Int16"||ft=="short") {
                int16_t val = (int16_t)std::stoi(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<int16_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.UInt16"||ft=="UInt16"||ft=="ushort") {
                uint16_t val = (uint16_t)std::stoul(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<uint16_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.Byte"||ft=="Byte"||ft=="byte") {
                uint8_t val = (uint8_t)std::stoul(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<uint8_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.SByte"||ft=="SByte"||ft=="sbyte") {
                int8_t val = (int8_t)std::stoi(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<int8_t> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.Boolean"||ft=="Boolean"||ft=="bool") {
                bool val = v=="true"||v=="1";
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<bool> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="System.String"||ft=="String"||ft=="string") {
                auto* s = CreateMonoString(v.c_str());
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(s); }
                else { Field<BNM::Structures::Mono::String*> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=s;} }
            } else if (ft=="UnityEngine.Vector3"||ft=="Vector3") {
                float x=0,y=0,z=0; sscanf(v.c_str(),"[%f,%f,%f]",&x,&y,&z); Vector3 val={x,y,z};
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<Vector3> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="UnityEngine.Color"||ft=="Color") {
                float r=1,g=1,b=1,a=1; sscanf(v.c_str(),"[%f,%f,%f,%f]",&r,&g,&b,&a); Color val={r,g,b,a};
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<Color> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="UnityEngine.Vector2"||ft=="Vector2") {
                float x=0,y=0; sscanf(v.c_str(),"[%f,%f]",&x,&y); Vector2 val={x,y};
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<Vector2> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="UnityEngine.Vector4"||ft=="Vector4"||ft=="UnityEngine.Quaternion"||ft=="Quaternion") {
                float x=0,y=0,z=0,w=0;
                sscanf(v.c_str(),"{\"x\":%f,\"y\":%f,\"z\":%f,\"w\":%f}",&x,&y,&z,&w);
                Vector4 val={x,y,z,w};
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<Vector4> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="UnityEngine.LayerMask"||ft=="LayerMask") {
                int val = std::stoi(v);
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="UnityEngine.Rect"||ft=="Rect") {
                float x=0,y=0,w=0,h=0;
                sscanf(v.c_str(),"{\"x\":%f,\"y\":%f,\"w\":%f,\"h\":%f}",&x,&y,&w,&h);
                Rect val={x,y,w,h};
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<Rect> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="UnityEngine.Vector3Int"||ft=="Vector3Int") {
                int x=0,y=0,z=0; sscanf(v.c_str(),"[%d,%d,%d]",&x,&y,&z); vector3_int val={x,y,z};
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<vector3_int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else if (ft=="UnityEngine.Vector2Int"||ft=="Vector2Int") {
                int x=0,y=0; sscanf(v.c_str(),"[%d,%d]",&x,&y); vector2_int val={x,y};
                if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                else { Field<vector2_int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
            } else {
                const Il2CppType* ptp = nullptr;
                if (setter) {
                    auto* smi = setter->GetInfo();
                    if (smi) ptp = get_param_type(smi, 0);
                } else {
                    Field<Il2CppObject*> tf = cls.GetField(name.c_str());
                    if (tf.IsValid()) { auto* tfi = tf.GetInfo(); if (tfi) ptp = tfi->type; }
                }
                if (ptp && is_valid_pointer(ptp) && bnm_type_is_value_type(ptp)) {
                    Class tc(ptp);
                    auto* tk = tc.IsValid() ? tc.GetClass() : nullptr;
                    if (!tk || !tk->enumtype) return;
                    int val = std::stoi(v.empty() ? "0" : v);
                    if (setter) { Method<void> m(*setter); if(!is_static) m.SetInstance(inst); m(val); }
                    else { Field<int> f=cls.GetField(name.c_str()); if(f.IsValid()){if(!is_static)f.SetInstance(inst);f=val;} }
                    return;
                }
                uintptr_t ptr = (v == "null" || v.empty()) ? 0 : (uintptr_t)strtoull(v.c_str(), nullptr, 16);
                if (ptr && !is_valid_object((Il2CppObject*)ptr)) return;
                Il2CppObject* obj_val = (Il2CppObject*)ptr;
                if (setter) {
                    Method<void> m(*setter);
                    if (!is_static) m.SetInstance(inst);
                    m(obj_val);
                } else {
                    Field<Il2CppObject*> f = cls.GetField(name.c_str());
                    if (f.IsValid()) {
                        if (!is_static) f.SetInstance(inst);
                        f = obj_val;
                    }
                }
            }
        } catch(...) {}
    }

    static bool method_declared_in_unity_engine(const MethodInfo* method) {
        if (!method || !is_readable_bytes(method, sizeof(MethodInfo))) return false;
        Il2CppClass* owner = method_owner_class(method, 0);
        if (!owner || !class_metadata_readable(owner)) return false;
        char namespace_name[256] = {};
        if (!safe_copy_cstring(owner->namespaze, namespace_name, sizeof(namespace_name))) return false;
        return strcmp(namespace_name, "UnityEngine") == 0 || strncmp(namespace_name, "UnityEngine.", 12) == 0;
    }

    static bool prop_read_allowed(const MethodInfo* getter, const std::string& type) {
        if (!getter || getter->parameters_count != 0 || !getter->methodPointer ||
            !is_valid_pointer((const void*)getter->methodPointer) || !method_declared_in_unity_engine(getter)) return false;
        static const char* allowed[] = {
                "System.Boolean", "System.Int32", "System.Single", "System.Double", "System.Int64", "System.UInt32",
                "System.UInt64", "System.Int16", "System.UInt16", "System.Byte", "System.SByte", "System.String",
                "UnityEngine.Vector2", "UnityEngine.Vector3", "UnityEngine.Vector4", "UnityEngine.Quaternion",
                "UnityEngine.Color", "UnityEngine.Rect", "UnityEngine.LayerMask", nullptr
        };
        for (auto** a = allowed; *a; a++)
            if (type == *a) return true;
        return false;
    }

    struct component_index_entry {
        Il2CppGCHandle owner_handle{};
        std::vector<Il2CppGCHandle> component_handles;

        ~component_index_entry() {
            free_handle(owner_handle);
            for (Il2CppGCHandle handle : component_handles) free_handle(handle);
        }
    };

    static std::mutex g_component_index_mutex;
    static std::unordered_map<uintptr_t, std::shared_ptr<component_index_entry>> g_component_index;
    static double g_component_index_updated = 0.0;

    static void invalidate_component_index() {
        std::lock_guard<std::mutex> lock(g_component_index_mutex);
        g_component_index.clear();
        g_component_index_updated = 0.0;
    }

    static bool get_cached_components_for_gameobject(Il2CppObject* go, Il2CppObject* component_type,
                                                     Class& component_cls, std::vector<Il2CppObject*>& out,
                                                     std::shared_ptr<const component_index_entry>& out_roots) {
        if (!go || !is_valid_pointer(go) || !component_type || !is_valid_pointer(component_type)) return false;
        double now = now_seconds();
        {
            std::lock_guard<std::mutex> lock(g_component_index_mutex);
            if (g_component_index_updated > 0.0 && now - g_component_index_updated < 8.0) {
                auto it = g_component_index.find(reinterpret_cast<uintptr_t>(go));
                if (it != g_component_index.end() && it->second) {
                    auto& il2cpp_methods = BNM::Internal::il2cppMethods;
                    if (!il2cpp_methods.il2cpp_gchandle_get_target ||
                        il2cpp_methods.il2cpp_gchandle_get_target(it->second->owner_handle) != go) return false;
                    out_roots = it->second;
                    for (Il2CppGCHandle handle : it->second->component_handles) {
                        auto* component = il2cpp_methods.il2cpp_gchandle_get_target(handle);
                        if (component && is_valid_pointer(component) && is_object_alive(component)) out.push_back(component);
                    }
                }
                LOGD("[Inspector] Component index cache hit owner=%p count=%zu age=%.2f",
                     go, out.size(), now - g_component_index_updated);
                return true;
            }
        }

        MethodBase find_all_method = find_objs_method_inactive();
        bool includes_inactive = find_all_method.IsValid();
        if (!includes_inactive) find_all_method = find_objs_method();
        MethodBase get_game_object_base = component_cls.GetMethod("get_gameObject", 0);
        auto* get_game_object_info = get_game_object_base.GetInfo();
        if (!find_all_method.IsValid() || !get_game_object_info || !get_game_object_info->methodPointer ||
            !is_valid_pointer((const void*)get_game_object_info->methodPointer)) return false;
        Method<Il2CppObject*> get_component_game_object(get_game_object_base);

        Array<Il2CppObject*>* all_components = nullptr;
        lua_scene_gc_handle_guard component_array_root;
        try {
            if (includes_inactive)
                all_components = Method<Array<Il2CppObject*>*>(find_all_method)(component_type, true);
            else
                all_components = Method<Array<Il2CppObject*>*>(find_all_method)(component_type);
        } catch(...) {
            LOGE("[Inspector] Component index enumeration failed");
            return false;
        }
        if (!all_components || !is_valid_pointer(all_components)) {
            LOGE("[Inspector] Component index returned no usable array");
            return false;
        }
        component_array_root.handle = new_handle(reinterpret_cast<Il2CppObject*>(all_components));
        if (!component_array_root.handle) {
            LOGE("[Inspector] Component index array could not be rooted with an IL2CPP GC handle");
            return false;
        }
        std::vector<Il2CppObject*> component_snapshot;
        if (!scene_copy_object_array(all_components, component_snapshot) || component_snapshot.size() >= 65536) {
            LOGE("[Inspector] Component index array could not be copied safely");
            return false;
        }

        std::unordered_map<uintptr_t, std::shared_ptr<component_index_entry>> fresh;
        fresh.reserve(component_snapshot.size() / 2 + 1);
        size_t mapped = 0;
        for (Il2CppObject* component : component_snapshot) {
            if (!component || !is_valid_pointer(component) || !is_object_alive(component)) continue;
            try {
                Il2CppObject* owner = get_component_game_object[component]();
                if (!owner || !is_valid_pointer(owner) || !is_object_alive(owner)) continue;
                uintptr_t owner_address = reinterpret_cast<uintptr_t>(owner);
                auto& entry = fresh[owner_address];
                if (!entry) {
                    entry = std::make_shared<component_index_entry>();
                    entry->owner_handle = new_handle(owner);
                    if (!entry->owner_handle) {
                        fresh.erase(owner_address);
                        continue;
                    }
                }
                Il2CppGCHandle component_handle = new_handle(component);
                if (!component_handle) continue;
                try {
                    entry->component_handles.push_back(component_handle);
                } catch (...) {
                    free_handle(component_handle);
                    throw;
                }
                mapped++;
            } catch(...) {}
        }

        {
            std::lock_guard<std::mutex> lock(g_component_index_mutex);
            g_component_index.swap(fresh);
            g_component_index_updated = now_seconds();
            auto it = g_component_index.find(reinterpret_cast<uintptr_t>(go));
            if (it != g_component_index.end() && it->second) {
                auto& il2cpp_methods = BNM::Internal::il2cppMethods;
                if (il2cpp_methods.il2cpp_gchandle_get_target &&
                    il2cpp_methods.il2cpp_gchandle_get_target(it->second->owner_handle) == go) {
                    out_roots = it->second;
                    for (Il2CppGCHandle handle : it->second->component_handles) {
                        auto* component = il2cpp_methods.il2cpp_gchandle_get_target(handle);
                        if (component && is_valid_pointer(component) && is_object_alive(component)) out.push_back(component);
                    }
                }
            }
            LOGD("[Inspector] Component index refreshed array=%p count=%zu owners=%zu mapped=%zu inactive=%d selected=%zu",
                 all_components, component_snapshot.size(), g_component_index.size(), mapped,
                 includes_inactive ? 1 : 0, out.size());
        }
        return true;
    }

    static bool scene_register_inspected_game_object(Il2CppObject* go);

    static bool component_signature(MethodInfo* method, bool internal) {
        if (!method || !is_readable_bytes(method, sizeof(MethodInfo)) || !method->invoker_method ||
            method->is_generic || (method->flags & 0x10) || method->parameters_count != (internal ? 6 : 1) ||
            !safe_cstring_equals(method->name, internal ? "GetComponentsInternal" : "GetComponents") ||
            !method->parameters || !is_readable_bytes(method->parameters, sizeof(*method->parameters)*method->parameters_count)) return false;
        auto* first = get_param_type(method, 0);
        if (!type_metadata_readable(first) || first->byref) return false;
        auto name = type_full_name(first);
        if (name != "System.Type" && get_param_type_name(method,0) != "System.Type") return false;
        if (!internal) return true;
        for (int i = 1; i <= 4; ++i) {
            auto* t = get_param_type(method, i);
            if (!type_metadata_readable(t) || t->byref || t->type != IL2CPP_TYPE_BOOLEAN) return false;
        }
        auto* last = get_param_type(method,5);
        return type_metadata_readable(last) && !last->byref &&
            (last->type == IL2CPP_TYPE_OBJECT || type_full_name(last) == "System.Object");
    }

    static Il2CppObject* component_system_type() {
        Class component("UnityEngine","Component");
        auto* type = component.IsValid() ? reinterpret_cast<Il2CppObject*>(component.GetMonoType()) : nullptr;
        if (!type) type = sys_type_of("UnityEngine.Component, UnityEngine.CoreModule");
        if (!type) type = sys_type_of("UnityEngine.Component, UnityEngine");
        return type ? type : sys_type_of("UnityEngine.Component");
    }

    static Il2CppObject* local_components(Il2CppObject* go, Il2CppObject* type, size_t& count, const char*& reason) {
        count = 0;
        reason = "missing Component type";
        if (!type) return nullptr;
        reason = "invalid GameObject";
        if (!unity_object_alive(go)) return nullptr;
        static const auto methods = [] {
            struct choices { MethodInfo* direct = nullptr; MethodInfo* internal = nullptr; } result;
            Class owner("UnityEngine","GameObject");
            if (owner.IsValid()) for (auto& m : owner.GetMethods(false)) {
                auto* info = m.GetInfo();
                if (component_signature(info,false)) result.direct = info;
                if (component_signature(info,true)) result.internal = info;
            }
            return result;
        }();
        reason = "no matching GetComponents overload";
        for (auto* method : {methods.direct, methods.internal}) {
            if (!method) continue;
            bool typed = true, recursive = false, inactive = true, reverse = false;
            void* args[] = {type,&typed,&recursive,&inactive,&reverse,nullptr};
            Il2CppException* exception = nullptr;
            auto invoke = BNM::Internal::il2cppMethods.il2cpp_runtime_invoke;
            if (!invoke) { reason = "runtime invoke unavailable"; return nullptr; }
            auto* array = static_cast<Il2CppObject*>(invoke(method,go,args,&exception));
            if (exception) { reason = "GetComponents threw a managed exception"; continue; }
            if (!array) { reason = "GetComponents returned null"; continue; }
            Il2CppObject header{};
            il2cpp_array_size_t length = 0;
            if (!safe_copy_bytes(array,&header,sizeof(header)) || !class_metadata_readable(header.klass) ||
                header.klass->rank != 1 || header.klass->element_size != sizeof(void*) ||
                !safe_copy_bytes(reinterpret_cast<uint8_t*>(array)+offsetof(Il2CppArray,max_length),&length,sizeof(length)) ||
                !length || length > 65535) { reason = "invalid Component array"; continue; }
            count = length;
            reason = "";
            return array;
        }
        return nullptr;
    }

    static std::string go_info_json(uintptr_t addr) {
        attach_thread();
        if (!addr || !is_valid_pointer((void*)addr)) return "{\"stale\":true}";
        Il2CppObject* go = (Il2CppObject*)addr;
        if (!scene_register_inspected_game_object(go)) return "{\"stale\":true}";
        std::string name = "Unknown";
        bool active = false;

        Class go_cls("UnityEngine","GameObject");
        Method<BNM::Structures::Mono::String*> gn(Class("UnityEngine","Object").GetMethod("get_name"));
        Method<bool> ga(go_cls.GetMethod("get_activeSelf"));
        Method<Il2CppObject*> gt(go_cls.GetMethod("get_transform"));

        try {
            if (method_has_pointer(gn)) { auto* s=gn[go](); if(s) name=s->str(); }
            if (method_has_pointer(ga)) active = ga[go]();
        } catch(...) {}
        LOGD("[Inspector] Open GameObject name=%s addr=%p activeSelf=%d", name.c_str(), (void*)go, active ? 1 : 0);

        std::ostringstream j;
        j << "{\"addr\":\"" << std::hex << addr << "\",\"name\":\"" << js_esc(name) << "\",\"active\":" << (active?"true":"false") << ",\"transform\":{";
        try {
            if (method_has_pointer(gt)) {
                Il2CppObject* tr = gt[go]();
                if (tr && is_valid_pointer(tr) && is_object_alive(tr)) {
                    Method<Vector3> gp(Class("UnityEngine","Transform").GetMethod("get_localPosition"));
                    Method<Vector3> gr(Class("UnityEngine","Transform").GetMethod("get_localEulerAngles"));
                    Method<Vector3> gs(Class("UnityEngine","Transform").GetMethod("get_localScale"));
                    Vector3 p=method_has_pointer(gp)?gp[tr]():Vector3{0,0,0};
                    Vector3 r=method_has_pointer(gr)?gr[tr]():Vector3{0,0,0};
                    Vector3 s=method_has_pointer(gs)?gs[tr]():Vector3{0,0,0};
                    j << "\"addr\":\"" << std::hex << (uintptr_t)tr << "\",\"p\":[" << p.x << "," << p.y << "," << p.z << "],\"r\":[" << r.x << "," << r.y << "," << r.z << "],\"s\":[" << s.x << "," << s.y << "," << s.z << "]";
                }
            }
        } catch(...) {}
        const char* component_error = "Component inspection interrupted";
        j << "},\"scripts\":[";

        try {
            Class component_cls("UnityEngine", "Component");
            auto* component_type = component_system_type();
            std::vector<Il2CppObject*> components;
            lua_scene_gc_handle_guard component_array_root;
            size_t component_count = 0;
            const char* reason = nullptr;
            auto* component_array = reinterpret_cast<Array<Il2CppObject*>*>(local_components(go,component_type,component_count,reason));
            if (!component_array) LOGW("[Inspector] %s", reason);
            if (component_array && is_valid_pointer(component_array)) {
                component_array_root.handle = new_handle(reinterpret_cast<Il2CppObject*>(component_array));
                if (!component_array_root.handle) {
                    LOGE("[Inspector] Local component array could not be rooted with an IL2CPP GC handle");
                    component_array = nullptr;
                }
            }

            if (component_array && is_valid_pointer(component_array)) {
                std::vector<Il2CppObject*> component_entries;
                if (scene_copy_object_array(component_array, component_entries) && component_entries.size() < 65536) {
                    LOGD("[Inspector] Local component array=%p count=%zu", component_array, component_entries.size());
                    for (Il2CppObject* component : component_entries) {
                        if (!component || !is_valid_pointer(component) || !is_object_alive(component)) continue;
                        if (std::find(components.begin(), components.end(), component) == components.end())
                            components.push_back(component);
                    }
                } else {
                    LOGW("[Inspector] Local component array could not be copied safely");
                }
            } else {
                LOGD("[Inspector] Local component retrieval returned null");
            }

            std::shared_ptr<const component_index_entry> indexed_component_roots;
            if (components.empty() && component_type) {
                std::vector<Il2CppObject*> indexed_components;
                if (get_cached_components_for_gameobject(go, component_type, component_cls, indexed_components, indexed_component_roots)) {
                    for (auto* component : indexed_components) {
                        if (std::find(components.begin(), components.end(), component) == components.end())
                            components.push_back(component);
                    }
                }
            }

            LOGD("[Inspector] GameObject=%p final component count=%zu", go, components.size());

            static const char* k_stop_at_component[] = {
                    "Component", "Object", nullptr
            };
            static const char* k_skip_props[] = {
                    "isActiveAndEnabled", "transform", "gameObject", "tag", "name",
                    "hideFlags", "rigidbody", "rigidbody2D", "camera", "light",
                    "animation", "constantForce", "renderer", "audio", "networkView",
                    "collider", "collider2D", "hingeJoint", "particleSystem", nullptr
            };

            auto is_stop_class = [](const char* n) -> bool {
                for (auto** s = k_stop_at_component; *s; s++)
                    if (strcmp(n, *s) == 0) return true;
                return false;
            };
            auto is_skip_prop = [](const char* n) -> bool {
                for (auto** s = k_skip_props; *s; s++)
                    if (strcmp(n, *s) == 0) return true;
                return false;
            };

            size_t serialized_component_count = 0;
            size_t skipped_transform_count = 0;
            size_t invalid_component_count = 0;
            if (!components.empty()) {
                bool first_script = true;

                for (Il2CppObject* comp : components) {
                    Il2CppObject component_snapshot{};
                    if (!comp || !is_valid_pointer(comp) || !safe_copy_bytes(comp, &component_snapshot, sizeof(component_snapshot)) ||
                        !component_snapshot.klass || !class_metadata_readable(component_snapshot.klass)) {
                        ++invalid_component_count;
                        continue;
                    }

                    auto* klass = component_snapshot.klass;
                    LOGD("[Inspector] component candidate=%p class=%s namespace=%s", comp,
                         klass->name && is_valid_pointer(klass->name) ? klass->name : "<invalid>",
                         klass->namespaze && is_valid_pointer(klass->namespaze) ? klass->namespaze : "");
                    bool is_component = il2cpp_class_has_base(klass, "UnityEngine", "Component");
                    bool is_mono_behaviour = il2cpp_class_has_base(klass, "UnityEngine", "MonoBehaviour");
                    bool is_transform = klass->name && is_valid_pointer(klass->name) && strcmp(klass->name, "Transform") == 0 &&
                                        klass->namespaze && is_valid_pointer(klass->namespaze) &&
                                        strcmp(klass->namespaze, "UnityEngine") == 0;

                    if (!is_component) {
                        LOGW("[Inspector] Component[] item does not expose Component base; retaining item=%p class=%s namespace=%s",
                             comp,
                             klass->name && is_valid_pointer(klass->name) ? klass->name : "<invalid>",
                             klass->namespaze && is_valid_pointer(klass->namespaze) ? klass->namespaze : "");
                    }
                    if (is_transform) {
                        ++skipped_transform_count;
                        continue;
                    }

                    std::string comp_category = is_mono_behaviour ? "script" : "builtin";
                    std::string comp_name = (klass->name && is_valid_pointer(klass->name)) ? klass->name : "Unknown";
                    std::string comp_ns = (klass->namespaze && is_valid_pointer(klass->namespaze)) ? klass->namespaze : "";
                    char comp_addr[32]; snprintf(comp_addr, sizeof(comp_addr), "%llX", (unsigned long long)(uintptr_t)comp);
                    std::string comp_asm = (klass->image && is_valid_pointer(klass->image) && klass->image->name && is_valid_pointer(klass->image->name)) ? klass->image->name : "";

                    bool has_enabled_prop = false;
                    bool enabled = true;
                    MethodBase enabled_getter;
                    for (auto* cur = klass; cur && is_valid_pointer(cur) && !enabled_getter.IsValid(); cur = cur->parent) {
                        try {
                            Class current_class(cur);
                            for (auto& property : current_class.GetProperties(false)) {
                                auto* property_info = property._data;
                                if (!property_info || !is_valid_pointer(property_info) || !property_info->name ||
                                    !is_valid_pointer(property_info->name) || strcmp(property_info->name, "enabled") != 0 ||
                                    !property_info->get || !is_valid_pointer(property_info->get) ||
                                    property_info->get->parameters_count != 0 || !method_declared_in_unity_engine(property_info->get))
                                    continue;
                                std::string return_type = type_name(property_info->get->return_type);
                                if (return_type != "System.Boolean" && return_type != "Boolean") continue;
                                enabled_getter = MethodBase(property_info->get);
                                break;
                            }
                        } catch(...) {}
                    }

                    if (enabled_getter.IsValid() && method_has_pointer(enabled_getter) && !enabled_getter._isStatic) {
                        has_enabled_prop = true;
                        try {
                            Method<bool> get_enabled(enabled_getter);
                            get_enabled.SetInstance(comp);
                            enabled = get_enabled();
                        } catch(...) {
                            LOGD("[Inspector] Could not read enabled property for component=%p", comp);
                        }
                    }

                    if (!first_script) j << ",";
                    first_script = false;
                    j << "{\"addr\":\"" << comp_addr << "\",\"name\":\"" << js_esc(comp_name) << "\",\"ns\":\"" << js_esc(comp_ns) << "\",\"asm\":\"" << js_esc(comp_asm) << "\",\"category\":\"" << comp_category << "\",\"enabled\":" << (enabled?"true":"false") << ",\"hasEnabled\":" << (has_enabled_prop?"true":"false") << ",\"fields\":[";

                    try {
                        Class comp_cls(klass);
                        bool first_f = true;
                        std::vector<std::string> seen;

                        for (Class cur = comp_cls; cur.IsValid() && cur.GetClass(); cur = cur.GetParent()) {
                            auto* cn_ = cur.GetClass()->name;
                            if (!cn_ || !is_valid_pointer(cn_)) break;
                            if (is_stop_class(cn_)) break;

                            for (auto& f : cur.GetFields(false)) {
                                try {
                                    auto* fi = f.GetInfo();
                                    if (!fi || !is_valid_pointer(fi) || !fi->type || !is_valid_pointer(fi->type) || (fi->type->attrs & 0x10)) continue;
                                    std::string fn = fi->name;
                                    bool dup = false; for (auto& seen_name : seen) if (seen_name==fn) dup=true;
                                    if (dup) continue; seen.push_back(fn);
                                    std::string ft = type_name(fi->type);
                                    bool ok = false;
                                    std::string vs = read_field(ft, cur, comp, fn, nullptr, false, ok, fi->type);
                                    if (ok) {
                                        if (!first_f) j << ","; first_f = false;
                                        j << "{\"name\":\"" << js_esc(fn) << "\",\"type\":\"" << js_esc(ft) << "\",\"val\":" << vs << ",\"isProp\":false,\"canWrite\":true}";
                                    }
                                } catch(...) {}
                            }

                            for (auto& property : cur.GetProperties(false)) {
                                try {
                                    auto* pi = property._data;
                                    if (!pi || !is_valid_pointer(pi) || !pi->get) continue;
                                    std::string pn = pi->name;
                                    if (is_skip_prop(pn.c_str())) continue;
                                    if (pn == "Item" || pn == "Chars") continue;
                                    bool dup = false; for (auto& seen_name : seen) if (seen_name==pn) dup=true;
                                    if (dup) continue; seen.push_back(pn);
                                    std::string pt = (pi->get->return_type && is_valid_pointer(pi->get->return_type)) ? type_name(pi->get->return_type) : "?";
                                    if (!prop_read_allowed(pi->get, pt)) continue;
                                    bool ok = false;
                                    MethodBase getter(pi->get);
                                    bool getter_static = getter._isStatic;
                                    std::string vs = read_field(pt, cur, getter_static ? nullptr : comp, pn, &getter, getter_static, ok, pi->get->return_type);
                                    if (ok) {
                                        if (!first_f) j << ","; first_f = false;
                                        j << "{\"name\":\"" << js_esc(pn) << "\",\"type\":\"" << js_esc(pt) << "\",\"val\":" << vs << ",\"isProp\":true,\"canWrite\":" << (pi->set?"true":"false") << "}";
                                    }
                                } catch(...) {}
                            }
                        }
                    } catch(...) {}
                    j << "]}";
                    ++serialized_component_count;
                }
            }
            component_error = !components.empty() ? "" : (*reason ? reason : "No readable components");
            LOGD("[Inspector] Serialization summary GameObject=%p candidates=%zu serialized=%zu transforms=%zu invalid=%zu",
                 go, components.size(), serialized_component_count, skipped_transform_count, invalid_component_count);
        } catch(...) {
            LOGE("[Inspector] Unexpected failure while building component list for GameObject=%p", go);
        }
        j << "],\"component_error\":\"" << js_esc(component_error) << "\"}";
        std::string result = j.str();
        result = sanitize_json_numbers(result);
        LOGD("[Inspector] JSON ready GameObject=%p bytes=%zu", go, result.size());
        return result;
    }

    static void apply_loop_entry(const std::shared_ptr<loop_entry>& e) {
        try {
            uintptr_t addr = (uintptr_t)strtoull(e->addr.c_str(), nullptr, 16);
            if (!addr || !is_valid_pointer((void*)addr)) return;
            Il2CppObject* obj = resolve_component_by_addr(addr);
            if (!obj) { e->active = false; return; }
            for (Class cur(e->ns.c_str(), e->cls.c_str(), Image(e->asm_.c_str())); cur.IsValid(); cur = cur.GetParent()) {
                if (e->is_prop) {
                    auto p = cur.GetProperty(e->name.c_str());
                    if (p.IsValid() && p._data && p._data->set) {
                        MethodBase s(p._data->set);
                        write_field(e->ftype, cur, obj, e->name, &s, e->val);
                        return;
                    }
                } else {
                    auto f = cur.GetField(e->name.c_str());
                    if (f.IsValid()) { write_field(e->ftype, cur, obj, e->name, nullptr, e->val); return; }
                }
            }
        } catch(...) {}
    }

    static std::string loop_list_json() {
        std::lock_guard<std::mutex> lk(g_loop_mtx);
        std::ostringstream j;
        j << "[";
        bool first = true;
        for (auto& kv : g_loops) {
            if (!first) j << ","; first = false;
            auto& e = kv.second;
            j << "{\"id\":\"" << js_esc(kv.first) << "\",\"cls\":\"" << js_esc(e->cls) << "\",\"name\":\"" << js_esc(e->name) << "\",\"val\":\"" << js_esc(e->val) << "\",\"interval\":" << e->interval_ms << ",\"active\":" << (e->active?"true":"false") << "}";
        }
        j << "]";
        return j.str();
    }


#define BNM_APP_NAMESPACE_OPEN
#include "explorer/main_thread.hpp"
#include "explorer/scene_branch.hpp"
#include "explorer/scene_dump.hpp"
#include "explorer/dummy_dll.hpp"

static void assembly_export_error(httplib::Response& res, const explorer_storage::journal_scope& operation) {
    res.status = operation.interrupted ? 409 : operation.storage_error == ENOSPC ? 507 : 503;
    res.set_content(nlohmann::json{{"error", operation.message()}, {"feature", "assembly"},
        {"can_resume", operation.interrupted}, {"storage_error", operation.storage_error}}.dump(), "application/json");
}

#include "explorer/calls.hpp"

static native_view::source native_source() {
    return {
        g_symbols.entries.size(),
        [](size_t i) { return g_symbols.entries[i].address; },
        [](size_t i) { return symbols_describe(g_symbols.entries[i].address); },
        calls_safe_read, arm64_get_executable_region,
        [](uintptr_t entry) { return native_hook_target_reserve(reinterpret_cast<void*>(entry)); },
        [](uintptr_t entry) { native_hook_target_release(reinterpret_cast<void*>(entry)); },
        [](size_t index, int64_t offset) -> std::string {
            auto method = g_symbols.entries[index].method;
            if (!method_metadata_readable(method) || (method->flags & 16)) return {};
            auto klass = bnm_method_class(method);
            if (!class_metadata_readable(klass) || !klass->fields || klass->field_count > 4096 ||
                !is_readable_bytes(klass->fields, sizeof(FieldInfo) * klass->field_count)) return {};
            for (unsigned i = 0; i < klass->field_count; ++i) {
                auto field = klass->fields + i;
                char name[256];
                if (field->offset == offset && field_metadata_readable(field) && !(field->type->attrs & 16) &&
                    safe_copy_cstring(field->name, name, sizeof(name))) return name;
            }
            return {};
        }
    };
}

static nlohmann::json native_query(std::string query, std::string action, size_t offset) {
    symbols_ensure();
    int state = g_symbols.state.load(std::memory_order_acquire);
    if (state != 2) return {{"error",state == 1 ? "Indexing methods" : "Method index unavailable"},{"pending",state == 1}};
    if (action == "pseudo") {
        if (!rewind_enabled()) return {{"error","Pseudocode requires Rewind"}};
        auto info = native_view::query(query,"resolve",0,native_source());
        if (!info.contains("address")) return info;
        auto pc = std::stoull(info["address"].get<std::string>(),nullptr,16);
        auto symbol = symbols_find(pc);
        if (!symbol || symbol->address != pc || !method_metadata_readable(symbol->method))
            return {{"error","Expected indexed method entry"}};
        arm64_analysis_context context;
        auto next = symbol+1;
        if (next != g_symbols.entries.data()+g_symbols.entries.size()) context.end = next->address;
        uintptr_t begin,stop;
        if (!arm64_get_executable_region(pc,begin,stop)) return {{"error","Mapping unavailable"}};
        stop = std::min<uintptr_t>(stop,pc+4096);
        if (context.end) stop = std::min(stop,context.end);
        for (uintptr_t cursor=pc;cursor+4<=stop;) {
            uint32_t words[128];
            auto length = std::min<uintptr_t>(stop-cursor,sizeof(words))&~uintptr_t(3);
            if (!calls_safe_read(cursor,words,length)) break;
            for (size_t i=0;i<length/4;++i,cursor+=4) {
                if ((words[i]&0xfc000000u)!=0x94000000u) continue;
                auto dest = arm64_decode_instruction(words[i],cursor).target;
                auto callee = symbols_find(dest);
                if (!callee || callee->address!=dest || !method_metadata_readable(callee->method)) continue;
                auto method = callee->method;
                context.method_symbols.emplace(dest,arm64_method_symbol{symbols_describe(dest),method->parameters_count,
                    bool(method->flags&16),type_metadata_readable(method->return_type) && method->return_type->type==IL2CPP_TYPE_VOID});
            }
        }
        auto klass = bnm_method_class(symbol->method);
        if (!class_metadata_readable(klass)) return {{"error","Class unavailable"}};
        auto analysis = arm64_analyze_method(klass,symbol->method,context);
        if (!analysis.available) return {{"error",analysis.status}};
        return {{"text",analysis.pseudocode},{"count",analysis.instruction_count},{"blocks",analysis.basic_block_count}};
    }
    return native_view::query(query, action, offset, native_source());
}

#include "explorer/native_controls.hpp"

static nlohmann::json native_edit(const std::string& action, const std::string& address, const std::string& value) {
    symbols_ensure();
    if (g_symbols.state.load(std::memory_order_acquire) != 2) return {{"error","Method index is not ready. Retry shortly."}};
    if (action == "hook" || action == "pause" || action == "state" || action == "resume" || action == "set" || action == "stop")
        return native_control(action,address,value);
    return native_view::edit(action, address, value, native_source());
}

#include "explorer/freeze.hpp"
#include "explorer/search.hpp"
#include "explorer/bridge.hpp"
#include "explorer/mcp.hpp"
#undef BNM_APP_NAMESPACE_OPEN

    static std::mutex& g_signal_frame_mutex = signal_frames::mtx;
    static std::condition_variable& g_signal_frame_cv = signal_frames::cv;
    static std::vector<uint8_t>& g_signal_frame_data = signal_frames::data;
    static std::string& g_signal_frame_content_type = signal_frames::content_type;
    static uint64_t& g_signal_frame_id = signal_frames::id;
    static double& g_signal_frame_updated = signal_frames::updated;
    static constexpr size_t g_signal_frame_limit = signal_frames::limit;

    static std::string signal_status_json() {
        std::lock_guard<std::mutex> lock(g_signal_frame_mutex);
        double age_ms = g_signal_frame_updated > 0.0 ? std::max(0.0, (now_seconds() - g_signal_frame_updated) * 1000.0) : -1.0;
        size_t pending = 0;
        {
            std::lock_guard<std::mutex> input_lock(g_signal_input_mutex);
            pending = g_signal_input_queue.size();
        }
        std::ostringstream out;
        out << "{\"frame_id\":" << g_signal_frame_id
            << ",\"frame_bytes\":" << g_signal_frame_data.size()
            << ",\"frame_age_ms\":" << age_ms
            << ",\"input_pending\":" << pending
            << ",\"frame_ready\":" << (!g_signal_frame_data.empty() ? "true" : "false") << "}";
        return out.str();
    }

    static void start_server() {
        httplib::Server svr;
        svr.set_pre_routing_handler([](const httplib::Request& req,httplib::Response& res) {
            if (!native_guard::reject_request(req.path,req.path == "/api/native/debug" ? req.get_param_value("action") : ""))
                return httplib::Server::HandlerResponse::Unhandled;
            res.status = 409;
            res.set_content(R"({"error":"paused"})","application/json");
            return httplib::Server::HandlerResponse::Handled;
        });

        svr.Get("/",+[](const httplib::Request&, httplib::Response& res) {
            LOGI("Web: serving passive UI");
            res.set_header("Cache-Control", "no-store");
            res.set_content(get_explorer_html(0), "text/html");
        });

        const auto rewind_lan = [](const httplib::Request& req) {
            return rewind_lan_host(req.remote_addr, req.local_addr, req.local_port, req.get_header_value("Host"), req.get_header_value("Origin"));
        };
        const auto rewind_access = [rewind_lan](const httplib::Request& req) {
            return rewind_input_local(req.remote_addr, req.get_header_value("Host"), req.get_header_value("Origin"))
                || (rewind_lan(req) && rewind_paired(req.remote_addr, req.get_header_value("Cookie")));
        };
        svr.Post("/rewind/pair", [rewind_lan](const httplib::Request& req, httplib::Response& res) {
            res.set_header("Cache-Control", "no-store");
            res.status = 403;
            if (!rewind_enabled() || req.get_header_value("X-BNM-Rewind-Input") != "pair") return;
            if (rewind_input_local(req.remote_addr, req.get_header_value("Host"), req.get_header_value("Origin"))) {
                auto code = rewind_pair_code();
                if (code.empty()) return;
                res.status = 200;
                res.set_content(code, "text/plain");
            } else if (rewind_lan(req)) {
                auto cookie = rewind_pair_browser(req.remote_addr, req.body);
                if (cookie.empty()) return;
                res.set_header("Set-Cookie", cookie + "; Path=/rewind; Max-Age=900; HttpOnly; SameSite=Strict");
                res.status = 204;
            }
        });
        svr.Get("/rewind/status",[rewind_access](const httplib::Request& req, httplib::Response& res) {
            res.set_header("Cache-Control", "no-store");
            nlohmann::json result = {{"enabled", rewind_enabled()}, {"auto_input", false}, {"auto_reason","loopback_required"}};
            if (rewind_enabled() && rewind_access(req) &&
                req.get_header_value("X-BNM-Rewind-Input") == "status") {
                if (!rewind_input_current()) {
                    const std::string auto_state = rewind_auto_input_request();
                    result["auto_pending"] = auto_state == "preparing";
                    result["auto_state"] = auto_state;
                    result["auto_reason"] = rewind_auto_input_reason();
                }
                if (auto pair = rewind_input_current()) {
                    result["auto_input"] = true;
                    result["generation"] = pair->generation;
                    result["unity"] = pair->version;
                    result["auto_reason"] = "registered";
                }
            }
            res.set_content(result.dump(), "application/json");
        });
        svr.Get(R"(/rewind/input/(binary|metadata))",[rewind_access](const httplib::Request& req, httplib::Response& res) {
            res.set_header("Cache-Control", "no-store");
            res.set_header("X-Content-Type-Options", "nosniff");
            if (!rewind_enabled() || !rewind_access(req)) {
                res.status = 403;
                return;
            }
            const auto pair = rewind_input_current();
            if (!pair || req.get_header_value("X-BNM-Rewind-Input") != pair->generation) {
                res.status = 409;
                return;
            }
            const auto file = req.matches[1].str() == "binary" ? pair->binary : pair->metadata;
            res.set_content_provider(file->size, "application/octet-stream", [file](size_t offset, size_t length, httplib::DataSink& sink) {
                std::array<char, 65536> buffer{};
                if (offset > file->size || length > file->size - offset) return false;
                while (length) {
                    const auto count = std::min(length, buffer.size());
                    if (!file->read(offset, buffer.data(), count) || !sink.write(buffer.data(), count)) return false;
                    offset += count;
                    length -= count;
                }
                return true;
            });
        });
        svr.Get(R"(/rewind/(.+))",+[](const httplib::Request& req, httplib::Response& res) {
            auto asset = rewind_get_asset(req.path);
            if (!asset.data) { res.status = 404; return; }
            res.set_header("Cache-Control", "no-store");
            res.set_header("X-Content-Type-Options", "nosniff");
            if (asset.gzip) res.set_header("Content-Encoding", "gzip");
            res.set_content_provider(asset.size, asset.type, [asset](size_t offset, size_t length, httplib::DataSink& sink) {
                if (offset > asset.size || length > asset.size - offset) return false;
                return sink.write(asset.data + offset, length);
            });
        });

        svr.Get("/llms.txt",+[](const httplib::Request&, httplib::Response& res) {
            res.status = 302;
            res.set_header("Location", "https://silenterased.github.io/BNMExplorer/llms.txt");
            res.set_content("LuaBNM documentation moved to https://silenterased.github.io/BNMExplorer/llms.txt\n", "text/plain; charset=utf-8");
        });

        svr.Get("/api/signal/status",+[](const httplib::Request&, httplib::Response& res) {
            res.set_header("Cache-Control", "no-store");
            res.set_content(signal_status_json(), "application/json");
        });

        svr.Get("/api/signal/capture/status",+[](const httplib::Request&, httplib::Response& res) {
            res.set_header("Cache-Control", "no-store");
            res.set_content(signal_capture::status_json(), "application/json");
        });

        svr.Post("/api/signal/capture/start",+[](const httplib::Request& req, httplib::Response& res) {
            auto payload = nlohmann::json::parse(req.body.empty() ? "{}" : req.body, nullptr, false);
            if (payload.is_discarded() || !payload.is_object()) {
                res.status = 400;
                res.set_content("{\"ok\":false,\"error\":\"invalid JSON object\"}", "application/json");
                return;
            }
            int width = payload.value("width", 1280);
            int height = payload.value("height", 720);
            int fps = payload.value("fps", 60);
            int bitrate = payload.value("bitrate", 8000000);
            std::string error;
            if (!signal_capture::start(width, height, fps, bitrate, error)) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"" + js_esc(error) + "\"}", "application/json");
                return;
            }
            res.set_header("Cache-Control", "no-store");
            res.set_content("{\"ok\":true,\"pending\":true}", "application/json");
        });

        svr.Post("/api/signal/capture/stop",+[](const httplib::Request&, httplib::Response& res) {
            std::string result;
            if (!mt_call_string([]() {
                signal_camera_stop_native();
                return std::string("{\"ok\":true}");
            }, result, 4000)) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"" + js_esc(result) + "\"}", "application/json");
                return;
            }
            res.set_header("Cache-Control", "no-store");
            res.set_content(result, "application/json");
        });

        svr.Post("/api/signal/camera/stop",+[](const httplib::Request& req, httplib::Response& res) {
            std::string result;
            if (!mt_call_string([viewer=req.has_param("viewer")]() {
                if (viewer && web_attached.load()) return std::string("{\"ok\":true,\"overlay\":true}");
                signal_camera_stop_native();
                return std::string("{\"ok\":true}");
            }, result, 4000)) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"" + js_esc(result) + "\"}", "application/json");
                return;
            }
            res.set_header("Cache-Control", "no-store");
            res.set_content(result, "application/json");
        });

        svr.Get("/api/signal/stream",+[](const httplib::Request&, httplib::Response& res) {
            web_stream(res, {});
        });

        svr.Get("/api/signal/video",+[](const httplib::Request& req, httplib::Response& res) {
            uint64_t after = req.has_param("after") ? strtoull(req.get_param_value("after").c_str(), nullptr, 10) : 0;
            signal_capture::encoded_packet packet;
            if (!signal_capture::wait_next(after, packet, 1000)) {
                res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
                res.status = 204;
                return;
            }
            res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
            res.set_header("X-Signal-Video-Id", std::to_string(packet.id));
            res.set_header("X-Signal-Video-PTS", std::to_string(packet.pts_us));
            res.set_header("X-Signal-Video-Flags", std::to_string(packet.flags));
            res.set_header("X-Signal-Video-Keyframe", packet.keyframe ? "1" : "0");
            res.set_header("X-Signal-Video-Discontinuity", packet.discontinuity ? "1" : "0");
            res.set_header("X-Signal-Codec", packet.codec);
            res.set_header("X-Signal-Width", std::to_string(packet.width));
            res.set_header("X-Signal-Height", std::to_string(packet.height));
            res.set_content(reinterpret_cast<const char*>(packet.data->data()), packet.data->size(), "application/octet-stream");
        });

        svr.Post("/api/signal/frame",+[](const httplib::Request& req, httplib::Response& res) {
            if (req.body.empty() || req.body.size() > g_signal_frame_limit) {
                res.status = req.body.empty() ? 400 : 413;
                res.set_content("{\"ok\":false,\"error\":\"frame must be between 1 byte and 8 MiB\"}", "application/json");
                return;
            }
            std::string content_type = req.get_header_value("Content-Type", "image/jpeg");
            if (content_type != "image/jpeg" && content_type != "image/png") {
                res.status = 415;
                res.set_content("{\"ok\":false,\"error\":\"only image/jpeg and image/png frames are supported\"}", "application/json");
                return;
            }
            uint64_t frame_id = 0;
            {
                std::lock_guard<std::mutex> lock(g_signal_frame_mutex);
                g_signal_frame_data.assign(req.body.begin(), req.body.end());
                g_signal_frame_content_type = content_type;
                g_signal_frame_updated = now_seconds();
                frame_id = ++g_signal_frame_id;
            }
            g_signal_frame_cv.notify_all();
            res.set_header("Cache-Control", "no-store");
            res.set_content("{\"ok\":true,\"frame_id\":" + std::to_string(frame_id) + "}", "application/json");
        });

        svr.Get("/api/signal/frame",+[](const httplib::Request& req, httplib::Response& res) {
            uint64_t after = req.has_param("after") ? strtoull(req.get_param_value("after").c_str(), nullptr, 10) : 0;
            std::vector<uint8_t> frame;
            std::string content_type;
            uint64_t frame_id = 0;
            {
                std::unique_lock<std::mutex> lock(g_signal_frame_mutex);
                if (g_signal_frame_data.empty() || g_signal_frame_id <= after)
                    g_signal_frame_cv.wait_for(lock, std::chrono::milliseconds(900), [&]() {
                        return !g_signal_frame_data.empty() && g_signal_frame_id > after;
                    });
                if (!g_signal_frame_data.empty() && g_signal_frame_id > after) {
                    frame = g_signal_frame_data;
                    content_type = g_signal_frame_content_type;
                    frame_id = g_signal_frame_id;
                }
            }
            res.set_header("Cache-Control", "no-store, no-cache, must-revalidate");
            res.set_header("Pragma", "no-cache");
            if (frame.empty()) {
                res.status = 204;
                return;
            }
            res.set_header("X-Signal-Frame-Id", std::to_string(frame_id));
            res.set_content(reinterpret_cast<const char*>(frame.data()), frame.size(), content_type);
        });

        svr.Post("/api/signal/input",+[](const httplib::Request& req, httplib::Response& res) {
            size_t accepted = 0;
            std::string error;
            if (!signal_handle_input_payload(req.body, accepted, error)) {
                res.status = 400;
                res.set_content(nlohmann::json{{"ok", false}, {"error", error}}.dump(), "application/json");
                return;
            }
            res.set_content(nlohmann::json{{"ok", true}, {"accepted", accepted}}.dump(), "application/json");
        });

        svr.Get("/api/assemblies",+[](const httplib::Request&, httplib::Response& res) {
            res.set_content(assemblies_json(), "application/json");
        });

        svr.Get("/api/classes",+[](const httplib::Request& req, httplib::Response& res) {
            res.set_content(classes_json(req.get_param_value("a")), "application/json");
        });

        svr.Get("/api/allclasses",+[](const httplib::Request& req, httplib::Response& res) {
            if (req.params.empty()) {
                res.set_content(all_classes_json(),"application/json");
                return;
            }
            reflect_query query;
            query.full_class_name = true;
            query.text = req.get_param_value("q");
            query.path = req.get_param_value("path");
            query.assembly = assembly_file_name(req.get_param_value("a"));
            query.kinds = reflect_class;
            query.limit = 200;
            query.scan_limit = 4096;
            for (auto key : {"cursor","limit"}) {
                if (!req.has_param(key)) continue;
                auto text = req.get_param_value(key);
                errno = 0;
                char* end = nullptr;
                auto n = strtoull(text.c_str(),&end,10);
                if (text.empty() || errno || text.find_first_not_of("0123456789") != std::string::npos ||
                    (std::string(key) == "limit" && (!n || n > 500))) {
                    ws_reply_error(res,"Use a decimal cursor and limit from 1 to 500."); return;
                }
                if (std::string(key) == "cursor") query.cursor = n;
                else query.limit = n;
            }
            auto result = reflect_search(query);
            nlohmann::json items = nlohmann::json::array();
            for (const auto& hit : result.hits)
                items.push_back({{"name",hit.name},{"ns",hit.ns},{"a",hit.asm_name},{"t",hit.type}});
            ws_reply(res,{{"items",items},{"scanned",result.scanned},{"indexed",result.indexed},{"indexing",result.indexing},
                {"next_cursor",result.has_more ? nlohmann::json(std::to_string(result.next_cursor)) : nlohmann::json(nullptr)}});
        });

        svr.Get("/api/class",+[](const httplib::Request& req, httplib::Response& res) {
            auto body = class_detail_json(req.get_param_value("a"), req.get_param_value("ns"), req.get_param_value("n"), req.get_param_value("values") != "0");
            if (body == "{}") body = R"({"error":"Class metadata unavailable. Check list_classes."})";
            if (body.starts_with(R"({"error")")) res.status = 404;
            res.set_content(body, "application/json");
        });

        svr.Post("/api/scanner/batch",+[](const httplib::Request& req,httplib::Response& res) {
            using Json=nlohmann::json;
            if(req.body.size()>1024*1024){ws_reply_error(res,"Scan batch too large");return;}
            auto payload=Json::parse(req.body,nullptr,false);
            if(!payload.is_array() || payload.empty() || payload.size()>128){
                ws_reply_error(res,"Expected 1 to 128 scripts");return;
            }
            ProbeQuery query;
            if(!query.parse(req.get_param_value("mode"),req.get_param_value("q"))){
                ws_reply_error(res,"Enter a finite number or 1–8 hex bytes with ?? wildcards");return;
            }
            struct Batch {
                std::vector<std::pair<uintptr_t,Json>> inputs;
                Json rows=Json::array();
            };
            auto batch=std::make_shared<Batch>();
            for(auto& row:payload){
                if(!row.is_array() || row.size()!=2 || !row[0].is_string() || !row[1].is_object() || row[1].size()>128){
                    ws_reply_error(res,"Invalid scanner input");return;
                }
                auto id=row[0].get<std::string>();
                if(id.empty() || id.size()>sizeof(uintptr_t)*2 || id.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos){
                    ws_reply_error(res,"Invalid script address");return;
                }
                batch->inputs.emplace_back(strtoull(id.c_str(),nullptr,16),std::move(row[1]));
            }
            journal_scope scope("inspect","scan batch");
            if(!scope.ok){ws_reply_error(res,"Inspection paused. Check recovery.");return;}
            while(batch->rows.size()<batch->inputs.size()){
                if(req.is_connection_closed()) return;
                std::string out;
                if(!mt_call_string([batch,query](){
                    const auto end=now_seconds()+0.004;
                    do {
                        const auto& input=batch->inputs[batch->rows.size()];
                        batch->rows.push_back(probe_object_info(input.first,query,input.second));
                    } while(batch->rows.size()<batch->inputs.size() && now_seconds()<end);
                    return std::string();
                },out,10000)){ws_reply_error(res,"Scan interrupted. Resume the game.",503);return;}
            }
            res.set_content(batch->rows.dump(-1,' ',false,Json::error_handler_t::replace),"application/json");
        });

        svr.Get("/api/scanner/scripts",+[](const httplib::Request&, httplib::Response& res) {
            if (!mt_on_main_thread() && !mt_install()) { ws_reply_error(res,"Main thread unavailable. Resume the game.",503); return; }
            std::string out;
            if (!mt_call_string([]() -> std::string {
                journal_scope scope("inspect","scan scripts");
                if (!scope.ok) return R"({"error":"Inspection paused. Check recovery."})";
                return probe_scripts().dump();
            },out,10000)) { ws_reply_error(res,"Scan timed out. Resume the game.",503); return; }
            res.set_content(out,"application/json");
        });

        svr.Get("/api/instances",+[](const httplib::Request& req, httplib::Response& res) {
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            std::string a = req.get_param_value("a"), ns = req.get_param_value("ns"), n = req.get_param_value("n");
            bool include_inactive = req.has_param("inactive");
            std::string out;
            if (!mt_call_string([a, ns, n, include_inactive]() { return instances_json(a, ns, n, include_inactive); }, out, 10000)) out = "{\"instances\":[],\"error\":\"timeout\"}";
            res.set_content(out, "application/json");
        });

        svr.Get("/api/find_instances",+[](const httplib::Request& req, httplib::Response& res) {
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            std::string t = req.has_param("type") ? req.get_param_value("type") : "";
            std::string out;
            if (!mt_call_string([t]() { return find_instances_json(t); }, out, 10000)) out = "{\"instances\":[],\"error\":\"timeout\"}";
            res.set_content(out, "application/json");
        });

        svr.Get("/api/collection",+[](const httplib::Request& req, httplib::Response& res) {
            std::string s = req.get_param_value("addr");
            uintptr_t addr = strtoull(s.c_str(),nullptr,16);
            if (!addr) { ws_reply_error(res,"Supply the collection address from a field."); return; }
            std::string out;
            if (!mt_call_string([addr]() {
                journal_scope scope("inspect","collection");
                if (!scope.ok) return std::string(R"({"ok":false,"error":"Inspection paused. Check recovery."})");
                return collection_json(addr);
            },out,5000)) { ws_reply_error(res,"Collection timed out. Resume the game and retry.",503); return; }
            res.set_content(out,"application/json");
        });

        svr.Get("/api/object/info",+[](const httplib::Request& req, httplib::Response& res) {
            std::string s = req.get_param_value("addr");
            if (s.empty()) { res.set_content("{\"ok\":false}", "application/json"); return; }
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            uintptr_t addr = (uintptr_t)strtoull(s.c_str(), nullptr, 16);
            std::string out;
            bool fields = req.get_param_value("fields") == "1" || req.get_param_value("fields") == "true";
            bool numeric = req.get_param_value("numeric") == "1";
            ProbeQuery query;
            auto mode=req.get_param_value("mode");
            if(numeric && !query.parse(mode.empty()?"any":mode,req.get_param_value("q"))) {
                ws_reply_error(res,"Enter a finite number or 1–8 hex bytes with ?? wildcards"); return;
            }
            auto old=req.get_param_value("old");
            auto prior=old.empty()?nlohmann::json::object():nlohmann::json::parse(old,nullptr,false);
            if(!prior.is_object()){ws_reply_error(res,"Invalid previous scan");return;}
            if (!mt_call_string([addr,fields,numeric,query,prior]() {
                journal_scope scope("inspect","object info");
                if (!scope.ok) return std::string(R"({"ok":false,"error":"Inspection paused. Check recovery."})");
                if (numeric) {
                    return probe_object_info(addr,query,prior).dump(-1,' ',false,nlohmann::json::error_handler_t::replace);
                }
                return object_info_json(addr,fields);
            }, out, 10000)) out = "{\"ok\":false,\"error\":\"timeout\"}";
            res.set_content(out, "application/json");
        });

        svr.Get("/api/scene",+[](const httplib::Request& req, httplib::Response& res) {
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"error\":\"" + js_esc(mt_last_error()) + "\"}", "application/json");
                return;
            }
            bool force_refresh = req.has_param("refresh") && req.get_param_value("refresh") == "1";
            std::string out;
            if (!mt_call_string([force_refresh]() { return scene_json(force_refresh); }, out, 10000)) {
                res.status = 504;
                res.set_content("{\"error\":\"" + js_esc(out.empty() ? "main-thread scene enumeration failed" : out) + "\"}", "application/json");
                return;
            }
            uint64_t revision = scene_cache_revision();
            res.set_header("X-Scene-Revision", std::to_string(revision));
            res.set_header("Cache-Control", "no-store");
            if (req.has_param("since")) {
                uint64_t since = strtoull(req.get_param_value("since").c_str(), nullptr, 10);
                if (since == revision) {
                    res.status = 304;
                    return;
                }
            }
            res.set_content(out, "application/json");
        });

        svr.Get("/api/scene/inspect",+[](const httplib::Request& req, httplib::Response& res) {
            auto s = req.get_param_value("addr");
            if (s.empty()) { res.set_content("{}", "application/json"); return; }
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            uintptr_t ga = (uintptr_t)strtoull(s.c_str(), nullptr, 16);
            std::string out;
            if (!mt_call_string([ga]() {
                journal_scope operation("inspect");
                return operation.ok ? go_info_json(ga) : std::string(R"({"error":"Inspection paused. Check recovery."})");
            }, out, 10000)) out = "{\"error\":\"timeout\"}";
            res.set_content(out, "application/json");
        });

        svr.Get("/api/controller/inspect",+[](const httplib::Request& req, httplib::Response& res) {
            journal_scope operation("inspect");
            if (!operation.ok) { res.status = 409; res.set_content(R"({"error":"Paused. Check recovery and workspace storage."})", "application/json"); return; }
            attach_thread();
            uintptr_t addr = (uintptr_t)strtoull(req.get_param_value("addr").c_str(), nullptr, 16);
            std::string a = req.get_param_value("asm"), ns = req.get_param_value("ns"), cn = req.get_param_value("cls");

            if (cn.empty()) { res.set_content("{}", "application/json"); return; }
            Class start_cls(find_class_cached(ns.empty() ? cn : ns+"."+cn,a));
            if (!start_cls.IsValid()) { ws_reply_error(res,"Class missing. Check assembly and namespace.",404); return; }
            std::ostringstream j;
            const Il2CppClass* start_info = start_cls.GetClass();
            std::string full_asm = (start_info->image && is_valid_pointer(start_info->image) && is_valid_pointer(start_info->image->name)) ? start_info->image->name : "";
            j << "{\"addr\":\"" << std::hex << addr << std::dec << "\",\"name\":\"" << js_esc(cn) << "\",\"ns\":\"" << js_esc(ns) << "\",\"asm\":\"" << js_esc(full_asm) << "\",\"fields\":[";

            bool first_f = true;
            std::vector<std::string> seen;

            for (Class cur = start_cls; cur.IsValid() && cur.GetClass(); cur = cur.GetParent()) {
                auto* cn_ = cur.GetClass()->name;
                if (!cn_ || !is_valid_pointer(cn_)) break;
                if (strcmp(cn_, "Object") == 0 && cur.GetClass()->namespaze && strcmp(cur.GetClass()->namespaze, "System") == 0) break;

                for (auto& f : cur.GetFields(false)) {
                    try {
                        auto* fi = f.GetInfo();
                        if (!fi || !is_valid_pointer(fi) || !fi->type || !is_valid_pointer(fi->type)) continue;
                        bool f_static = (fi->type->attrs & 0x10) != 0;
                        if (!f_static && (!addr || !is_valid_pointer((void*)addr))) continue;
                        std::string fn = fi->name;
                        bool dup = false; for (auto& s : seen) if (s==fn) dup=true;
                        if (dup) continue; seen.push_back(fn);
                        std::string ft = type_name(fi->type);
                        bool ok = false;
                        std::string vs = read_field(ft, cur, f_static ? nullptr : (Il2CppObject*)addr, fn, nullptr, f_static, ok, fi->type);
                        if (ok) { if (!first_f) j << ","; first_f = false; j << "{\"name\":\"" << js_esc(fn) << "\",\"type\":\"" << ft << "\",\"val\":" << vs << ",\"isProp\":false,\"canWrite\":true,\"decl\":\"" << js_esc(cn_) << "\",\"static\":" << (f_static?"true":"false") << "}"; }
                    } catch(...) {}
                }

                for (auto& p : cur.GetProperties(false)) {
                    try {
                        auto* pi = p._data;
                        if (!pi || !is_valid_pointer(pi) || !pi->get) continue;
                        bool p_static = (pi->get->flags & 0x10) != 0;
                        if (!p_static && (!addr || !is_valid_pointer((void*)addr))) continue;
                        std::string pn = pi->name;
                        bool dup = false; for (auto& s : seen) if (s==pn) dup=true;
                        if (dup) continue; seen.push_back(pn);
                        std::string pt = (pi->get->return_type && is_valid_pointer(pi->get->return_type)) ? type_name(pi->get->return_type) : "?";
                        bool ok = false;
                        MethodBase getter(pi->get);
                        std::string vs = read_field(pt, cur, p_static ? nullptr : (Il2CppObject*)addr, pn, &getter, p_static, ok, pi->get->return_type);
                        if (ok) { if (!first_f) j << ","; first_f = false; j << "{\"name\":\"" << js_esc(pn) << "\",\"type\":\"" << pt << "\",\"val\":" << vs << ",\"isProp\":true,\"canWrite\":" << (pi->set?"true":"false") << ",\"decl\":\"" << js_esc(cn_) << "\",\"static\":" << (p_static?"true":"false") << "}"; }
                    } catch(...) {}
                }
            }

            j << "],\"methods\":[";
            bool first_m = true;
            for (Class cur = start_cls; cur.IsValid() && cur.GetClass(); cur = cur.GetParent()) {
                auto* cn_ = cur.GetClass()->name;
                if (!cn_ || !is_valid_pointer(cn_)) break;
                if (strcmp(cn_, "Object") == 0 && cur.GetClass()->namespaze && strcmp(cur.GetClass()->namespaze, "System") == 0) break;
                for (auto& m : cur.GetMethods(false)) {
                    auto* mi = m.GetInfo();
                    if (!m.IsValid() || !mi || !is_valid_pointer(mi) || !mi->name || !is_valid_pointer(mi->name)) continue;
                    if (!first_m) j << ","; first_m = false;
                    std::string ret_t = (mi->return_type && is_valid_pointer(mi->return_type)) ? type_name(mi->return_type) : "?";
                    char method_addr[32] = {};
                    if (mi->methodPointer) snprintf(method_addr, sizeof(method_addr), "%llX", (unsigned long long)((uintptr_t)mi->methodPointer & 0x00FFFFFFFFFFFFFFULL));
                    j << "{\"name\":\"" << js_esc(mi->name) << "\",\"ret\":\"" << js_esc(ret_t) << "\",\"s\":" << ((mi->flags&0x10)?"true":"false") << ",\"decl\":\"" << js_esc(cn_) << "\",\"addr\":\"" << method_addr << "\",\"params\":[";
                    int pcount = (int)mi->parameters_count;
                    for (int i = 0; i < pcount; i++) {
                        if (i>0) j<<",";
                        std::string pt = get_param_type_name(mi, i);
                        std::string pn = get_param_name(mi, i);
                        j << "{\"n\":\"" << js_esc(pn) << "\",\"t\":\"" << js_esc(pt) << "\"}";
                    }
                    j << "]}";
                }
            }
            j << "]}";
            res.set_content(j.str(), "application/json");
        });

        svr.Post("/api/scene/update",+[](const httplib::Request& req, httplib::Response& res) {
            uintptr_t addr = (uintptr_t)strtoull(json_val(req.body, "addr").c_str(), nullptr, 16);
            std::string object_type = json_val(req.body, "type");
            std::string property_name = json_val(req.body, "prop");
            std::string value = json_val(req.body, "val");
            std::string member_name = json_val(req.body, "prop2");
            std::string field_type = json_val(req.body, "ftype");
            std::string component_namespace = json_val(req.body, "compNs");
            std::string component_class = json_val(req.body, "compCls");
            std::string component_assembly = json_val(req.body, "compAsm");
            bool is_property = json_val(req.body, "isProp") == "true";
            if (!addr || !is_valid_pointer((void*)addr) || object_type.empty() || property_name.empty()) {
                res.status = 400;
                res.set_content("{\"ok\":false,\"error\":\"invalid request\"}", "application/json");
                return;
            }
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            std::string out;
            bool completed = mt_call_string([addr, object_type, property_name, value, member_name, field_type,
                                             component_namespace, component_class, component_assembly, is_property]() {
                attach_thread();
                Il2CppObject* object = resolve_component_by_addr(addr);
                Il2CppObject object_snapshot{};
                if (!object || !safe_copy_bytes(object, &object_snapshot, sizeof(object_snapshot)) || !object_snapshot.klass)
                    return std::string("{\"ok\":false,\"error\":\"stale object\"}");
                Il2CppClass* object_class = object_snapshot.klass;
                if (object_type == "gameobject") {
                    if (!scene_registry_contains(addr) || !il2cpp_class_has_base(object_class, "UnityEngine", "GameObject"))
                        return std::string("{\"ok\":false,\"error\":\"stale GameObject\"}");
                    try {
                        if (property_name == "active") {
                            Method<void> set_active(Class("UnityEngine", "GameObject").GetMethod("SetActive", 1));
                            if (!set_active.IsValid() || !method_has_pointer(set_active))
                                return std::string("{\"ok\":false,\"error\":\"GameObject.SetActive unavailable\"}");
                            set_active[object](value == "true");
                        } else if (property_name == "name") {
                            Method<void> set_name(Class("UnityEngine", "Object").GetMethod("set_name", 1));
                            if (!set_name.IsValid() || !method_has_pointer(set_name))
                                return std::string("{\"ok\":false,\"error\":\"Object.set_name unavailable\"}");
                            set_name[object](CreateMonoString(value));
                        } else {
                            return std::string("{\"ok\":false,\"error\":\"unsupported GameObject property\"}");
                        }
                        invalidate_scene_cache();
                        scene_registry_invalidate();
                        return std::string("{\"ok\":true}");
                    } catch (const std::exception& error) {
                        return std::string("{\"ok\":false,\"error\":\"") + js_esc(error.what()) + "\"}";
                    } catch (...) {
                        return std::string("{\"ok\":false,\"error\":\"GameObject update failed\"}");
                    }
                }
                if (object_type == "transform") {
                    if (!il2cpp_class_has_base(object_class, "UnityEngine", "Transform") || !scene_object_is_registered(object))
                        return std::string("{\"ok\":false,\"error\":\"stale Transform\"}");
                    try {
                        float x = 0.0f, y = 0.0f, z = 0.0f;
                        if (sscanf(value.c_str(), "[%f,%f,%f]", &x, &y, &z) != 3 ||
                            !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
                            return std::string("{\"ok\":false,\"error\":\"invalid Vector3 value\"}");
                        Vector3 vector{x, y, z};
                        const char* method_name = property_name == "p" ? "set_localPosition" :
                                                  property_name == "r" ? "set_localEulerAngles" :
                                                  property_name == "s" ? "set_localScale" : nullptr;
                        if (!method_name) return std::string("{\"ok\":false,\"error\":\"unsupported Transform property\"}");
                        Method<void> setter(Class("UnityEngine", "Transform").GetMethod(method_name, 1));
                        if (!setter.IsValid() || !method_has_pointer(setter))
                            return std::string("{\"ok\":false,\"error\":\"Transform setter unavailable\"}");
                        setter[object](vector);
                        invalidate_scene_cache();
                        return std::string("{\"ok\":true}");
                    } catch (const std::exception& error) {
                        return std::string("{\"ok\":false,\"error\":\"") + js_esc(error.what()) + "\"}";
                    } catch (...) {
                        return std::string("{\"ok\":false,\"error\":\"Transform update failed\"}");
                    }
                }
                if (object_type != "script" || !il2cpp_class_has_base(object_class, "UnityEngine", "Component") || !scene_object_is_registered(object))
                    return std::string("{\"ok\":false,\"error\":\"unsupported or stale scene component\"}");
                try {
                    if (property_name == "enabled") {
                        bool new_enabled = value == "true";
                        Class component_type(object_class);
                        auto set_enabled_on_component = [&](Il2CppObject* instance, bool enabled) {
                            for (Class current = component_type; current.IsValid() && current.GetClass(); current = current.GetParent()) {
                                auto* current_name = current.GetClass()->name;
                                if (!current_name || !is_valid_pointer(current_name) || strcmp(current_name, "Component") == 0 || strcmp(current_name, "Object") == 0) break;
                                auto enabled_property = current.GetProperty("enabled");
                                if (enabled_property.IsValid() && enabled_property._data && enabled_property._data->set) {
                                    Method<void> setter(enabled_property._data->set);
                                    setter.SetInstance(instance);
                                    setter(enabled);
                                    return true;
                                }
                            }
                            return false;
                        };
                        auto get_enabled_from_component = [&](Il2CppObject* instance, bool& enabled) {
                            for (Class current = component_type; current.IsValid() && current.GetClass(); current = current.GetParent()) {
                                auto* current_name = current.GetClass()->name;
                                if (!current_name || !is_valid_pointer(current_name) || strcmp(current_name, "Component") == 0 || strcmp(current_name, "Object") == 0) break;
                                auto enabled_property = current.GetProperty("enabled");
                                if (enabled_property.IsValid() && enabled_property._data && enabled_property._data->get) {
                                    Method<bool> getter(enabled_property._data->get);
                                    getter.SetInstance(instance);
                                    enabled = getter();
                                    return true;
                                }
                            }
                            return false;
                        };
                        if (new_enabled) {
                            bool already_enabled = false;
                            if (!get_enabled_from_component(object, already_enabled))
                                return std::string("{\"ok\":false,\"error\":\"Component.enabled getter unavailable\"}");
                            if (!already_enabled && !set_enabled_on_component(object, true))
                                return std::string("{\"ok\":false,\"error\":\"Component.enabled setter unavailable\"}");
                        } else if (!set_enabled_on_component(object, false)) {
                            return std::string("{\"ok\":false,\"error\":\"Component.enabled setter unavailable\"}");
                        }
                        invalidate_component_index();
                        return std::string("{\"ok\":true}");
                    }
                    if (member_name.empty() || field_type.empty())
                        return std::string("{\"ok\":false,\"error\":\"missing member metadata\"}");
                    Class start_class(object_class);
                    if (!start_class.IsValid()) {
                        start_class = component_assembly.empty()
                            ? Class(component_namespace.c_str(), component_class.c_str())
                            : Class(component_namespace.c_str(), component_class.c_str(), Image(component_assembly.c_str()));
                    }
                    if (!start_class.IsValid()) return std::string("{\"ok\":false,\"error\":\"component class unavailable\"}");
                    for (Class current = start_class; current.IsValid(); current = current.GetParent()) {
                        if (is_property) {
                            auto property = current.GetProperty(member_name.c_str());
                            if (property.IsValid() && property._data && property._data->set) {
                                MethodBase setter(property._data->set);
                                write_field(field_type, current, object, member_name, &setter, value);
                                return std::string("{\"ok\":true}");
                            }
                        } else {
                            auto field = current.GetField(member_name.c_str());
                            if (field.IsValid()) {
                                write_field(field_type, current, object, member_name, nullptr, value);
                                return std::string("{\"ok\":true}");
                            }
                        }
                    }
                    return std::string("{\"ok\":false,\"error\":\"member not found or not writable\"}");
                } catch (const std::exception& error) {
                    return std::string("{\"ok\":false,\"error\":\"") + js_esc(error.what()) + "\"}";
                } catch (...) {
                    return std::string("{\"ok\":false,\"error\":\"Component update failed\"}");
                }
            }, out, 10000);
            if (!completed) {
                res.status = 504;
                out = "{\"ok\":false,\"error\":\"main thread operation timed out\"}";
            }
            res.set_content(out, "application/json");
        });

        svr.Post("/api/instance/update",+[](const httplib::Request& req, httplib::Response& res) {
            attach_thread();
            uintptr_t addr = (uintptr_t)strtoull(json_val(req.body, "addr").c_str(), nullptr, 16);
            std::string a=json_val(req.body,"asm"), ns=json_val(req.body,"ns"), cn=json_val(req.body,"cls");
            std::string name=json_val(req.body,"name"), ft=json_val(req.body,"ftype"), val=json_val(req.body,"val");
            bool is_prop = json_val(req.body,"isProp") == "true";
            bool is_static_field = json_val(req.body,"isStatic") == "true";
            Il2CppObject* obj = is_static_field ? nullptr : resolve_component_by_addr(addr);
            if (obj || is_static_field) {
                try {
                    for (Class cur(ns.c_str(),cn.c_str(),Image(assembly_file_name(a))); cur.IsValid(); cur = cur.GetParent()) {
                        if (is_prop) {
                            auto p = cur.GetProperty(name.c_str());
                            if (p.IsValid() && p._data && p._data->set) { MethodBase s(p._data->set); write_field(ft,cur,obj,name,&s,val,is_static_field); break; }
                        } else {
                            auto f = cur.GetField(name.c_str());
                            if (f.IsValid()) { write_field(ft,cur,obj,name,nullptr,val,is_static_field); break; }
                        }
                    }
                } catch(...) {}
            }
            res.set_content("{\"ok\":true}", "application/json");
        });

        svr.Post("/api/scene/delete",+[](const httplib::Request& req, httplib::Response& res) {
            uintptr_t addr = (uintptr_t)strtoull(json_val(req.body, "addr").c_str(), nullptr, 16);
            LOGD("[Scene] Delete request addr=%p", (void*)addr);
            if (!addr) { res.status = 400; res.set_content("{\"ok\":false,\"error\":\"missing address\"}", "application/json"); return; }
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            std::string out;
            bool completed = mt_call_string([addr]() {
                attach_thread();
                Il2CppObject* obj = resolve_component_by_addr(addr);
                if (!obj || !il2cpp_class_has_base(obj->klass, "UnityEngine", "GameObject")) {
                    LOGE("[Scene] Delete rejected addr=%p: invalid GameObject", (void*)addr);
                    return std::string("{\"ok\":false,\"error\":\"invalid GameObject\"}");
                }
                auto* unity_object = reinterpret_cast<BNM::UnityEngine::Object*>(obj);
                if (!unity_object->IsValid()) {
                    LOGE("[Scene] Delete rejected addr=%p: Unity object is not alive", (void*)addr);
                    return std::string("{\"ok\":false,\"error\":\"GameObject is no longer valid\"}");
                }
                if (!scene_registry_ready()) {
                    return std::string("{\"ok\":false,\"error\":\"scene is refreshing, try again\"}");
                }
                if (!scene_registry_contains(addr)) {
                    return std::string("{\"ok\":false,\"error\":\"GameObject is not in the current scene registry\"}");
                }
                std::string target_name = "Unknown";
                std::string target_path;
                int target_instance_id = 0;
                bool target_active_self = false;
                bool target_active_hierarchy = false;
                int target_scene_handle = 0;
                int target_hide_flags = 0;
                try {
                    Class object_cls("UnityEngine", "Object");
                    Class game_object_cls("UnityEngine", "GameObject");
                    Class transform_cls("UnityEngine", "Transform");
                    Method<BNM::Structures::Mono::String*> get_name(object_cls.GetMethod("get_name", 0));
                    Method<int> get_instance_id(object_cls.GetMethod("GetInstanceID", 0));
                    Method<bool> get_active_self(game_object_cls.GetMethod("get_activeSelf", 0));
                    Method<bool> get_active_hierarchy(game_object_cls.GetMethod("get_activeInHierarchy", 0));
                    Method<int> get_flags(object_cls.GetMethod("get_hideFlags", 0));
                    Method<BNM::UnityEngine::SceneManagement::Scene> get_scene(game_object_cls.GetMethod("get_scene", 0));
                    Method<Il2CppObject*> get_transform(game_object_cls.GetMethod("get_transform", 0));
                    Method<Il2CppObject*> get_parent(transform_cls.GetMethod("get_parent", 0));
                    if (method_has_pointer(get_name)) {
                        auto* value = get_name[obj]();
                        if (value && is_valid_pointer(value)) target_name = value->str();
                    }
                    if (method_has_pointer(get_instance_id)) target_instance_id = get_instance_id[obj]();
                    if (method_has_pointer(get_active_self)) target_active_self = get_active_self[obj]();
                    if (method_has_pointer(get_active_hierarchy)) target_active_hierarchy = get_active_hierarchy[obj]();
                    if (method_has_pointer(get_flags)) target_hide_flags = get_flags[obj]();
                    if (method_has_pointer(get_scene)) target_scene_handle = get_scene[obj]().m_Handle;
                    if (method_has_pointer(get_transform) && method_has_pointer(get_parent)) {
                        Il2CppObject* tr = get_transform[obj]();
                        std::vector<std::string> path_parts;
                        for (int depth = 0; tr && is_valid_pointer(tr) && depth < 32; ++depth) {
                            std::string part = "?";
                            if (method_has_pointer(get_name)) {
                                auto* value = get_name[tr]();
                                if (value && is_valid_pointer(value)) part = value->str();
                            }
                            path_parts.push_back(part);
                            tr = get_parent[tr]();
                        }
                        for (auto it = path_parts.rbegin(); it != path_parts.rend(); ++it) {
                            if (!target_path.empty()) target_path += "/";
                            target_path += *it;
                        }
                    }
                } catch(...) {
                    LOGW("[Scene] Delete target metadata collection failed addr=%p", obj);
                }
                LOGD("[Scene] Delete target name=%s path=%s addr=%p instanceId=%d activeSelf=%d activeHierarchy=%d sceneHandle=%d hideFlags=0x%X",
                     target_name.c_str(), target_path.c_str(), obj, target_instance_id,
                     target_active_self ? 1 : 0, target_active_hierarchy ? 1 : 0,
                     target_scene_handle, target_hide_flags);

                if (is_protected_unity_object(target_scene_handle, target_hide_flags)) {
                    LOGW("[Scene] Delete rejected addr=%p: engine owned object sceneHandle=%d hideFlags=0x%X",
                         (void*)addr, target_scene_handle, target_hide_flags);
                    return std::string("{\"ok\":false,\"error\":\"engine owned object cannot be deleted\"}");
                }
                MethodBase destroy_base = find_destroy_object_method();
                if (!destroy_base.IsValid() || !method_has_pointer(destroy_base)) {
                    LOGE("[Scene] Delete rejected addr=%p: exact Object.Destroy(Object) method unavailable", (void*)addr);
                    return std::string("{\"ok\":false,\"error\":\"Object.Destroy(Object) unavailable\"}");
                }
                auto* destroy_info = destroy_base.GetInfo();
                LOGD("[Scene] Destroy call target=%p methodInfo=%p methodPointer=%p parameter=%s",
                     obj, destroy_info, destroy_info ? (void*)destroy_info->methodPointer : nullptr,
                     destroy_info ? get_param_type_name(destroy_info, 0).c_str() : "?");
                try {
                    freeze_bypass_guard bypass;
                    Method<void> destroy(destroy_base);
                    destroy(obj);
                    invalidate_component_index();
                    invalidate_scene_cache();
                    scene_registry_invalidate();
                    LOGD("[Scene] Destroy scheduled GameObject=%p", obj);
                    return std::string("{\"ok\":true,\"scheduled\":true}");
                } catch(...) {
                    LOGE("[Scene] Destroy failed for GameObject=%p", obj);
                    return std::string("{\"ok\":false,\"error\":\"Object.Destroy invocation failed\"}");
                }
            }, out, 5000);
            if (!completed) { res.status = 504; out = "{\"ok\":false,\"error\":\"main thread operation timed out\"}"; }
            res.set_content(out, "application/json");
        });

        svr.Post("/api/invoke",+[](const httplib::Request& req, httplib::Response& res) {
            std::string out;
            bool completed = mt_call_string([body=req.body]() -> std::string {
                journal_scope scope("inspect","method invocation");
                if (!scope.ok) return R"({"ok":false,"error":"Inspection paused. Check recovery."})";
                try {
                    auto result = invoke_method(body);
                    return nlohmann::json{{"ok",result.ok},{"value",result.val},{"error",result.err}}.dump(-1,' ',false,nlohmann::json::error_handler_t::replace);
                } catch (...) {
                    return R"({"ok":false,"error":"Invocation failed. Check argument types, ranges and receiver."})";
                }
            },out,10000);
            if (!completed) { ws_reply_error(res,"Main thread unavailable or timed out. Check state before retrying. "+out,503); return; }
            res.set_content(out,"application/json");
        });

        svr.Post("/api/loop/add",+[](const httplib::Request& req, httplib::Response& res) {
            auto e = std::make_shared<loop_entry>();
            e->addr         = json_val(req.body, "addr");
            e->asm_         = json_val(req.body, "asm");
            e->ns           = json_val(req.body, "ns");
            e->cls          = json_val(req.body, "cls");
            e->name         = json_val(req.body, "name");
            e->ftype        = json_val(req.body, "ftype");
            e->is_prop      = json_val(req.body, "isProp") == "true";
            e->val          = json_val(req.body, "val");
            int ms          = 0;
            try { ms = std::stoi(json_val(req.body, "interval")); } catch(...) {}
            if (ms < 50) ms = 100;
            e->interval_ms = ms;

            std::string id = e->addr + "_" + e->cls + "_" + e->name;
            {
                std::lock_guard<std::mutex> lk(g_loop_mtx);
                auto it = g_loops.find(id);
                if (it != g_loops.end()) it->second->active = false;
                g_loops[id] = e;
            }

            try {
                std::thread([e, id]() noexcept {
                    try {
                        il2cpp_thread_scope thread_scope;
                        while (e->active.load(std::memory_order_acquire)) {
                            apply_loop_entry(e);
                            std::this_thread::sleep_for(std::chrono::milliseconds(e->interval_ms));
                        }
                    } catch (const std::exception& error) {
                        LOGE("Loop worker exception: %s", error.what());
                    } catch (...) {
                        LOGE("Loop worker exception: unknown native exception");
                    }
                    e->active.store(false, std::memory_order_release);
                    try {
                        std::lock_guard<std::mutex> lk(g_loop_mtx);
                        auto it = g_loops.find(id);
                        if (it != g_loops.end() && it->second == e) g_loops.erase(it);
                    } catch (...) {
                    }
                }).detach();
            } catch (const std::exception& error) {
                e->active.store(false, std::memory_order_release);
                {
                    std::lock_guard<std::mutex> lk(g_loop_mtx);
                    auto it = g_loops.find(id);
                    if (it != g_loops.end() && it->second == e) g_loops.erase(it);
                }
                res.status = 503;
                res.set_content(std::string("{\"ok\":false,\"error\":\"") + js_esc(error.what()) + "\"}", "application/json");
                return;
            } catch (...) {
                e->active.store(false, std::memory_order_release);
                {
                    std::lock_guard<std::mutex> lk(g_loop_mtx);
                    auto it = g_loops.find(id);
                    if (it != g_loops.end() && it->second == e) g_loops.erase(it);
                }
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"unable to start loop worker\"}", "application/json");
                return;
            }

            std::ostringstream j;
            j << "{\"ok\":true,\"id\":\"" << js_esc(id) << "\"}";
            res.set_content(j.str(), "application/json");
        });

        svr.Post("/api/loop/remove",+[](const httplib::Request& req, httplib::Response& res) {
            std::string id = json_val(req.body, "id");
            std::lock_guard<std::mutex> lk(g_loop_mtx);
            auto it = g_loops.find(id);
            if (it != g_loops.end()) { it->second->active = false; g_loops.erase(it); }
            res.set_content("{\"ok\":true}", "application/json");
        });

        svr.Post("/api/loop/removeall",+[](const httplib::Request&, httplib::Response& res) {
            std::lock_guard<std::mutex> lk(g_loop_mtx);
            for (auto& kv : g_loops) kv.second->active = false;
            g_loops.clear();
            res.set_content("{\"ok\":true}", "application/json");
        });

        svr.Get("/api/loop/list",+[](const httplib::Request&, httplib::Response& res) {
            res.set_content(loop_list_json(), "application/json");
        });

        svr.Get("/api/logs",+[](const httplib::Request&, httplib::Response& res) {
            res.set_content(logs_json(), "application/json");
        });

        svr.Post("/api/logs/clear",+[](const httplib::Request&, httplib::Response& res) {
            std::lock_guard<std::mutex> lk(g_log_mtx);
            g_log_buffer.clear();
            res.set_content("{\"ok\":true}", "application/json");
        });

        svr.Post("/api/logs/add",+[](const httplib::Request& req, httplib::Response& res) {
            std::string msg = json_val(req.body, "msg");
            int level = 0;
            try { level = std::stoi(json_val(req.body, "level")); } catch(...) {}
            add_log_entry(msg, level);
            res.set_content("{\"ok\":true}", "application/json");
        });

        svr.Get("/api/timescale",+[](const httplib::Request&, httplib::Response& res) {
            attach_thread();
            float ts = 1.0f;
            try {
                Class time_cls("UnityEngine", "Time");
                if (time_cls.IsValid()) {
                    Method<float> get(time_cls.GetMethod("get_timeScale"));
                    if (get.IsValid()) ts = get();
                }
            } catch(...) {}
            res.set_content("{\"value\":" + std::to_string(ts) + "}", "application/json");
        });

        svr.Post("/api/timescale",+[](const httplib::Request& req, httplib::Response& res) {
            attach_thread();
            float val = 1.0f;
            try { val = std::stof(json_val(req.body, "value")); } catch(...) {}
            try {
                Class time_cls("UnityEngine", "Time");
                if (time_cls.IsValid()) {
                    Method<void> set(time_cls.GetMethod("set_timeScale", 1));
                    if (set.IsValid()) set(val);
                }
            } catch(...) {}
            res.set_content("{\"ok\":true}", "application/json");
        });

        svr.Post("/api/scene/destroy",+[](const httplib::Request& req, httplib::Response& res) {
            uintptr_t addr = (uintptr_t)strtoull(json_val(req.body, "addr").c_str(), nullptr, 16);
            if (!addr) { res.status = 400; res.set_content("{\"ok\":false,\"error\":\"missing address\"}", "application/json"); return; }
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            std::string out;
            bool completed = mt_call_string([addr]() {
                attach_thread();
                Il2CppObject* obj = resolve_component_by_addr(addr);
                if (!obj || !is_unity_object_instance(obj))
                    return std::string("{\"ok\":false,\"error\":\"invalid Unity object\"}");
                auto* unity_object = reinterpret_cast<BNM::UnityEngine::Object*>(obj);
                if (!unity_object->IsValid()) return std::string("{\"ok\":false,\"error\":\"Unity object is no longer valid\"}");
                MethodBase destroy_base = Class("UnityEngine", "Object").GetMethod("Destroy", 1);
                auto* destroy_info = destroy_base.GetInfo();
                if (!destroy_info || !destroy_info->methodPointer || !is_valid_pointer((const void*)destroy_info->methodPointer))
                    return std::string("{\"ok\":false,\"error\":\"Object.Destroy method unavailable\"}");
                try {
                    freeze_bypass_guard bypass;
                    Method<void> destroy(destroy_base);
                    destroy(obj);
                    invalidate_component_index();
                    invalidate_scene_cache();
                    LOGD("[Scene] Destroy scheduled UnityObject=%p", obj);
                    return std::string("{\"ok\":true,\"scheduled\":true}");
                } catch(...) {
                    LOGE("[Scene] Destroy failed for UnityObject=%p", obj);
                    return std::string("{\"ok\":false,\"error\":\"Object.Destroy invocation failed\"}");
                }
            }, out, 5000);
            if (!completed) { res.status = 504; out = "{\"ok\":false,\"error\":\"main thread operation timed out\"}"; }
            res.set_content(out, "application/json");
        });

        svr.Post("/api/scene/create",+[](const httplib::Request& req, httplib::Response& res) {
            std::string name = json_val(req.body, "name");
            if (name.empty()) name = "New GameObject";
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            std::string out;
            bool completed = mt_call_string([name]() {
                attach_thread();
                try {
                    Class go_cls("UnityEngine", "GameObject");
                    if (!go_cls.IsValid()) return std::string("{\"ok\":false,\"error\":\"GameObject class unavailable\"}");
                    Il2CppObject* new_go = go_cls.CreateNewObjectParameters(CreateMonoString(name.c_str()));
                    if (!new_go || !is_object_alive(new_go)) return std::string("{\"ok\":false,\"error\":\"Failed to create GameObject\"}");
                    invalidate_scene_cache();
                    scene_registry_invalidate();
                    std::ostringstream result;
                    result << "{\"ok\":true,\"addr\":\"" << std::hex << (uintptr_t)new_go << "\"}";
                    return result.str();
                } catch (const std::exception& error) {
                    return std::string("{\"ok\":false,\"error\":\"") + js_esc(error.what()) + "\"}";
                } catch (...) {
                    return std::string("{\"ok\":false,\"error\":\"GameObject creation failed\"}");
                }
            }, out, 10000);
            if (!completed) {
                res.status = 504;
                out = "{\"ok\":false,\"error\":\"main thread operation timed out\"}";
            }
            res.set_content(out, "application/json");
        });

        svr.Post("/api/scene/addcomponent",+[](const httplib::Request& req, httplib::Response& res) {
            uintptr_t addr = (uintptr_t)strtoull(json_val(req.body, "addr").c_str(), nullptr, 16);
            std::string type_name_ = json_val(req.body, "type");
            if (!addr || !is_valid_pointer((void*)addr) || type_name_.empty()) {
                res.status = 400;
                res.set_content("{\"ok\":false,\"error\":\"invalid request\"}", "application/json");
                return;
            }
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            std::string out;
            bool completed = mt_call_string([addr, type_name_]() {
                attach_thread();
                if (!scene_registry_contains(addr)) return std::string("{\"ok\":false,\"error\":\"stale address\"}");
                Il2CppObject* go = resolve_component_by_addr(addr);
                Il2CppObject go_snapshot{};
                if (!go || !safe_copy_bytes(go, &go_snapshot, sizeof(go_snapshot)) ||
                    !il2cpp_class_has_base(go_snapshot.klass, "UnityEngine", "GameObject"))
                    return std::string("{\"ok\":false,\"error\":\"stale GameObject\"}");
                try {
                    Il2CppObject* type_obj = sys_type_of(type_name_);
                    if (!type_obj) type_obj = sys_type_of(type_name_ + ", UnityEngine.CoreModule");
                    if (!type_obj) type_obj = sys_type_of(type_name_ + ", UnityEngine");
                    if (!type_obj) type_obj = sys_type_of(type_name_ + ", Assembly-CSharp");
                    if (!type_obj) return std::string("{\"ok\":false,\"error\":\"component type not found\"}");
                    Class go_cls("UnityEngine", "GameObject");
                    Method<Il2CppObject*> add_comp(go_cls.GetMethod("AddComponent", 1));
                    if (!add_comp.IsValid() || !method_has_pointer(add_comp)) return std::string("{\"ok\":false,\"error\":\"AddComponent overload unavailable\"}");
                    Il2CppObject* component = add_comp[go](type_obj);
                    if (!component || !is_object_alive(component)) return std::string("{\"ok\":false,\"error\":\"AddComponent returned an invalid object\"}");
                    invalidate_component_index();
                    std::ostringstream result;
                    result << "{\"ok\":true,\"addr\":\"" << std::hex << (uintptr_t)component << "\"}";
                    return result.str();
                } catch (const std::exception& error) {
                    return std::string("{\"ok\":false,\"error\":\"") + js_esc(error.what()) + "\"}";
                } catch (...) {
                    return std::string("{\"ok\":false,\"error\":\"Failed to add component\"}");
                }
            }, out, 10000);
            if (!completed) {
                res.status = 504;
                out = "{\"ok\":false,\"error\":\"main thread operation timed out\"}";
            }
            res.set_content(out, "application/json");
        });

        svr.Post("/api/scene/removecomponent",+[](const httplib::Request& req, httplib::Response& res) {
            uintptr_t addr = (uintptr_t)strtoull(json_val(req.body, "addr").c_str(), nullptr, 16);
            LOGD("[Scene] Remove component request addr=%p", (void*)addr);
            if (!addr) { res.status = 400; res.set_content("{\"ok\":false,\"error\":\"missing address\"}", "application/json"); return; }
            if (!mt_on_main_thread() && !mt_install()) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"main thread dispatcher unavailable\"}", "application/json");
                return;
            }
            std::string out;
            bool completed = mt_call_string([addr]() {
                attach_thread();
                Il2CppObject* obj = resolve_component_by_addr(addr);
                if (!obj || !scene_object_is_registered(obj) || !il2cpp_class_has_base(obj->klass, "UnityEngine", "Component")) {
                    LOGE("[Scene] Remove component rejected addr=%p: invalid Component", (void*)addr);
                    return std::string("{\"ok\":false,\"error\":\"invalid Component\"}");
                }
                if (il2cpp_class_has_base(obj->klass, "UnityEngine", "Transform")) {
                    LOGE("[Scene] Remove component rejected addr=%p: Transform is mandatory", (void*)addr);
                    return std::string("{\"ok\":false,\"error\":\"Transform cannot be removed separately\"}");
                }
                auto* unity_object = reinterpret_cast<BNM::UnityEngine::Object*>(obj);
                if (!unity_object->IsValid()) {
                    LOGE("[Scene] Remove component rejected addr=%p: Unity object is not alive", (void*)addr);
                    return std::string("{\"ok\":false,\"error\":\"Component is no longer valid\"}");
                }
                MethodBase destroy_base = find_destroy_object_method();
                if (!destroy_base.IsValid() || !method_has_pointer(destroy_base)) {
                    LOGE("[Scene] Remove component rejected addr=%p: exact Object.Destroy(Object) unavailable", (void*)addr);
                    return std::string("{\"ok\":false,\"error\":\"Object.Destroy(Object) unavailable\"}");
                }
                try {
                    freeze_bypass_guard bypass;
                    Method<void> destroy(destroy_base);
                    destroy(obj);
                    invalidate_component_index();
                    LOGD("[Scene] Destroy scheduled Component=%p class=%s", obj,
                         obj->klass->name && is_valid_pointer(obj->klass->name) ? obj->klass->name : "<invalid>");
                    return std::string("{\"ok\":true,\"scheduled\":true}");
                } catch(...) {
                    LOGE("[Scene] Destroy failed for Component=%p", obj);
                    return std::string("{\"ok\":false,\"error\":\"Object.Destroy invocation failed\"}");
                }
            }, out, 5000);
            if (!completed) { res.status = 504; out = "{\"ok\":false,\"error\":\"main thread operation timed out\"}"; }
            res.set_content(out, "application/json");
        });

        svr.Get("/api/dump/assemblies",+[](const httplib::Request&, httplib::Response& res) {
            attach_thread();
            nlohmann::json result = nlohmann::json::array();
            try {
                for (auto& image : Image::GetImages()) {
                    Il2CppImage* info = image.GetInfo();
                    if (!image.IsValid() || !info || !is_valid_pointer(info) || !is_readable(info, sizeof(Il2CppImage)) || !info->name || !is_valid_pointer(info->name)) continue;
                    nlohmann::json item;
                    item["name"] = dummy_dll_builder::image_file_name(info);
                    item["included_by_default"] = !dummy_is_core_assembly(info->name);
                    item["class_count"] = info->typeCount;
                    item["assembly"] = dummy_dll_builder::image_assembly_name(info);
                    result.push_back(std::move(item));
                }
            } catch (...) {
                res.status = 500;
                result = nlohmann::json::object({{"error", "assembly enumeration failed"}});
            }
            res.set_content(result.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), "application/json");
        });

        svr.Get("/api/dump",+[](const httplib::Request& req, httplib::Response& res) {
            journal_scope operation("assembly");
            if (!operation.ok) { assembly_export_error(res, operation); return; }
            il2cpp_thread_scope thread_scope;
            std::set<std::string> include_names = dummy_parse_name_set(req.get_param_value("include"));
            std::set<std::string> exclude_names = dummy_parse_name_set(req.get_param_value("exclude"));
            bool include_all = req.has_param("all") && req.get_param_value("all") == "1";
            bool advanced = req.has_param("advanced") && req.get_param_value("advanced") == "1";

            std::vector<Il2CppImage*> selected_images;
            std::vector<std::pair<std::string, std::string>> failed_images;
            try {
                for (auto& image : Image::GetImages()) {
                    try {
                        Il2CppImage* info = image.GetInfo();
                        if (!image.IsValid() || !info || !is_valid_pointer(info) ||
                            !is_readable(info, sizeof(Il2CppImage)) || !info->name || !is_valid_pointer(info->name)) continue;
                        std::string file_name = dummy_dll_builder::image_file_name(info);
                        std::string normalized_name = dummy_lower(file_name);
                        std::string assembly_name = dummy_lower(dummy_dll_builder::image_assembly_name(info));
                        if (exclude_names.count(normalized_name) || exclude_names.count(assembly_name)) continue;
                        if (!include_names.empty() && !include_names.count(normalized_name) && !include_names.count(assembly_name)) continue;
                        if (include_names.empty() && !include_all && dummy_is_core_assembly(file_name)) continue;
                        selected_images.push_back(info);
                    } catch (const std::exception& error) {
                        failed_images.emplace_back("<unknown>", error.what() ? error.what() : "image enumeration failed");
                    } catch (...) {
                        failed_images.emplace_back("<unknown>", "image enumeration failed");
                    }
                }
            } catch (const std::exception& error) {
                failed_images.emplace_back("<enumeration>", error.what() ? error.what() : "assembly enumeration failed");
            } catch (...) {
                failed_images.emplace_back("<enumeration>", "assembly enumeration failed");
            }

            auto runtime_values = std::make_shared<dummy_runtime_snapshot_context>();
            bool runtime_snapshot_ready = !advanced;
            if (advanced && !selected_images.empty()) {
                std::unordered_set<const Il2CppImage*> selected_set;
                selected_set.reserve(selected_images.size());
                for (Il2CppImage* selected_image : selected_images) selected_set.insert(selected_image);
                auto collect_runtime_values = [selected_set, runtime_values]() -> std::string {
                    attach_thread();
                    dummy_collect_runtime_values(selected_set, *runtime_values);
                    return "ok";
                };
                if (!mt_on_main_thread()) {
                    if (mt_install()) {
                        std::string collect_result;
                        runtime_snapshot_ready = mt_call_string(collect_runtime_values, collect_result, 30000);
                        if (!runtime_snapshot_ready)
                            failed_images.emplace_back("<runtime_snapshot>", collect_result.empty() ? "main-thread runtime snapshot failed" : collect_result);
                    } else {
                        failed_images.emplace_back("<runtime_snapshot>", "main-thread dispatcher unavailable; continuing without runtime values");
                    }
                } else {
                    try {
                        collect_runtime_values();
                        runtime_snapshot_ready = true;
                    } catch (const std::exception& error) {
                        failed_images.emplace_back("<runtime_snapshot>", error.what() ? error.what() : "runtime snapshot failed");
                    } catch (...) {
                        failed_images.emplace_back("<runtime_snapshot>", "runtime snapshot failed");
                    }
                }
            }

            std::ostringstream out;
            if (advanced) {
                out << dummy_runtime_snapshot_attribute_source();
                out << dummy_arm64_method_analysis_attribute_source();
            }
            size_t completed_images = 0;
            const auto dump_segments = dump_loaded_segments();
            for (Il2CppImage* info : selected_images) {
                std::string file_name = "<unknown>";
                try {
                    file_name = dummy_dll_builder::image_file_name(info);
                    std::string dump_error;
                    std::string source = dummy_build_dump_cs(info, advanced, advanced && runtime_snapshot_ready ? runtime_values.get() : nullptr, &dump_error, dump_segments);
                    if (source.empty()) {
                        failed_images.emplace_back(file_name, dump_error.empty() ? "assembly produced no source" : dump_error);
                        LOGW("[Dump] Assembly skipped name=%s error=%s", file_name.c_str(), dump_error.c_str());
                        continue;
                    }
                    out << source << "\n";
                    ++completed_images;
                    if (!dump_error.empty())
                        failed_images.emplace_back(file_name, dump_error);
                } catch (const std::exception& error) {
                    failed_images.emplace_back(file_name, error.what() ? error.what() : "assembly dump failed");
                    LOGE("[Dump] Assembly failed name=%s error=%s", file_name.c_str(), error.what() ? error.what() : "unknown");
                } catch (...) {
                    failed_images.emplace_back(file_name, "unknown assembly dump failure");
                    LOGE("[Dump] Assembly failed name=%s", file_name.c_str());
                }
            }

            if (completed_images == 0 && !selected_images.empty()) res.status = 500;
            if (selected_images.empty() && failed_images.empty()) res.status = 404;
            res.set_header("X-BNMExplorer-Dump-Mode", advanced ? "advanced" : "basic");
            res.set_header("X-BNMExplorer-Dump-Completed", std::to_string(completed_images));
            res.set_header("X-BNMExplorer-Dump-Selected", std::to_string(selected_images.size()));
            res.set_header("X-BNMExplorer-Dump-Failed", std::to_string(failed_images.size()));
            res.set_header("X-BNMExplorer-Dump-Partial", (!failed_images.empty() || (advanced && !runtime_snapshot_ready)) ? "1" : "0");
            res.set_header("Content-Disposition", "attachment; filename=\"dump.cs\"");
            res.set_content(out.str(), "text/plain; charset=utf-8");
        });

#ifdef BNM_NO_DUMMY_DLL
        svr.Get("/api/dump/dummy.zip", +[](const httplib::Request&, httplib::Response& res) {
            res.status = 501;
            res.set_content("DummyDLL disabled in this build", "text/plain");
        });
#else
        svr.Get("/api/dump/dummy.zip",+[](const httplib::Request& req, httplib::Response& res) {
            journal_scope operation("assembly");
            if (!operation.ok) { assembly_export_error(res, operation); return; }
            il2cpp_thread_scope thread_scope;
            std::set<std::string> include_names = dummy_parse_name_set(req.get_param_value("include"));
            std::set<std::string> exclude_names = dummy_parse_name_set(req.get_param_value("exclude"));
            bool include_all = req.has_param("all") && req.get_param_value("all") == "1";
            bool advanced = req.has_param("advanced") && req.get_param_value("advanced") == "1";
            std::vector<std::pair<std::string, std::vector<uint8_t>>> package_files;
            std::vector<Il2CppImage*> loaded_images;
            std::vector<Il2CppImage*> selected_images;
            nlohmann::json manifest;
            manifest["format"] = "BNMExplorer DummyDll";
            manifest["version"] = 2;
            manifest["architecture"] = "arm64-v8a";
            manifest["advanced_dump"] = advanced;
            manifest["safe_mode"] = true;
            manifest["reconstruction"] = advanced ? "partial ARM64-derived method metadata and verified accessor IL" : "metadata stubs";
            manifest["assemblies"] = nlohmann::json::array();
            manifest["failed"] = nlohmann::json::array();
            manifest["warnings"] = nlohmann::json::array();
            std::ostringstream combined_dump;
            bool runtime_snapshot_ready = !advanced;
            try {
                size_t image_index = 0;
                for (auto& image : Image::GetImages()) {
                    ++image_index;
                    try {
                        Il2CppImage* info = image.GetInfo();
                        if (!image.IsValid() || !info || !is_valid_pointer(info) || !is_readable(info, sizeof(Il2CppImage)) || !info->name || !is_valid_pointer(info->name)) continue;
                        loaded_images.push_back(info);
                        std::string file_name = dummy_dll_builder::image_file_name(info);
                        std::string normalized_name = dummy_lower(file_name);
                        std::string assembly_name = dummy_lower(dummy_dll_builder::image_assembly_name(info));
                        if (exclude_names.count(normalized_name) || exclude_names.count(assembly_name)) continue;
                        if (!include_names.empty() && !include_names.count(normalized_name) && !include_names.count(assembly_name)) continue;
                        if (include_names.empty() && !include_all && dummy_is_core_assembly(file_name)) continue;
                        selected_images.push_back(info);
                    } catch (const std::exception& error) {
                        manifest["failed"].push_back({{"name", "<image_" + std::to_string(image_index) + ">"}, {"stage", "enumeration"}, {"error", error.what() ? error.what() : "assembly enumeration failed"}});
                    } catch (...) {
                        manifest["failed"].push_back({{"name", "<image_" + std::to_string(image_index) + ">"}, {"stage", "enumeration"}, {"error", "assembly enumeration failed"}});
                    }
                }
                auto runtime_values = std::make_shared<dummy_runtime_snapshot_context>();
                if (advanced) {
                    std::unordered_set<const Il2CppImage*> selected_set;
                    selected_set.reserve(selected_images.size());
                    for (Il2CppImage* selected_image : selected_images) selected_set.insert(selected_image);
                    auto collect_runtime_values = [selected_set, runtime_values]() -> std::string {
                        attach_thread();
                        dummy_collect_runtime_values(selected_set, *runtime_values);
                        return "ok";
                    };
                    if (!mt_on_main_thread()) {
                        if (!mt_install()) {
                            manifest["warnings"].push_back("Main-thread dispatcher unavailable; advanced runtime snapshots were skipped");
                        } else {
                            std::string collect_result;
                            runtime_snapshot_ready = mt_call_string(collect_runtime_values, collect_result, 30000);
                            if (!runtime_snapshot_ready)
                                manifest["warnings"].push_back(collect_result.empty() ? "Advanced runtime snapshot collection failed" : collect_result);
                        }
                    } else {
                        try {
                            collect_runtime_values();
                            runtime_snapshot_ready = true;
                        } catch (const std::exception& error) {
                            manifest["warnings"].push_back(error.what() ? error.what() : "Advanced runtime snapshot collection failed");
                        } catch (...) {
                            manifest["warnings"].push_back("Advanced runtime snapshot collection failed");
                        }
                    }
                    combined_dump << dummy_runtime_snapshot_attribute_source();
                    combined_dump << dummy_arm64_method_analysis_attribute_source();
                }

                const auto dump_segments = dump_loaded_segments();
                for (Il2CppImage* info : selected_images) {
                    std::string file_name = dummy_dll_builder::image_file_name(info);
                    try {
                        dummy_dll_builder builder;
                        builder.initialize(info, loaded_images);
                        if (advanced) {
                            builder.advanced_dump = true;
                            dummy_prepare_advanced_method_sources(builder);
                            if (runtime_snapshot_ready) dummy_prepare_runtime_field_descriptions(builder, *runtime_values);
                        }
                        std::vector<uint8_t> image_bytes = builder.build_pe();
                        if (image_bytes.empty() || image_bytes.size() > 64u * 1024u * 1024u) throw std::runtime_error("invalid or oversized output");
                        package_files.emplace_back("DummyDll/" + file_name, std::move(image_bytes));
                        nlohmann::json item;
                        item["name"] = file_name;
                        item["types"] = builder.classes.size();
                        item["fields"] = builder.fields.size();
                        item["methods"] = builder.methods.size();
                        item["properties"] = builder.properties.size();
                        item["events"] = builder.events.size();
                        item["reconstructed_methods"] = builder.recovered_method_sources.size();
                        item["runtime_snapshot_fields"] = builder.runtime_field_descriptions.size();
                        item["advanced_dump"] = advanced;
                        manifest["assemblies"].push_back(std::move(item));
                    } catch (const std::exception& error) {
                        manifest["failed"].push_back({{"name", file_name}, {"error", error.what()}});
                    } catch (...) {
                        manifest["failed"].push_back({{"name", file_name}, {"error", "assembly export failed"}});
                    }
                    try {
                        std::string dump_error;
                        std::string source = dummy_build_dump_cs(info, advanced, advanced && runtime_snapshot_ready ? runtime_values.get() : nullptr, &dump_error, dump_segments);
                        if (source.empty()) {
                            manifest["failed"].push_back({{"name", file_name}, {"stage", "dump_cs"}, {"error", dump_error.empty() ? "assembly produced no source" : dump_error}});
                        } else {
                            combined_dump << source << "\n";
                            if (!dump_error.empty()) manifest["failed"].push_back({{"name", file_name}, {"stage", "dump_cs_partial"}, {"error", dump_error}});
                            if (advanced) {
                                std::string sidecar_name = file_name;
                                if (sidecar_name.size() >= 4 && sidecar_name.substr(sidecar_name.size() - 4) == ".dll")
                                    sidecar_name.resize(sidecar_name.size() - 4);
                                std::string sidecar_source = dummy_runtime_snapshot_attribute_source();
                                sidecar_source += dummy_arm64_method_analysis_attribute_source();
                                sidecar_source += source;
                                std::vector<uint8_t> sidecar(sidecar_source.begin(), sidecar_source.end());
                                package_files.emplace_back("Reconstructed/" + sidecar_name + ".cs", std::move(sidecar));
                            }
                        }
                    } catch (const std::exception& error) {
                        manifest["failed"].push_back({{"name", file_name}, {"stage", "dump_cs"}, {"error", error.what() ? error.what() : "assembly source generation failed"}});
                    } catch (...) {
                        manifest["failed"].push_back({{"name", file_name}, {"stage", "dump_cs"}, {"error", "assembly source generation failed"}});
                    }
                }
            } catch (...) {
                manifest["error"] = "assembly enumeration failed";
            }
            std::string dump_text = combined_dump.str();
            package_files.emplace_back("dump.cs", std::vector<uint8_t>(dump_text.begin(), dump_text.end()));
            std::string manifest_text = manifest.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
            package_files.emplace_back("manifest.json", std::vector<uint8_t>(manifest_text.begin(), manifest_text.end()));
            manifest["selected_assemblies"] = selected_images.size();
            manifest["runtime_snapshot_available"] = runtime_snapshot_ready;
            manifest["exported_assemblies"] = manifest["assemblies"].size();
            manifest["failed_entries"] = manifest["failed"].size();
            std::string final_manifest = manifest.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
            for (auto& package_file : package_files) {
                if (package_file.first == "manifest.json") {
                    package_file.second.assign(final_manifest.begin(), final_manifest.end());
                    break;
                }
            }
            std::vector<uint8_t> zip;
            try {
                zip = dummy_build_zip(package_files);
            } catch (const std::exception& error) {
                res.status = 500;
                res.set_content(std::string("DummyDll archive creation failed: ") + (error.what() ? error.what() : "unknown error"), "text/plain; charset=utf-8");
                return;
            } catch (...) {
                res.status = 500;
                res.set_content("DummyDll archive creation failed", "text/plain; charset=utf-8");
                return;
            }
            if (zip.empty() || zip.size() > 128u * 1024u * 1024u) {
                res.status = 413;
                res.set_content("DummyDll archive exceeds the export size limit", "text/plain; charset=utf-8");
                return;
            }
            res.set_header("Content-Disposition", advanced
                ? "attachment; filename=\"BNMExplorer-DummyDll-Advanced.zip\""
                : "attachment; filename=\"BNMExplorer-DummyDll.zip\"");
            res.set_content(reinterpret_cast<const char*>(zip.data()), zip.size(), "application/zip");
        });

#endif
        svr.Get("/api/scene/addable",+[](const httplib::Request&, httplib::Response& res) {
            attach_thread();
            std::ostringstream j;
            j << "{";
            bool first_cat = true;
            static const struct { const char* cat; const char* ns; const char* name; } known[] = {
                    {"Physics","UnityEngine","Rigidbody"},{"Physics","UnityEngine","BoxCollider"},{"Physics","UnityEngine","SphereCollider"},
                    {"Physics","UnityEngine","CapsuleCollider"},{"Physics","UnityEngine","MeshCollider"},{"Physics","UnityEngine","CharacterController"},
                    {"Physics","UnityEngine","WheelCollider"},{"Physics","UnityEngine","Rigidbody2D"},{"Physics","UnityEngine","BoxCollider2D"},
                    {"Physics","UnityEngine","CircleCollider2D"},{"Physics","UnityEngine","PolygonCollider2D"},{"Physics","UnityEngine","CapsuleCollider2D"},
                    {"Rendering","UnityEngine","MeshRenderer"},{"Rendering","UnityEngine","MeshFilter"},{"Rendering","UnityEngine","SkinnedMeshRenderer"},
                    {"Rendering","UnityEngine","SpriteRenderer"},{"Rendering","UnityEngine","LineRenderer"},{"Rendering","UnityEngine","TrailRenderer"},
                    {"Rendering","UnityEngine","Camera"},{"Rendering","UnityEngine","Light"},
                    {"Audio","UnityEngine","AudioSource"},{"Audio","UnityEngine","AudioListener"},{"Audio","UnityEngine","AudioReverbZone"},
                    {"Animation","UnityEngine","Animator"},{"Animation","UnityEngine","Animation"},{"Animation","UnityEngine","ParticleSystem"},
                    {"Navigation","UnityEngine","NavMeshAgent"},{"Navigation","UnityEngine","NavMeshObstacle"},
                    {"UI","UnityEngine.UI","Text"},{"UI","UnityEngine.UI","Image"},{"UI","UnityEngine.UI","Button"},
                    {"UI","UnityEngine.UI","Toggle"},{"UI","UnityEngine.UI","Slider"},{"UI","UnityEngine.UI","InputField"},
                    {"UI","UnityEngine.UI","Canvas"},{"UI","UnityEngine","CanvasGroup"},
                    {nullptr,nullptr,nullptr}
            };
            std::map<std::string, std::vector<std::pair<std::string,std::string>>> cats;
            for (int i = 0; known[i].cat; i++) {
                Class c(known[i].ns, known[i].name);
                if (c.IsValid()) cats[known[i].cat].push_back({std::string(known[i].ns) + "." + known[i].name, known[i].name});
            }
            for (auto& img : Image::GetImages()) {
                auto* d = img.GetInfo();
                if (!img.IsValid() || !d || !is_valid_pointer(d) || !d->name || !is_valid_pointer(d->name)) continue;
                if (strstr(d->name, "Assembly-CSharp") == nullptr && strstr(d->name, "Assembly-CSharp-firstpass") == nullptr) continue;
                for (auto& cls : img.GetClasses(false)) {
                    auto* r = cls.GetClass();
                    if (!cls.IsValid() || !r || !is_valid_pointer(r) || !r->name || !is_valid_pointer(r->name)) continue;
                    bool is_mono = false;
                    for (auto* cur = r; cur && is_valid_pointer(cur); cur = cur->parent)
                        if (cur->name && is_valid_pointer(cur->name) && strcmp(cur->name, "MonoBehaviour") == 0) { is_mono = true; break; }
                    if (!is_mono) continue;
                    std::string ns = (r->namespaze && is_valid_pointer(r->namespaze)) ? r->namespaze : "";
                    std::string full_name = ns.empty() ? r->name : ns + "." + r->name;
                    cats["Scripts"].push_back({full_name, r->name});
                }
            }
            for (auto& kv : cats) {
                if (!first_cat) j << ","; first_cat = false;
                j << "\"" << js_esc(kv.first) << "\":[";
                bool first = true;
                for (auto& p : kv.second) {
                    if (!first) j << ","; first = false;
                    j << "{\"full\":\"" << js_esc(p.first) << "\",\"name\":\"" << js_esc(p.second) << "\"}";
                }
                j << "]";
            }
            j << "}";
            res.set_content(j.str(), "application/json");
        });

        svr.Post("/api/lua/exec",+[](const httplib::Request& req, httplib::Response& res) {
            try {
                std::string code = json_val(req.body, "code");
                if (code.empty()) { res.set_content("{\"output\":\"Error: empty code\"}", "application/json"); return; }
                std::string out = execute_lua_bnm(code);
                std::ostringstream j;
                j << "{\"output\":\"" << js_esc(out) << "\"}";
                res.set_content(j.str(), "application/json");
            } catch (...) {
                res.set_content("{\"output\":\"Error: native crash in executor\"}", "application/json");
            }
        });

        svr.Post("/api/lua/check",+[](const httplib::Request& req, httplib::Response& res) {
            res.set_content(native_guard::check_lua(req.body,res.status),"application/json");
        });

        svr.Post("/api/lua/stop",+[](const httplib::Request&, httplib::Response& res) {
            stop_lua_bnm();
            res.set_content("{\"ok\":true}", "application/json");
        });

        svr.Post("/api/lua/reset",+[](const httplib::Request&, httplib::Response& res) {
            std::string error;
            if (!reset_lua_bnm(error)) {
                res.status = 503;
                res.set_content("{\"ok\":false,\"error\":\"" + js_esc(error) + "\"}", "application/json");
                return;
            }
            res.set_content("{\"ok\":true}", "application/json");
        });

        svr.Get("/api/lua/poll",+[](const httplib::Request&, httplib::Response& res) {
            std::ostringstream j;
            j << "{\"output\":\"" << js_esc(poll_lua_bnm_output()) << "\"}";
            res.set_content(j.str(), "application/json");
        });

        register_branch_routes(svr);
        register_dump_routes(svr);
        register_calls_routes(svr);
        svr.Get("/api/native", [](const httplib::Request& req, httplib::Response& res) {
            auto data = native_query(req.get_param_value("q"),req.get_param_value("action"),
                strtoull(req.get_param_value("offset").c_str(), nullptr, 10));
            if (data.contains("rows")) {
                static const auto package = ws_read_package_name();
                data["package"] = package;
                data["rewind"] = rewind_enabled();
            }
            calls_reply(res,data);
        });
        svr.Post("/api/native/debug", [](const httplib::Request& req, httplib::Response& res) {
            calls_reply(res,native_control(req.get_param_value("action"),req.get_param_value("address"),req.get_param_value("value"),req.get_param_value("confirm_main") == "1"));
        });
        svr.Get("/api/native/patches", [](const httplib::Request&, httplib::Response& res) {
            calls_reply(res, native_edit("list", "", ""));
        });
        svr.Post("/api/native/patch", [](const httplib::Request& req, httplib::Response& res) {
            calls_reply(res, native_edit("patch", req.get_param_value("address"), req.get_param_value("value")));
        });
        svr.Post("/api/native/restore", [](const httplib::Request& req, httplib::Response& res) {
            calls_reply(res, native_edit("restore", req.get_param_value("address"), ""));
        });
        register_freeze_routes(svr);
        register_search_routes(svr);
        register_bridge_routes(svr);
        register_workspace_routes(svr);
        register_manager_routes(svr);
        register_fs_routes(svr);
        register_mcp_routes(svr);

        signal_ws::start(g_port + 1, [](const std::string& payload) {
            size_t accepted = 0;
            std::string error;
            signal_handle_input_payload(payload, accepted, error);
        });

        svr.listen("0.0.0.0", g_port);
    }

    static std::mutex method_finder_log_mutex;
    static std::unordered_set<std::string> method_finder_logged_names;
    static std::unordered_set<std::string> method_finder_resolved_names;

    static void log_method_finder_resolved_once(const char* name, const char* runtime_name, void* address) {
        if (!name || !address) return;
        std::lock_guard<std::mutex> lock(method_finder_log_mutex);
        if (!method_finder_resolved_names.emplace(name).second) return;
        Dl_info info{};
        if (dladdr(address, &info) && info.dli_fbase) {
            const char* file_name = info.dli_fname ? info.dli_fname : "?";
            const char* short_name = std::strrchr(file_name, '/');
            LOGI("IL2CPP finder: %s -> %s at %s+0x%zx", name, runtime_name, short_name ? short_name + 1 : file_name,
                 static_cast<size_t>(reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(info.dli_fbase)));
        } else {
            LOGI("IL2CPP finder: %s -> %s at %p", name, runtime_name, address);
        }
    }

    static void log_method_finder_failure_once(const char* name, const char* runtime_name) {
        if (!name) return;
        std::lock_guard<std::mutex> lock(method_finder_log_mutex);
        if (!method_finder_logged_names.emplace(name).second) return;
        if (runtime_name) {
            LOGW("IL2CPP method lookup failed for %s: mapped export %s and canonical export were not found in libil2cpp.so.", name, runtime_name);
        } else {
            LOGW("IL2CPP method lookup failed for %s: neither a mapped export nor the exact canonical ELF export exists in libil2cpp.so.", name);
        }
    }

    static void* il2cpp_name_map_finder(const char* name, void*) {
        void* handle = BNM::Loading::GetIl2CppLibraryHandle();
        if (!handle || !name || !*name) return nullptr;

        std::string actual;
        auto lookup = [](void* library, const char* symbol) -> void* { return BNM_dlsym(library, symbol); };
        void* result = il2cpp_autodetect::resolve_export(handle, name, lookup, actual);
        if (result) log_method_finder_resolved_once(name, actual.c_str(), result);
        else log_method_finder_failure_once(name, actual.empty() ? nullptr : actual.c_str());
        return result;
    }

    static std::atomic<bool> bnm_loaded_flag{false};

    using gate_invoke_function = void* (*)(void*, void*, void**, void**);
    static gate_invoke_function g_gate_original = nullptr;
    static std::atomic<bool> g_gate_open{false};
    static const double gate_bnm_load_limit_seconds = 45.0;

    static bool gate_on_unity_main_thread() {
        char name[32] = {};
        prctl(PR_GET_NAME, name, 0, 0, 0);
        return strncmp(name, "UnityMain", 9) == 0;
    }

    static void gate_block_unity_thread() {
        if (!gate_on_unity_main_thread()) return;
        if (!g_mgr.hold.load()) {
            g_gate_open.store(true, std::memory_order_release);
            return;
        }
        if (g_gate_open.exchange(true, std::memory_order_acq_rel)) return;
        LOGI("Startup gate caught the UnityMain thread; holding it until Resume.");
        manager_hold_enter();
        const double started = mgr_now();
        bool bnm_failed = false;
        while (g_mgr.hold.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            if (!bnm_loaded_flag.load() && mgr_now() - started > gate_bnm_load_limit_seconds) {
                LOGE("Startup gate released: BNM did not finish loading in %.0f s.", gate_bnm_load_limit_seconds);
                bnm_failed = true;
                break;
            }
            if (bnm_loaded_flag.load() && manager_hold_expired()) {
                LOGW("Startup gate: hold timeout reached, resuming automatically");
                g_mgr.hold.store(false);
            }
        }
        if (bnm_failed) g_mgr.holding.store(false);
        else manager_hold_leave();
    }

    static void* gate_runtime_invoke(void* method, void* obj, void** params, void** exc) noexcept {
        if (!g_gate_open.load(std::memory_order_acquire)) gate_block_unity_thread();
        return g_gate_original ? g_gate_original(method, obj, params, exc) : nullptr;
    }

    static void install_startup_gate() {
        try {
            manager_prepare();
        } catch (...) {
            return;
        }
        if (!g_mgr.hold.load()) return;
        void* target = il2cpp_name_map_finder("il2cpp_runtime_invoke", nullptr);
        if (!target) {
            LOGW("Startup gate: il2cpp_runtime_invoke was not found; only the il2cpp_init hold is available.");
            return;
        }
        if (DobbyHook(target, (dobby_dummy_func_t)gate_runtime_invoke, (dobby_dummy_func_t*)&g_gate_original) != RT_SUCCESS) {
            g_gate_original = nullptr;
            LOGW("Startup gate: hooking il2cpp_runtime_invoke failed.");
            return;
        }
        LOGI("Startup gate installed on il2cpp_runtime_invoke (guards the case when il2cpp_init already ran).");
    }

    static void on_loaded() noexcept {
        if (bnm_loaded_flag.exchange(true)) return;
        const bool late_init = BNMExplorerIsLateInit();
        LOGI("BNM loaded successfully on the IL2CPP thread; initialization_path=%s; starting BNMExplorer services.", late_init ? "late_init_hook" : "il2cpp_init_hook");
        try {
            hook_debug_log();
        } catch (const std::exception& error) {
            LOGE("Debug log hook initialization failed: %s", error.what());
        } catch (...) {
            LOGE("Debug log hook initialization failed: unknown native exception");
        }
        try {
            std::thread([]() noexcept {
                try {
                    start_server();
                } catch (const std::exception& error) {
                    LOGE("HTTP server worker exception: %s", error.what());
                } catch (...) {
                    LOGE("HTTP server worker exception: unknown native exception");
                }
            }).detach();
        } catch (const std::exception& error) {
            LOGE("Failed to start HTTP server worker: %s", error.what());
        } catch (...) {
            LOGE("Failed to start HTTP server worker: unknown native exception");
        }
        try {
            manager_boot(late_init);
        } catch (const std::exception& error) {
            LOGE("Manager initialization exception: %s", error.what());
        } catch (...) {
            LOGE("Manager initialization exception: unknown native exception");
        }
    }


#ifndef BNM_INIT_ENTRY
#define BNM_INIT_ENTRY BNM_Init
#endif

    extern "C" JNIEXPORT jint JNICALL BNM_INIT_ENTRY(JavaVM* vm, [[maybe_unused]] void* reserved) {
        JNIEnv* env = nullptr;
        if (!vm || vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK || !env) return JNI_ERR;
        static constexpr callback_set callbacks{
            dispatch_word, dispatch_float, dispatch_double, dispatch_vec,
#if defined(__aarch64__)
            dispatch_freeze
#else
            nullptr
#endif
        };
        if (!select_callbacks(callbacks)) return JNI_ERR;
        BNM::Loading::AddOnLoadedEvent(on_loaded);
        BNM::Loading::SetMethodFinder(il2cpp_name_map_finder, nullptr);
        BNM::Loading::AllowLateInitHook();
        const bool loading_started = BNM::Loading::TryLoadByJNI(env);
        if (loading_started) {
            LOGI("BNM initialization hooks installed; waiting for the IL2CPP-thread callback with the built-in late-init fallback enabled.");
            install_startup_gate();
            return JNI_VERSION_1_6;
        }
        LOGE("BNM TryLoadByJNI could not resolve or hook il2cpp_init; BNM initialization failed.");
        return JNI_ERR;
    }

}
