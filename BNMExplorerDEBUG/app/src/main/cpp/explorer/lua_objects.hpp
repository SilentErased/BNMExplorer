/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                  ./lua_objects.hpp
           Bind managed objects and methods
*/

#pragma once
#include <algorithm>
#include <span>
#include <vector>
#include <type_traits>
#include "lua_values.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

struct lua_ref {
    Il2CppClass* klass;
    uintptr_t inst;
    Il2CppGCHandle handle;
};

struct lua_method {
    MethodInfo* info;
    uintptr_t inst;
    Il2CppGCHandle handle;
};

struct member_info {
    FieldInfo* field;
    MethodInfo* getter;
    MethodInfo* setter;
    bool has_method;
    bool found;
};

static Il2CppGCHandle new_handle(Il2CppObject* obj) {
    auto& m = BNM::Internal::il2cppMethods;
    if (obj && m.il2cpp_gchandle_new) return m.il2cpp_gchandle_new(obj, false);
    return (Il2CppGCHandle)0;
}

static void free_handle(Il2CppGCHandle h) {
    auto& m = BNM::Internal::il2cppMethods;
    if (h && m.il2cpp_gchandle_free) m.il2cpp_gchandle_free(h);
}

static void* test_udata(lua_State* L, int idx, const char* mt) {
    if (!lua_isuserdata(L, idx) || lua_islightuserdata(L, idx)) return nullptr;
    if (!lua_getmetatable(L, idx)) return nullptr;
    luaL_getmetatable(L, mt);
    bool eq = lua_rawequal(L, -1, -2) != 0;
    lua_pop(L, 2);
    return eq ? lua_touserdata(L, idx) : nullptr;
}

static bool class_metadata_readable(const Il2CppClass* klass);
static bool unity_alive_checked(Il2CppObject*, Il2CppClass*, Il2CppClass** actual = nullptr);
static bool unity_object_alive(Il2CppObject* obj);
static bool mt_on_main_thread();

static void push_ref(lua_State* L, Il2CppClass* klass, Il2CppObject* obj) {
    if (obj && !unity_alive_checked(obj, nullptr, &klass)) {
        lua_pushnil(L);
        return;
    }
    if (!obj && klass && !class_metadata_readable(klass)) {
        lua_pushnil(L);
        return;
    }
    auto* r = (lua_ref*)lua_newuserdata(L, sizeof(lua_ref));
    r->klass = klass;
    r->inst = (uintptr_t)obj;
    r->handle = new_handle(obj);
    luaL_getmetatable(L, mt_ref);
    lua_setmetatable(L, -2);
}

static void push_object(lua_State* L, Il2CppObject* obj) {
    if (!obj) {
        lua_pushnil(L);
        return;
    }
    push_ref(L, nullptr, obj);
}

static void push_method(lua_State* L, MethodInfo* info, Il2CppObject* inst) {
    auto* m = (lua_method*)lua_newuserdata(L, sizeof(lua_method));
    m->info = info;
    m->inst = (uintptr_t)inst;
    m->handle = new_handle(inst);
    luaL_getmetatable(L, mt_method);
    lua_setmetatable(L, -2);
}

static uintptr_t ref_address_at(lua_State* L, int idx, bool& is_ref) {
    is_ref = false;
    if (as_pointer(L, idx) || lua_type(L, idx) == LUA_TNUMBER || lua_type(L, idx) == LUA_TSTRING) return lua_check_address(L, idx);
    auto* r = (lua_ref*)test_udata(L, idx, mt_ref);
    if (r) {
        is_ref = true;
        return r->inst;
    }
    luaL_error(L, "argument %d: object expected", idx);
    return 0;
}

static size_t lua_type_storage_size(const Il2CppType* type) {
    if (!type || !address_plausible((uintptr_t)type) || !is_readable_bytes(type, sizeof(Il2CppType))) return 0;
    if (type->type == IL2CPP_TYPE_BYREF) return lua_type_storage_size(type->data.type);
    value_kind kind = kind_from_type(type);
    if (kind == value_kind::enumeration) kind = enum_underlying_kind(type);
    if ((kind == value_kind::unsupported || kind == value_kind::unknown) && bnm_type_is_value_type(type)) return struct_data_size(type);
    if (kind == value_kind::string || kind == value_kind::object) return sizeof(void*);
    return kind_size(kind);
}

static bool lua_struct_table_read(lua_State* L, int idx, const Il2CppType* type, void* output, size_t expected_size) {
    if (!lua_istable(L, idx) || !type || expected_size == 0 || expected_size > max_value_slot_bytes) return false;
    idx = absolute_index(L, idx);
    std::string expected_name = type_full_name(type);
    lua_pushstring(L, "type");
    lua_rawget(L, idx);
    size_t name_size = 0;
    const char* name = lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &name_size) : nullptr;
    bool name_matches = name && name_size == expected_name.size() && memcmp(name, expected_name.data(), name_size) == 0;
    lua_pop(L, 1);
    if (!name_matches) return false;
    lua_pushstring(L, "size");
    lua_rawget(L, idx);
    bool size_matches = lua_type(L, -1) == LUA_TNUMBER && lua_tonumber(L, -1) == static_cast<lua_Number>(expected_size);
    lua_pop(L, 1);
    if (!size_matches) return false;
    lua_pushstring(L, "data");
    lua_rawget(L, idx);
    size_t data_size = 0;
    const char* data = lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &data_size) : nullptr;
    bool data_matches = data && data_size == expected_size;
    if (data_matches && output) memcpy(output, data, expected_size);
    lua_pop(L, 1);
    return data_matches;
}

static void* il2cpp_name_map_finder(const char*, void*);

static bool managed_argument_fits(Il2CppObject* object, Il2CppClass* expected) {
    if (!class_metadata_readable(expected) || !unity_object_alive(object)) return false;
    Il2CppClass* actual = nullptr;
    if (!safe_copy_bytes(object, &actual, sizeof(actual)) || !class_metadata_readable(actual)) return false;
    if (actual == expected) return true;
    using check_type = bool (*)(Il2CppClass*, Il2CppClass*);
    static auto compatible = reinterpret_cast<check_type>(il2cpp_name_map_finder("il2cpp_class_is_assignable_from", nullptr));
    if (compatible) return compatible(expected, actual);
    for (unsigned depth = 0; depth < 128 && class_metadata_readable(actual); ++depth) {
        if (actual == expected) return true;
        if (expected->flags & 0x20) {
            using next_type = Il2CppClass* (*)(Il2CppClass*, void**);
            static auto next = reinterpret_cast<next_type>(il2cpp_name_map_finder("il2cpp_class_get_interfaces", nullptr));
            if (!next) return false;
            void* iterator = nullptr;
            for (unsigned i = 0; i < 4096; ++i) {
                auto* iface = next(actual, &iterator);
                if (!iface) break;
                if (iface == expected) return true;
            }
        }
        actual = actual->parent;
    }
    return false;
}

static void* lua_to_arg_shaped(lua_State* L, int idx, const Il2CppType* t, value_slot& slot) {
    memset(slot.bytes, 0, sizeof(slot.bytes));
    arg_shape shape = arg_shape_of(t);
    if (shape == arg_shape::byref) {
        const Il2CppType* value_type = t;
        if (t->type == IL2CPP_TYPE_BYREF) value_type = t->data.type;
        size_t value_size = lua_type_storage_size(value_type);
        if (value_size == 0 || value_size > sizeof(slot.bytes)) luaL_error(L, "argument %d: unsupported byref storage size", idx);
        if (lua_isnil(L, idx) || lua_isnone(L, idx)) luaL_error(L, "argument %d: byref parameter requires a writable address or reference", idx);
        if (auto* reference = (lua_ref*)test_udata(L, idx, mt_ref)) {
            if (!reference->inst || !address_plausible(reference->inst) || !class_metadata_readable(reference->klass))
                luaL_error(L, "argument %d: byref reference is invalid", idx);
            if (bnm_type_is_value_type(value_type)) {
                Class expected_type(value_type);
                Il2CppClass* expected_class = expected_type.IsValid() ? expected_type.GetClass() : nullptr;
                size_t boxed_size = static_cast<size_t>(reference->klass->instance_size);
                if (!expected_class || reference->klass != expected_class || boxed_size < sizeof(Il2CppObject) ||
                    value_size > boxed_size - sizeof(Il2CppObject))
                    luaL_error(L, "argument %d: byref boxed value type does not match the parameter", idx);
                uint8_t* payload = (uint8_t*)reference->inst + sizeof(Il2CppObject);
                if (!is_readable_bytes(payload, value_size) || !is_writable_bytes(payload, value_size))
                    luaL_error(L, "argument %d: byref boxed value storage is inaccessible", idx);
                return payload;
            }
            uintptr_t instance = reference->inst;
            memcpy(slot.bytes, &instance, sizeof(instance));
            return slot.bytes;
        }
        bool is_ref = false;
        uintptr_t address = ref_address_at(L, idx, is_ref);
        if (!address || !is_writable_bytes((const void*)address, value_size) || !is_readable_bytes((const void*)address, value_size))
            luaL_error(L, "argument %d: byref address is not readable and writable", idx);
        return (void*)address;
    }
    if (shape == arg_shape::inplace) {
        size_t n = struct_data_size(t);
        if (n == 0) luaL_error(L, "argument %d: unsupported struct type", idx);
        if (lua_isnil(L, idx) || lua_isnone(L, idx)) return slot.bytes;
        uintptr_t addr = 0;
        const uint8_t* src = nullptr;
        if (lua_istable(L, idx)) {
            if (!lua_struct_table_read(L, idx, t, slot.bytes, n))
                luaL_error(L, "argument %d: struct table type, size or data does not match the parameter", idx);
            return slot.bytes;
        }
        if (auto* r = (lua_ref*)test_udata(L, idx, mt_ref)) {
            Class expected_class(t);
            Il2CppClass* expected = expected_class.IsValid() ? expected_class.GetClass() : nullptr;
            if (!r->inst || !address_plausible(r->inst) || !expected || r->klass != expected)
                luaL_error(L, "argument %d: boxed struct type does not match the parameter", idx);
            src = (const uint8_t*)r->inst + sizeof(Il2CppObject);
        } else {
            bool is_ref = false;
            addr = ref_address_at(L, idx, is_ref);
            if (!addr || !address_plausible(addr)) luaL_error(L, "argument %d: object or address expected for struct", idx);
            src = (const uint8_t*)addr;
        }
        if (!is_readable_bytes(src, n)) luaL_error(L, "argument %d: struct memory is not readable", idx);
        memcpy(slot.bytes, src, n);
        return slot.bytes;
    }
    value_kind argument_kind = kind_from_type(t);
    if (argument_kind == value_kind::enumeration) argument_kind = enum_underlying_kind(t);
    void* arg = lua_to_arg(L, idx, argument_kind, slot);
    if (argument_kind == value_kind::object && !lua_isnil(L, idx)) {
        auto* ref = (lua_ref*)test_udata(L, idx, mt_ref);
        if (!arg && (ref || lua_type(L, idx) == LUA_TSTRING))
            luaL_error(L, "argument %d: missing object instance, use nil for null", idx);
        if (arg) {
            Class expected(t);
            if (!expected.IsValid() || !managed_argument_fits((Il2CppObject*)arg, expected.GetClass()))
                luaL_error(L, "argument %d: invalid object or incompatible managed type", idx);
        }
    }
    return arg;
}

static Il2CppObject* box_struct_value(Il2CppClass* klass, const void* data) {
    auto& m = BNM::Internal::il2cppMethods;
    if (!klass || !m.il2cpp_value_box) return nullptr;
    return m.il2cpp_value_box(klass, const_cast<void*>(data));
}

static std::string assembly_file_name(const std::string& name) {
    if (name.empty() || name.ends_with(".dll") || name.ends_with(".exe") || name.ends_with(".winmd")) return name;
    return name + ".dll";
}

static Il2CppClass* find_class_cached(const std::string& full_name, const std::string& assembly) {
    std::string asm_name = assembly_file_name(assembly);
    static std::unordered_map<std::string, Il2CppClass*> cache;
    static std::mutex cache_mtx;
    std::string key = asm_name + "|" + full_name;
    {
        std::lock_guard<std::mutex> lk(cache_mtx);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
    }
    std::string ns;
    std::string name = full_name;
    auto dot = full_name.rfind('.');
    if (dot != std::string::npos) {
        ns = full_name.substr(0, dot);
        name = full_name.substr(dot + 1);
    }
    Image image = asm_name.empty() ? Image() : Image(asm_name.c_str());
    if (!asm_name.empty() && !image.IsValid()) return nullptr;
    Class c = asm_name.empty() ? Class(ns.c_str(), name.c_str()) : Class(ns.c_str(), name.c_str(), image);
    Il2CppClass* k = c.IsValid() ? c.GetClass() : nullptr;
    if (!k && dot == std::string::npos && !name.empty()) {
        for (auto& image : Image::GetImages()) {
            if (!image.IsValid()) continue;
            if (!asm_name.empty()) {
                char image_name[512];
                if (!image.GetInfo() || !safe_copy_cstring(image.GetInfo()->name, image_name, sizeof(image_name))) continue;
                if (asm_name != image_name && asm_name + ".dll" != image_name) continue;
            }
            for (auto& candidate : image.GetClasses(true)) {
                auto* current = candidate.IsValid() ? candidate.GetClass() : nullptr;
                if (!class_metadata_readable(current) || !safe_cstring_equals(current->name, name.c_str())) continue;
                if (k && current != k) return nullptr;
                k = current;
            }
        }
    }
    if (k) {
        std::lock_guard<std::mutex> lk(cache_mtx);
        auto it = cache.emplace(key, k).first;
        return it->second;
    }
    return nullptr;
}

static bool readable_name_equals(const char* value, const char* expected) {
    return safe_cstring_equals(value, expected);
}

static bool class_metadata_readable(const Il2CppClass* klass) {
    return klass && address_plausible((uintptr_t)klass) && is_readable_bytes(klass, sizeof(Il2CppClass));
}

static bool type_metadata_readable(const Il2CppType* type) {
    return type && address_plausible((uintptr_t)type) && is_readable_bytes(type, sizeof(Il2CppType));
}

template <typename T>
static auto method_owner_class(const T* method, int) -> decltype(method->klass) {
    return method->klass;
}

template <typename T>
static auto method_owner_class(const T* method, long) -> decltype(method->declaring_type) {
    return method->declaring_type;
}

template <typename T>
static Il2CppClass* method_owner_class(const T*, ...) {
    return nullptr;
}

template <typename T>
static const Il2CppType* parameter_metadata_type(const T& parameter) {
    using parameter_type = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (std::is_pointer_v<parameter_type>) return parameter;
    else return parameter.parameter_type;
}

static bool field_metadata_readable(const FieldInfo* field) {
    if (!field || !address_plausible((uintptr_t)field) || !is_readable_bytes(field, sizeof(FieldInfo))) return false;
    if (!type_metadata_readable(field->type)) return false;
    char name[512];
    if (!safe_copy_cstring(field->name, name, sizeof(name))) return false;
    return !field->parent || class_metadata_readable(field->parent);
}

static bool method_metadata_readable(const MethodInfo* method) {
    if (!method || !address_plausible((uintptr_t)method) || !is_readable_bytes(method, sizeof(MethodInfo))) return false;
    char name[512];
    if (!safe_copy_cstring(method->name, name, sizeof(name))) return false;
    if (!type_metadata_readable(method->return_type)) return false;
    auto* owner_class = method_owner_class(method, 0);
    if (owner_class && !class_metadata_readable(owner_class)) return false;
    if (method->parameters_count > 0) {
        if (!method->parameters || !address_plausible((uintptr_t)method->parameters)) return false;
        size_t bytes = sizeof(*method->parameters) * (size_t)method->parameters_count;
        if (!is_readable_bytes(method->parameters, bytes)) return false;
        for (uint32_t i = 0; i < method->parameters_count; i++)
            if (!type_metadata_readable(parameter_metadata_type(method->parameters[i]))) return false;
    }
    return true;
}

static bool unity_class_checked(Il2CppClass* k) {
    static std::unordered_map<Il2CppClass*, bool> cache;
    static std::mutex cache_mtx;
    {
        std::lock_guard<std::mutex> lk(cache_mtx);
        auto it = cache.find(k);
        if (it != cache.end()) return it->second;
    }
    bool result = false;
    auto& m = BNM::Internal::il2cppMethods;
    for (Il2CppClass* cur = k; cur;) {
        if (!address_plausible((uintptr_t)cur) || !is_readable_bytes(cur, 128)) break;
        if (readable_name_equals(cur->name, "Object") && readable_name_equals(cur->namespaze, "UnityEngine")) {
            result = true;
            break;
        }
        cur = m.il2cpp_class_get_parent ? m.il2cpp_class_get_parent(cur) : nullptr;
    }
    std::lock_guard<std::mutex> lk(cache_mtx);
    auto it = cache.emplace(k, result).first;
    return it->second;
}

static int unity_cached_ptr_offset() {
    static int offset = -2;
    static std::mutex offset_mtx;
    std::lock_guard<std::mutex> lk(offset_mtx);
    if (offset == -2) {
        Class c("UnityEngine", "Object");
        auto& m = BNM::Internal::il2cppMethods;
        if (c.IsValid() && m.il2cpp_class_get_field_from_name) {
            auto* fi = m.il2cpp_class_get_field_from_name(c.GetClass(), "m_CachedPtr");
            if (field_metadata_readable(fi) && fi->offset >= (int32_t)sizeof(Il2CppObject) && fi->offset < 0x10000)
                offset = (int)fi->offset;
        }
        if (offset == -2 && BNM::Internal::il2cppMethods.il2cpp_class_get_field_from_name)
            offset = (int)sizeof(Il2CppObject);
    }
    return offset == -2 ? (int)sizeof(Il2CppObject) : offset;
}

static bool is_unity_object_class(Il2CppClass* k) {
    return class_metadata_readable(k) && unity_class_checked(k);
}

static bool unity_alive_checked(Il2CppObject* o, Il2CppClass* declared, Il2CppClass** actual) {
    Il2CppObject header{};
    if (!safe_copy_bytes(o, &header, sizeof(header))) return false;
    auto* klass = header.klass;
    if (declared && declared != klass && !class_metadata_readable(declared)) return false;
    Il2CppClass snapshot{};
    if (!safe_copy_bytes(klass, &snapshot, sizeof(snapshot))) return false;
    if (actual) *actual = klass;
    if (!unity_class_checked(klass)) return true;
    int off = unity_cached_ptr_offset();
    if (off < 0) return false;
    uint32_t instance_size = snapshot.instance_size;
    size_t object_size = instance_size > 0 ? static_cast<size_t>(instance_size) : 0;
    size_t offset = static_cast<size_t>(off);
    if (object_size < sizeof(Il2CppObject) || offset > object_size || sizeof(void*) > object_size - offset) return false;
    uintptr_t base = (uintptr_t)o;
    if (base > UINTPTR_MAX - offset) return false;
    const void* cached_ptr = (const void*)(base + offset);
    void* cached = nullptr;
    if (!safe_copy_bytes(cached_ptr, &cached, sizeof(cached))) return false;
    return cached != nullptr;
}

static bool unity_object_alive(Il2CppObject* o) {
    return unity_alive_checked(o, nullptr);
}

static bool ref_is_valid(const lua_ref* r) {
    if (!r || !r->klass) return false;
    if (!r->inst) return class_metadata_readable(r->klass);
    return unity_alive_checked((Il2CppObject*)r->inst, r->klass);
}

static const std::vector<MethodInfo*>& find_candidates(Il2CppClass* klass, const char* name, int argc) {
    static const std::vector<MethodInfo*> empty;
    if (!class_metadata_readable(klass) || !name || !address_plausible((uintptr_t)name) || !is_readable_bytes(name, 1))
        return empty;
    static std::unordered_map<std::string, std::vector<MethodInfo*>> cache;
    static std::mutex cache_mtx;
    std::string key = std::to_string((uintptr_t)klass) + ":" + name + ":" + std::to_string(argc);
    {
        std::lock_guard<std::mutex> lk(cache_mtx);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
    }
    std::vector<MethodInfo*> out;
    bool ctor = strcmp(name, ".ctor") == 0;
    for (Class cur(klass); cur.IsValid() && cur.GetClass(); cur = cur.GetParent()) {
        for (auto& m : cur.GetMethods(false)) {
            auto* mi = m.GetInfo();
            if (!method_metadata_readable(mi) || !safe_cstring_equals(mi->name, name)) continue;
            if (argc >= 0 && (int)mi->parameters_count != argc) continue;
            out.push_back(mi);
        }
        if (ctor) break;
    }
    if (out.empty()) return empty;
    std::stable_partition(out.begin(), out.end(), [](MethodInfo* mi) { return !mi->is_generic; });
    std::lock_guard<std::mutex> lk(cache_mtx);
    return cache.emplace(key, std::move(out)).first->second;
}

static std::string sig_normalize_token(std::string token) {
    size_t first = token.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    size_t last = token.find_last_not_of(" \t\r\n");
    token = token.substr(first, last - first + 1);
    std::string suffix;
    size_t cut = token.find_first_of("[&*");
    if (cut != std::string::npos) {
        suffix = token.substr(cut);
        token.resize(cut);
    }
    size_t dot = token.rfind('.');
    if (dot != std::string::npos) token = token.substr(dot + 1);
    for (auto& c : token) c = (char)tolower((unsigned char)c);
    size_t tick = token.find('`');
    if (tick != std::string::npos) token.resize(tick);
    static const char* aliases[][2] = {
        {"int", "int32"}, {"uint", "uint32"}, {"long", "int64"}, {"ulong", "uint64"}, {"short", "int16"},
        {"ushort", "uint16"}, {"uint8", "byte"}, {"int8", "sbyte"}, {"float", "single"}, {"bool", "boolean"}
    };
    for (auto& alias : aliases)
        if (token == alias[0]) return std::string(alias[1]) + suffix;
    return token + suffix;
}

static std::string sig_normalize(const std::string& text) {
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    size_t last = text.find_last_not_of(" \t\r\n");
    std::string value = text.substr(first, last - first + 1);
    size_t open = value.find('<');
    if (open == std::string::npos) return sig_normalize_token(value);

    int depth = 0;
    size_t close = std::string::npos;
    for (size_t i = open; i < value.size(); ++i) {
        if (value[i] == '<') ++depth;
        else if (value[i] == '>' && --depth == 0) {
            close = i;
            break;
        }
    }
    if (close == std::string::npos) return sig_normalize_token(value);

    std::string generic_args = value.substr(open + 1, close - open - 1);
    std::string normalized_args;
    std::string current;
    depth = 0;
    for (char c : generic_args) {
        if (c == '<') ++depth;
        else if (c == '>' && depth > 0) --depth;
        if (c == ',' && depth == 0) {
            if (!normalized_args.empty()) normalized_args += ',';
            normalized_args += sig_normalize(current);
            current.clear();
        } else {
            current += c;
        }
    }
    if (!current.empty() || !normalized_args.empty()) {
        if (!normalized_args.empty()) normalized_args += ',';
        normalized_args += sig_normalize(current);
    }

    std::string base = sig_normalize_token(value.substr(0, open));
    std::string suffix = value.substr(close + 1);
    return base + '<' + normalized_args + '>' + sig_normalize_token(suffix);
}

static std::vector<std::string> sig_split(const std::string& text) {
    std::vector<std::string> out;
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return out;
    size_t last_pos = text.find_last_not_of(" \t\r\n");
    std::string signature = text.substr(first, last_pos - first + 1);
    if (signature.size() >= 2 && signature.front() == '(' && signature.back() == ')') signature = signature.substr(1, signature.size() - 2);
    std::string current;
    int depth = 0;
    for (char c : signature) {
        if (c == '<') depth++;
        else if (c == '>' && depth > 0) depth--;
        if (c == ',' && depth == 0) {
            out.push_back(sig_normalize(current));
            current.clear();
        } else {
            current += c;
        }
    }
    std::string last_type = sig_normalize(current);
    if (!last_type.empty() || !out.empty()) out.push_back(last_type);
    return out;
}

static bool method_matches_signature(const MethodInfo* mi, const std::vector<std::string>& wanted) {
    if ((size_t)mi->parameters_count != wanted.size()) return false;
    for (int i = 0; i < (int)mi->parameters_count; ++i)
        if (sig_normalize(type_full_name(bnm_method_parameter_type(mi, static_cast<uint32_t>(i)))) != wanted[i]) return false;
    return true;
}

static std::string method_signature_text(const MethodInfo* mi) {
    std::string out = std::string(mi->is_generic ? "[generic] " : "") + "(";
    for (int i = 0; i < (int)mi->parameters_count; ++i) {
        if (i) out += ",";
        out += type_full_name(bnm_method_parameter_type(mi, static_cast<uint32_t>(i)));
    }
    return out + ")";
}

static bool lua_matches_struct(lua_State* L, int idx, const Il2CppType* t, bool strict) {
    int ty = lua_type(L, idx);
    if (ty == LUA_TNIL) return !strict;
    size_t struct_size = struct_data_size(t);
    if (ty == LUA_TTABLE) return struct_size != 0 && lua_struct_table_read(L, idx, t, nullptr, struct_size);
    auto* r = (lua_ref*)test_udata(L, idx, mt_ref);
    if (!r) return !strict && (ty == LUA_TNUMBER || ty == LUA_TSTRING);
    Class c(t);
    return c.IsValid() && r->klass == c.GetClass();
}

static MethodInfo* choose_overload(lua_State* L, const std::vector<MethodInfo*>& candidates, int first, int argc) {
    for (int pass = 0; pass < 2; pass++) {
        MethodInfo* selected=nullptr;
        for (auto* mi : candidates) {
            if (mi->is_generic && !mi->is_inflated) continue;
            bool ok = true;
            for (int i = 0; i < argc && ok; i++) {
                const Il2CppType* pt = bnm_method_parameter_type(mi, static_cast<uint32_t>(i));
                auto kind=kind_from_type(pt);
                if (kind==value_kind::enumeration) kind=enum_underlying_kind(pt);
                if (arg_shape_of(pt) == arg_shape::inplace) ok = lua_matches_struct(L, first + i, pt, pass == 0);
                else if (pt && pt->byref) ok=lua_isuserdata(L,first+i) || lua_isnumber(L,first+i);
                else {
                    ok = lua_matches_kind(L, first + i, kind, pass == 0);
                    if (ok && kind == value_kind::object) {
                        auto* reference = (lua_ref*)test_udata(L, first + i, mt_ref);
                        if (reference) {
                            Class expected(pt);
                            ok = reference->inst && expected.IsValid() &&
                                managed_argument_fits((Il2CppObject*)reference->inst, expected.GetClass());
                        }
                    }
                }
            }
            if (!ok) continue;
            if (!selected) { selected=mi; continue; }
            if (!selected->is_generic && mi->is_generic) continue;
            if (method_signature_text(selected)!=method_signature_text(mi))
                luaL_error(L,"ambiguous overload '%s', supply explicit parameter types",mi->name);
        }
        if (selected) return selected;
    }
    return nullptr;
}

static std::span<const PropertyInfo> lua_properties(Il2CppClass* owner) {
    if (!class_metadata_readable(owner)) return {};
    auto* data = static_cast<const PropertyInfo*>(owner->properties);
    size_t count = owner->property_count;
    if (!count || count == UINT16_MAX || !address_plausible((uintptr_t)data) ||
        !is_readable_bytes(data, count * sizeof(PropertyInfo))) return {};
    return {data, count};
}

static bool lua_accessor(const MethodInfo* method, int count) {
    return method_metadata_readable(method) && method->methodPointer &&
        (!method->is_generic || method->is_inflated) && method->parameters_count == count &&
        (method->return_type->type == IL2CPP_TYPE_VOID) == (count == 1);
}

static bool cacheable_member(const member_info& member) {
    return member.field || member.has_method || member.getter || member.setter;
}

static member_info find_member(Il2CppClass* klass, const char* name) {
    if (!class_metadata_readable(klass) || !name || !address_plausible((uintptr_t)name) || !is_readable_bytes(name, 1))
        return {};
    static std::unordered_map<std::string, member_info> cache;
    static std::mutex cache_mtx;
    std::string key = std::to_string((uintptr_t)klass) + ":" + name;
    {
        std::lock_guard<std::mutex> lk(cache_mtx);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
    }
    member_info out{};
    std::string getter_name = "get_" + std::string(name);
    std::string setter_name = "set_" + std::string(name);
    unsigned depth = 0;
    for (Class cur(klass); depth++ < 128 && cur.IsValid(); cur = cur.GetParent()) {
        auto* owner = cur.GetClass();
        if (!class_metadata_readable(owner)) break;
        for (const auto& property : lua_properties(owner)) {
            if (!safe_cstring_equals(property.name, name)) continue;
            if (lua_accessor(property.get, 0)) out.getter = const_cast<MethodInfo*>(property.get);
            if (lua_accessor(property.set, 1)) out.setter = const_cast<MethodInfo*>(property.set);
            out.found = true;
            break;
        }
        if (!out.found) {
            for (auto& f : cur.GetFields(false)) {
                auto* fi = f.GetInfo();
                if (!field_metadata_readable(fi) || !safe_cstring_equals(fi->name, name)) continue;
                out.field = fi;
                out.found = true;
                break;
            }
        }
        if (out.field || (out.getter && out.setter)) break;
        MethodInfo* getter = nullptr;
        MethodInfo* setter = nullptr;
        bool multiple_getters = false, multiple_setters = false;
        for (auto& m : cur.GetMethods(false)) {
            auto* mi = m.GetInfo();
            if (!mi || !is_readable_bytes(mi, sizeof(MethodInfo))) continue;
            char method_name[512];
            if (!safe_copy_cstring(mi->name, method_name, sizeof(method_name))) continue;
            if (!out.found && !strcmp(method_name, name) && method_metadata_readable(mi)) {
                out.has_method = true;
                break;
            }
            if (!out.getter && getter_name == method_name && lua_accessor(mi, 0)) {
                multiple_getters |= getter && getter != mi;
                getter = mi;
            }
            if (!out.setter && setter_name == method_name && lua_accessor(mi, 1)) {
                multiple_setters |= setter && setter != mi;
                setter = mi;
            }
        }
        if (out.has_method) break;
        if (multiple_getters || multiple_setters) {
            out.found = true;
            if (multiple_getters) getter = nullptr;
            if (multiple_setters) setter = nullptr;
        }
        if (!out.getter) out.getter = getter;
        if (!out.setter) out.setter = setter;
        if (out.getter && out.setter && (getter || setter)) {
            auto* read_type = out.getter->return_type;
            auto* write_type = bnm_method_parameter_type(out.setter, 0);
            if (((out.getter->flags ^ out.setter->flags) & 0x10) ||
                (read_type != write_type && type_full_name(read_type) != type_full_name(write_type))) {
                if (setter) out.setter = nullptr;
                else out.getter = nullptr;
            }
        }
        if (out.getter || out.setter) out.found = true;
        if (out.found) break;
    }
    if (!cacheable_member(out)) return out;
    {
        std::lock_guard<std::mutex> lk(cache_mtx);
        auto it = cache.emplace(key, out).first;
        return it->second;
    }
}

static thread_local char g_last_native_exception[384] = {0};
static Il2CppException* const rt_invalid_invoke_sentinel = (Il2CppException*)1;
static Il2CppException* const rt_cpp_exception_sentinel = (Il2CppException*)2;

static void* rt_guarded_invoke(MethodInfo* mi, void* inst, void** args, Il2CppException** exc) noexcept;

static void format_exception(Il2CppException* exc, char* out, size_t n) {
    if (!out || n == 0) return;
    snprintf(out, n, "il2cpp exception");
    if (!exc || exc == rt_invalid_invoke_sentinel || exc == rt_cpp_exception_sentinel ||
        !is_readable_bytes(exc, sizeof(Il2CppObject))) return;
    try {
        auto* eo = (Il2CppObject*)exc;
        if (!class_metadata_readable(eo->klass)) return;
        char class_name[256] = "Exception";
        if (eo->klass->name) safe_copy_cstring(eo->klass->name, class_name, sizeof(class_name));
        Class c(eo->klass);
        if (!c.IsValid()) return;
        MethodBase m = c.GetMethod("get_Message", 0);
        if (!m.IsValid()) {
            snprintf(out, n, "%s", class_name);
            return;
        }
        auto* mi = m.GetInfo();
        if (!method_metadata_readable(mi) || !mi->methodPointer) return;
        Il2CppException* inner = nullptr;
        auto* ret = (BNM::Structures::Mono::String*)rt_guarded_invoke(mi, exc, nullptr, &inner);
        if (ret && !inner && is_readable_bytes(ret, sizeof(Il2CppObject) + sizeof(int32_t))) {
            std::string message;
            if (safe_managed_string_to_utf8(ret, message)) snprintf(out, n, "%s: %s", class_name, message.c_str());
            else snprintf(out, n, "%s", class_name);
        } else {
            snprintf(out, n, "%s", class_name);
        }
    } catch (...) {
    }
}

static bool invoke_requires_unity_main_thread(MethodInfo* method) {
    Il2CppClass* owner = bnm_method_class(method);
    if (!class_metadata_readable(owner)) return true;
    if (is_unity_object_class(owner)) return true;
    char namespace_name[128] = {};
    if (!safe_copy_cstring(owner->namespaze, namespace_name, sizeof(namespace_name))) return true;
    return strcmp(namespace_name, "UnityEngine") == 0 || strncmp(namespace_name, "UnityEngine.", 12) == 0;
}

static bool invoke_main_thread_allowed(MethodInfo* method, char* error_out, size_t error_size) {
    if (mt_on_main_thread() || !invoke_requires_unity_main_thread(method)) return true;
    if (error_out && error_size)
        snprintf(error_out, error_size, "UnityEngine methods must be invoked on the Unity main thread");
    return false;
}

template<int capacity>
static __attribute__((noinline)) void* invoke_with_slots(lua_State* L, MethodInfo* mi, Il2CppObject* inst, int first, int argc, Il2CppException** exc) {
    value_slot slots[capacity];
    void* args[capacity];
    for (int i = 0; i < argc; ++i) {
        const auto* pt = bnm_method_parameter_type(mi, static_cast<uint32_t>(i));
        args[i] = lua_to_arg_shaped(L, first + i, pt, slots[i]);
    }
    return rt_guarded_invoke(mi, inst, args, exc);
}

static int invoke_method_info(lua_State* L, MethodInfo* mi, Il2CppObject* inst, int first, int argc) {
    if (!method_metadata_readable(mi) || !mi->methodPointer || !address_plausible((uintptr_t)mi->methodPointer))
        return luaL_error(L, "method metadata or compiled pointer is invalid");
    if (mi->is_generic && !mi->is_inflated)
        return luaL_error(L, "generic method '%s' is still an open definition; use get_generic_method(...):make_generic(type1, type2, ...)", mi->name);
    if (!invoke_main_thread_allowed(mi, nullptr, 0))
        return luaL_error(L, "UnityEngine method '%s' requires the Unity main thread", mi->name);
    bool is_static = (mi->flags & 0x10) != 0;
    bool is_constructor = safe_cstring_equals(mi->name, ".ctor");
    if (!is_static && !inst) return luaL_error(L, "method '%s' needs an object instance", mi->name);
    if (!is_static && is_constructor) {
        if (!is_readable_bytes(inst, sizeof(Il2CppObject)))
            return luaL_error(L, "constructor '%s' received an invalid managed instance", mi->name);
        Il2CppClass* instance_class = nullptr;
        if (!safe_copy_bytes(inst, &instance_class, sizeof(instance_class)) || !class_metadata_readable(instance_class))
            return luaL_error(L, "constructor '%s' received invalid class metadata", mi->name);
        Il2CppClass* owner_class = method_owner_class(mi, 0);
        if (owner_class && instance_class != owner_class)
            return luaL_error(L, "constructor '%s' received an instance of a different class", mi->name);
    } else if (!is_static && !unity_object_alive(inst)) {
        return luaL_error(L, "method '%s' object instance is invalid or destroyed", mi->name);
    }
    if (argc != (int)mi->parameters_count)
        return luaL_error(L, "method '%s' expects %d arguments, got %d", mi->name, (int)mi->parameters_count, argc);
    if (argc > max_call_args) return luaL_error(L, "too many arguments");
    Il2CppException* exc = nullptr;
    auto* target = is_static ? nullptr : inst;
    void* ret = !argc ? rt_guarded_invoke(mi, target, nullptr, &exc)
        : argc <= 2 ? invoke_with_slots<2>(L, mi, target, first, argc, &exc)
        : invoke_with_slots<max_call_args>(L, mi, target, first, argc, &exc);
    if (exc == rt_cpp_exception_sentinel)
        return luaL_error(L, "native C++ exception inside '%s': %s", mi->name, g_last_native_exception);
    if (exc == rt_invalid_invoke_sentinel)
        return luaL_error(L, "native invocation unavailable for '%s'", mi->name);
    if (exc) {
        char msg[384];
        format_exception(exc, msg, sizeof(msg));
        return luaL_error(L, "%s", msg);
    }
    value_kind rk = kind_from_type(mi->return_type);
    if (rk == value_kind::nothing) return 0;
    if (rk == value_kind::unsupported || rk == value_kind::unknown) {
        if (!ret) {
            lua_pushnil(L);
            return 1;
        }
        push_object(L, (Il2CppObject*)ret);
        return 1;
    }
    if (rk == value_kind::enumeration) rk = enum_underlying_kind(mi->return_type);
    if (ret && (rk == value_kind::uint64 || rk == value_kind::uint32) && (mi->return_type->type == IL2CPP_TYPE_I || mi->return_type->type == IL2CPP_TYPE_U ||
        type_full_name(mi->return_type) == "System.IntPtr" || type_full_name(mi->return_type) == "System.UIntPtr")) {
        uintptr_t address = 0;
        if (!safe_copy_bytes((const uint8_t*)ret + sizeof(Il2CppObject), &address, sizeof(address))) return luaL_error(L, "unreadable pointer return");
        return push_pointer(L, address);
    }
    push_return(L, rk, ret);
    return 1;
}

static void* invoke_raw(MethodInfo* mi, void* inst, void** args, char* error_out, size_t error_size) {
    if (!method_metadata_readable(mi) || !mi->methodPointer || !address_plausible((uintptr_t)mi->methodPointer) ||
        !BNM::Internal::il2cppMethods.il2cpp_runtime_invoke) {
        if (error_out && error_size) snprintf(error_out, error_size, "method metadata or il2cpp_runtime_invoke is unavailable");
        return nullptr;
    }
    if (!invoke_main_thread_allowed(mi, error_out, error_size)) return nullptr;
    bool is_static = (mi->flags & 0x10) != 0;
    if (!is_static && (!inst || !unity_object_alive((Il2CppObject*)inst))) {
        if (error_out && error_size) snprintf(error_out, error_size, "instance method requires a valid object");
        return nullptr;
    }
    Il2CppException* exc = nullptr;
    void* ret = rt_guarded_invoke(mi, is_static ? nullptr : inst, args, &exc);
    if (exc == rt_cpp_exception_sentinel) {
        if (error_out && error_size) snprintf(error_out, error_size, "native C++ exception: %s", g_last_native_exception);
        return nullptr;
    }
    if (exc == rt_invalid_invoke_sentinel) {
        if (error_out && error_size) snprintf(error_out, error_size, "native invocation unavailable");
        return nullptr;
    }
    if (exc) {
        format_exception(exc, error_out, error_size);
        return nullptr;
    }
    if (error_out && error_size) error_out[0] = '\0';
    return ret;
}

static void check_instance_readable(lua_State* L, const lua_ref* r, FieldInfo* fi, size_t field_size) {
    if (!r || !r->inst || !class_metadata_readable(r->klass) || !field_metadata_readable(fi) ||
        fi->offset < (int32_t)sizeof(Il2CppObject) || field_size == 0)
        luaL_error(L, "object is destroyed: field '%s' has an invalid instance range", fi && field_metadata_readable(fi) ? fi->name : "?");
    if (!unity_object_alive((Il2CppObject*)r->inst))
        luaL_error(L, "object is destroyed: field '%s' belongs to an invalid instance", fi->name);
    size_t object_size = r->klass->instance_size > 0 ? (size_t)r->klass->instance_size : 0;
    size_t offset = (size_t)fi->offset;
    if (object_size < sizeof(Il2CppObject) || offset > object_size || field_size > object_size - offset)
        luaL_error(L, "field '%s' lies outside the instance size", fi->name ? fi->name : "?");
    uintptr_t base = r->inst;
    if (base > UINTPTR_MAX - offset)
        luaL_error(L, "field '%s' address overflow", fi->name ? fi->name : "?");
    const void* address = (const void*)(base + offset);
    if (!is_readable_bytes(address, field_size))
        luaL_error(L, "object is destroyed: field '%s' is not readable", fi->name ? fi->name : "?");
}

static size_t field_storage_size(FieldInfo* fi, value_kind kind, bool validated = false) {
    if (!validated && !field_metadata_readable(fi)) return 0;
    if (fi->type->byref) return sizeof(void*);
    if (kind == value_kind::unsupported || kind == value_kind::unknown) return struct_data_size(fi->type);
    if (kind == value_kind::enumeration) kind = enum_underlying_kind(fi->type);
    return kind_size(kind);
}

static int read_field(lua_State* L, const lua_ref* r, FieldInfo* fi) {
    if (!field_metadata_readable(fi)) return luaL_error(L, "field metadata is invalid");
    value_kind k = kind_from_type(fi->type);
    if (k == value_kind::enumeration) k = enum_underlying_kind(fi->type);
    if (k == value_kind::nothing)
        return luaL_error(L, "field '%s' has an unsupported type", fi->name);
    bool is_static = (fi->type->attrs & 0x10) != 0;
    auto& m = BNM::Internal::il2cppMethods;
    if (is_static && !m.il2cpp_field_static_get_value)
        return luaL_error(L, "field '%s': il2cpp_field_static_get_value is unavailable", fi->name);
    size_t field_size = field_storage_size(fi, k, true);
    if (!field_size || field_size > max_value_slot_bytes)
        return luaL_error(L, "field '%s' has an unsupported storage size", fi->name);
    if (k == value_kind::unsupported || k == value_kind::unknown) {
        if (fi->type->byref) {
            value_slot slot{};
            const void* src = nullptr;
            if (is_static) {
                if (m.il2cpp_runtime_class_init && fi->parent) m.il2cpp_runtime_class_init(fi->parent);
                m.il2cpp_field_static_get_value(fi, slot.bytes);
                src = slot.bytes;
            } else {
                if (!r->inst) return luaL_error(L, "field '%s' needs an object instance", fi->name);
                check_instance_readable(L, r, fi, field_size);
                src = (const uint8_t*)r->inst + fi->offset;
            }
            uintptr_t stored_address = 0;
            if (!safe_copy_bytes(src, &stored_address, sizeof(stored_address)))
                return luaL_error(L, "field '%s' has unreadable reference storage", fi->name);
            char address_text[32];
            snprintf(address_text, sizeof(address_text), "0x%llX", static_cast<unsigned long long>(stored_address));
            lua_pushstring(L, address_text);
            return 1;
        }
        if (!bnm_type_is_value_type(fi->type))
            return luaL_error(L, "field '%s' has an unsupported type", fi->name);
        Il2CppClass* fk = nullptr;
        try {
            Class c(fi->type);
            fk = c.IsValid() ? c.GetClass() : nullptr;
        } catch (...) {
        }
        if (!fk) return luaL_error(L, "field '%s': struct class unavailable", fi->name);
        if (is_static) {
            value_slot slot;
            memset(slot.bytes, 0, sizeof(slot.bytes));
            if (m.il2cpp_runtime_class_init && fi->parent) m.il2cpp_runtime_class_init(fi->parent);
            m.il2cpp_field_static_get_value(fi, slot.bytes);
            push_object(L, box_struct_value(fk, slot.bytes));
            return 1;
        }
        if (!r->inst) return luaL_error(L, "field '%s' needs an object instance", fi->name);
        check_instance_readable(L, r, fi, field_size);
        push_object(L, box_struct_value(fk, (const uint8_t*)r->inst + fi->offset));
        return 1;
    }
    if (is_static) {
        value_slot slot;
        memset(slot.bytes, 0, sizeof(slot.bytes));
        if (m.il2cpp_runtime_class_init && fi->parent) m.il2cpp_runtime_class_init(fi->parent);
        m.il2cpp_field_static_get_value(fi, slot.bytes);
        push_from_memory(L, k, slot.bytes);
        return 1;
    }
    if (!r->inst) return luaL_error(L, "field '%s' needs an object instance", fi->name);
    check_instance_readable(L, r, fi, field_size);
    push_from_memory(L, k, (const uint8_t*)r->inst + fi->offset);
    return 1;
}

static int write_field(lua_State* L, const lua_ref* r, FieldInfo* fi, int value_idx) {
    if (!field_metadata_readable(fi)) return luaL_error(L, "field metadata is invalid");
    value_kind k = kind_from_type(fi->type);
    if (k == value_kind::enumeration) k = enum_underlying_kind(fi->type);
    if (k == value_kind::nothing)
        return luaL_error(L, "field '%s' has an unsupported type", fi->name);
    bool is_static = (fi->type->attrs & 0x10) != 0;
    auto& m = BNM::Internal::il2cppMethods;
    if (is_static && !m.il2cpp_field_static_set_value)
        return luaL_error(L, "field '%s': il2cpp_field_static_set_value is unavailable", fi->name);
    size_t field_size = field_storage_size(fi, k, true);
    if (!field_size || field_size > max_value_slot_bytes)
        return luaL_error(L, "field '%s' has an unsupported storage size", fi->name);
    if (k == value_kind::unsupported || k == value_kind::unknown) {
        if (fi->type->byref) {
            uintptr_t addr = 0;
            if (!lua_isnil(L, value_idx)) {
                bool is_ref = false;
                addr = ref_address_at(L, value_idx, is_ref);
            }
            if (is_static) {
                if (m.il2cpp_runtime_class_init && fi->parent) m.il2cpp_runtime_class_init(fi->parent);
                m.il2cpp_field_static_set_value(fi, &addr);
                return 0;
            }
            if (!r->inst) return luaL_error(L, "field '%s' needs an object instance", fi->name);
            check_instance_readable(L, r, fi, field_size);
            memcpy((uint8_t*)r->inst + fi->offset, &addr, sizeof(addr));
            return 0;
        }
        if (!bnm_type_is_value_type(fi->type))
            return luaL_error(L, "field '%s' has an unsupported type", fi->name);
        size_t n = struct_data_size(fi->type);
        if (n == 0) return luaL_error(L, "field '%s': unsupported struct size", fi->name);
        if (lua_isnil(L, value_idx)) return luaL_error(L, "field '%s': boxed struct expected", fi->name);
        uintptr_t addr = 0;
        const uint8_t* src = nullptr;
        value_slot table_slot;
        if (lua_istable(L, value_idx)) {
            if (!lua_struct_table_read(L, value_idx, fi->type, table_slot.bytes, n))
                return luaL_error(L, "field '%s': struct table type, size or data does not match the field", fi->name);
            src = table_slot.bytes;
        } else if (auto* b = (lua_ref*)test_udata(L, value_idx, mt_ref)) {
            Il2CppClass* expected_class = nullptr;
            try {
                Class expected_type(fi->type);
                expected_class = expected_type.IsValid() ? expected_type.GetClass() : nullptr;
            } catch (...) {
            }
            if (!b->inst || !address_plausible(b->inst) || !expected_class || b->klass != expected_class ||
                !class_metadata_readable(b->klass))
                return luaL_error(L, "field '%s': boxed struct type does not match the field", fi->name);
            size_t boxed_size = static_cast<size_t>(b->klass->instance_size);
            if (boxed_size < sizeof(Il2CppObject) || n > boxed_size - sizeof(Il2CppObject) ||
                !is_readable_bytes((const void*)b->inst, boxed_size))
                return luaL_error(L, "field '%s': boxed struct storage is invalid", fi->name);
            src = (const uint8_t*)b->inst + sizeof(Il2CppObject);
        } else {
            bool is_ref = false;
            addr = ref_address_at(L, value_idx, is_ref);
            if (!addr || !address_plausible(addr)) return luaL_error(L, "field '%s': boxed struct or address expected", fi->name);
            src = (const uint8_t*)addr;
        }
        if (!is_readable_bytes(src, n)) return luaL_error(L, "field '%s': struct memory is not readable", fi->name);
        if (is_static) {
            if (m.il2cpp_runtime_class_init && fi->parent) m.il2cpp_runtime_class_init(fi->parent);
            m.il2cpp_field_static_set_value(fi, const_cast<uint8_t*>(src));
            return 0;
        }
        if (!r->inst) return luaL_error(L, "field '%s' needs an object instance", fi->name);
        check_instance_readable(L, r, fi, field_size);
        memcpy((uint8_t*)r->inst + fi->offset, src, n);
        return 0;
    }
    value_slot arg_slot;
    value_slot store_slot;
    void* arg = k == value_kind::object && !fi->type->byref
        ? lua_to_arg_shaped(L, value_idx, fi->type, arg_slot)
        : lua_to_arg(L, value_idx, k, arg_slot);
    void* src = slot_source(k, arg, store_slot);
    if (is_static) {
        if (m.il2cpp_runtime_class_init && fi->parent) m.il2cpp_runtime_class_init(fi->parent);
        m.il2cpp_field_static_set_value(fi, src);
        return 0;
    }
    if (!r->inst) return luaL_error(L, "field '%s' needs an object instance", fi->name);
    check_instance_readable(L, r, fi, field_size);
    memcpy((uint8_t*)r->inst + fi->offset, src, kind_size(k));
    return 0;
}

static lua_ref* closure_self(lua_State* L, int& offset) {
    auto* r = (lua_ref*)lua_touserdata(L, lua_upvalueindex(1));
    offset = (lua_gettop(L) >= 1 && lua_rawequal(L, 1, lua_upvalueindex(1))) ? 1 : 0;
    return r;
}

static Il2CppClass* class_from_arg(lua_State* L, int idx) {
    if (lua_type(L, idx) == LUA_TSTRING) return find_class_cached(lua_tostring(L, idx), "");
    auto* r = (lua_ref*)test_udata(L, idx, mt_ref);
    return r ? r->klass : nullptr;
}

static std::string lua_unity_object_name(Il2CppObject* o) {
    Il2CppClass* uo = find_class_cached("UnityEngine.Object", "");
    if (!uo || !unity_object_alive(o) || !is_unity_object_class(o->klass)) return "";
    const auto& cand = find_candidates(uo, "get_name", 0);
    if (cand.empty()) return "";
    char err[128];
    void* ret = invoke_raw(cand.front(), o, nullptr, err, sizeof(err));
    if (!ret) return "";
    std::string name;
    if (!safe_managed_string_to_utf8((BNM::Structures::Mono::String*)ret, name)) return "";
    return name;
}

static std::string lua_class_full_name(Il2CppClass* k) {
    if (!class_metadata_readable(k)) return "?";
    char name[512];
    if (!safe_copy_cstring(k->name, name, sizeof(name))) return "?";
    std::string result = name;
    if (k->namespaze) {
        char namespaze[512];
        if (safe_copy_cstring(k->namespaze, namespaze, sizeof(namespaze)) && namespaze[0] != '\0')
            result = std::string(namespaze) + "." + result;
    }
    return result;
}

static int l_ref_call_member(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    const char* name = lua_tostring(L, lua_upvalueindex(2));
    int argc = lua_gettop(L) - off;
    if (!r->klass) return luaL_error(L, "invalid class");
    const auto& cand = find_candidates(r->klass, name, argc);
    MethodInfo* mi = choose_overload(L, cand, off + 1, argc);
    if (!mi && !cand.empty() && cand.front()->is_generic)
        return luaL_error(L, "open generic '%s' needs make_generic or get_method(name, signature) for a concrete overload", name);
    if (!mi) return luaL_error(L, "no matching overload of '%s' for %d arguments, use get_method(name, signature)", name, argc);
    return invoke_method_info(L, mi, (Il2CppObject*)r->inst, off + 1, argc);
}

static int l_ref_is_valid(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    lua_pushboolean(L, ref_is_valid(r));
    return 1;
}

static int l_ref_get_method(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    const char* name = luaL_checkstring(L, off + 1);
    MethodInfo* mi = nullptr;
    if (lua_type(L, off + 2) == LUA_TSTRING) {
        if (r->klass) {
            const std::vector<std::string> wanted = sig_split(lua_tostring(L, off + 2));
            const auto& cand = find_candidates(r->klass, name, (int)wanted.size());
            for (int allow_generic = 0; allow_generic < 2 && !mi; allow_generic++)
                for (auto* c : cand)
                    if ((allow_generic || !c->is_generic) && method_matches_signature(c, wanted)) { mi = c; break; }
            if (!mi) {
                std::string list;
                for (auto* c : find_candidates(r->klass, name, -1)) list += "\n  " + method_signature_text(c);
                return luaL_error(L, "method '%s' with signature '%s' not found, available:%s", name, lua_tostring(L, off + 2), list.c_str());
            }
        }
    } else {
        int argc = lua_gettop(L) >= off + 2 ? lua_check_integral<int>(L, off + 2) : -1;
        if (r->klass) {
            const auto& cand = find_candidates(r->klass, name, argc);
            for (auto* candidate : cand) {
                if (candidate->is_generic) continue;
                if (mi && method_signature_text(mi)==method_signature_text(candidate)) continue;
                if (mi) return luaL_error(L,"ambiguous overload '%s', supply a parameter signature",name);
                mi = candidate;
            }
            if (!mi && cand.size()==1) mi = cand.front();
            if (!mi && cand.size()>1) return luaL_error(L,"ambiguous generic overload '%s'",name);
        }
    }
    push_method(L, mi, (Il2CppObject*)r->inst);
    return 1;
}

static int l_ref_get_generic_method(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    const char* name = luaL_checkstring(L, off + 1);
    int argc = lua_gettop(L) >= off + 2 ? lua_check_integral<int>(L, off + 2) : -1;
    if (!r->klass) return luaL_error(L, "invalid class");
    const auto& candidates = find_candidates(r->klass, name, argc);
    MethodInfo* selected=nullptr;
    for (auto* candidate : candidates) {
        if (!method_metadata_readable(candidate) || !candidate->is_generic || candidate->is_inflated) continue;
        if (selected) return luaL_error(L,"ambiguous open generic '%s', supply a full parameter signature to get_method",name);
        selected=candidate;
    }
    if (selected) {
        push_method(L,selected,(Il2CppObject*)r->inst);
        return 1;
    }
    std::string available;
    for (auto* candidate : find_candidates(r->klass, name, -1))
        if (candidate->is_generic && !candidate->is_inflated)
            available += "\n  " + method_signature_text(candidate);
    return luaL_error(L, "open generic method '%s' not found for %d parameters; available:%s", name, argc, available.c_str());
}

static std::string member_key(std::string text) {
    if (text.starts_with("<") && text.ends_with(">k__BackingField")) text = text.substr(1, text.find('>') - 1);
    text.erase(std::remove(text.begin(), text.end(), '_'), text.end());
    for (auto& c : text) c = (char)std::tolower((unsigned char)c);
    return text;
}

static member_info resolve_field(Il2CppClass* klass, const char* name, bool fields_only, std::string& suggestion) {
    auto exact = find_member(klass, name);
    if (exact.field || (!fields_only && exact.getter)) return exact;
    std::string wanted = member_key(name);
    if (wanted.empty() || wanted.size() > 200) return {};
    size_t best = SIZE_MAX;
    auto consider = [&](const char* raw) {
        char text[256];
        if (!safe_copy_cstring(raw, text, sizeof(text))) return false;
        std::string key = member_key(text);
        if (key == wanted) return true;
        std::vector<size_t> costs(wanted.size() + 1);
        for (size_t j = 0; j < costs.size(); ++j) costs[j] = j;
        for (char c : key) {
            size_t prev = costs[0]++;
            for (size_t j = 1; j < costs.size(); ++j) {
                size_t old = costs[j];
                costs[j] = std::min({old + 1, costs[j-1] + 1, prev + (c != wanted[j-1])});
                prev = old;
            }
        }
        if (costs.back() < best) { best = costs.back(); suggestion = text; }
        return false;
    };
    for (Class current(klass); current.IsValid() && current.GetClass(); current = current.GetParent()) {
        if (!fields_only) for (const auto& prop : lua_properties(current.GetClass())) {
            auto* info = &prop;
            if (info && is_readable_bytes(info, sizeof(PropertyInfo)) && info->get && consider(info->name))
                return find_member(klass, info->name);
        }
        for (auto& field : current.GetFields(false)) {
            auto* info = field.GetInfo();
            if (field_metadata_readable(info) && consider(info->name)) return {info, nullptr, nullptr, false, true};
        }
    }
    return {};
}

static int l_ref_get_field(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    const char* name = luaL_checkstring(L, off + 1);
    if (!r->klass) return luaL_error(L, "invalid class");
    std::string suggestion;
    auto m = resolve_field(r->klass, name, false, suggestion);
    if (m.getter) return invoke_method_info(L, m.getter, (Il2CppObject*)r->inst, 1, 0);
    if (!m.field) return luaL_error(L, "field '%s' not found, try '%s' or list_fields()", name, suggestion.c_str());
    return read_field(L, r, m.field);
}

static int l_ref_set_field(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    const char* name = luaL_checkstring(L, off + 1);
    if (!r->klass) return luaL_error(L, "invalid class");
    member_info m = find_member(r->klass, name);
    if (!m.field) return luaL_error(L, "field '%s' not found", name);
    return write_field(L, r, m.field, off + 2);
}

static int l_ref_new(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    int argc = lua_gettop(L) - off;
    if (!class_metadata_readable(r->klass)) return luaL_error(L, "class metadata is invalid");
    auto& m = BNM::Internal::il2cppMethods;
    if (!m.il2cpp_object_new) return luaL_error(L, "il2cpp_object_new is unavailable");
    if (m.il2cpp_runtime_class_init) m.il2cpp_runtime_class_init(r->klass);
    const auto& cand = find_candidates(r->klass, ".ctor", argc);
    MethodInfo* mi = choose_overload(L, cand, off + 1, argc);
    if (!mi && !argc && m.il2cpp_class_get_type && struct_data_size(m.il2cpp_class_get_type(r->klass))) {
        value_slot zero{};
        auto* boxed = box_struct_value(r->klass, zero.bytes);
        if (!boxed) return luaL_error(L, "default struct boxing failed");
        push_object(L, boxed);
        return 1;
    }
    if (!mi) return luaL_error(L, "no constructor takes %d arguments", argc);
    Il2CppObject* obj = m.il2cpp_object_new(r->klass);
    if (!obj || !is_readable_bytes(obj, sizeof(Il2CppObject)) || !class_metadata_readable(obj->klass) || obj->klass != r->klass)
        return luaL_error(L, "object allocation returned an invalid object");
    int base = lua_gettop(L);
    invoke_method_info(L, mi, obj, off + 1, argc);
    lua_settop(L, base);
    push_object(L, obj);
    return 1;
}

static int component_call(lua_State* L, const lua_ref* r, const char* method_name, Il2CppClass* target) {
    if (!r || !r->inst || !ref_is_valid(r)) return luaL_error(L, "valid object expected");
    if (!class_metadata_readable(target)) return luaL_error(L, "component type metadata is invalid");
    Il2CppObject* type_obj = (Il2CppObject*)Class(target).GetMonoType();
    if (!type_obj || !unity_object_alive(type_obj)) return luaL_error(L, "%s: System.Type is unavailable", method_name);
    const auto& cand = find_candidates(r->klass, method_name, 1);
    MethodInfo* chosen = nullptr;
    for (auto* mi : cand) {
        if (type_full_name(bnm_method_parameter_type(mi, 0)) == "System.Type") {
            chosen = mi;
            break;
        }
    }
    if (!chosen) return luaL_error(L, "%s(System.Type) not found", method_name);
    void* args[1] = {type_obj};
    char err[384];
    void* ret = invoke_raw(chosen, (void*)r->inst, args, err, sizeof(err));
    if (err[0] != '\0') return luaL_error(L, "%s", err);
    push_object(L, (Il2CppObject*)ret);
    return 1;
}

static int l_ref_get_component(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    return component_call(L, r, "GetComponent", class_from_arg(L, off + 1));
}

static int l_ref_add_component(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    return component_call(L, r, "AddComponent", class_from_arg(L, off + 1));
}

static int l_ref_get_component_in_children(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    return component_call(L, r, "GetComponentInChildren", class_from_arg(L, off + 1));
}

static int destroy_object(lua_State* L, uintptr_t addr, bool has_delay, float delay) {
    if (!addr || !address_plausible(addr) || !unity_object_alive((Il2CppObject*)addr) ||
        !is_unity_object_class(((Il2CppObject*)addr)->klass))
        return luaL_error(L, "valid UnityEngine.Object expected");
    Il2CppClass* uo = find_class_cached("UnityEngine.Object", "");
    if (!uo) return luaL_error(L, "UnityEngine.Object not found");
    int argc = has_delay ? 2 : 1;
    const auto& cand = find_candidates(uo, "Destroy", argc);
    MethodInfo* mi = cand.empty() ? nullptr : cand.front();
    if (!mi) return luaL_error(L, "Object.Destroy not found");
    void* args[2] = {(void*)addr, &delay};
    char err[384];
    invoke_raw(mi, nullptr, args, err, sizeof(err));
    if (err[0] != '\0') return luaL_error(L, "%s", err);
    return 0;
}

static int l_ref_destroy(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    if (!r->inst) return luaL_error(L, "object expected");
    bool has_delay = lua_gettop(L) >= off + 1 && lua_isnumber(L, off + 1);
    float delay = has_delay ? (float)lua_tonumber(L, off + 1) : 0.0f;
    return destroy_object(L, r->inst, has_delay, delay);
}

static int l_ref_debug_info(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    char buf[320];
    void* cached = nullptr;
    bool plausible = address_plausible(r->inst);
    int cached_offset = unity_cached_ptr_offset();
    uintptr_t cached_address = r->inst;
    if (cached_offset >= 0 && cached_address <= UINTPTR_MAX - (uintptr_t)cached_offset)
        cached_address += (uintptr_t)cached_offset;
    else
        cached_address = 0;
    if (r->inst && plausible && cached_address && is_unity_object_class(r->klass))
        safe_copy_bytes((const void*)cached_address, &cached, sizeof(cached));
    snprintf(buf, sizeof(buf), "addr=0x%llX plausible=%d klass=%s unity_object=%d cached_ptr=%p offset=%d valid=%d",
             (unsigned long long)r->inst, plausible ? 1 : 0, lua_class_full_name(r->klass).c_str(),
             r->klass && is_unity_object_class(r->klass) ? 1 : 0, cached, cached_offset, ref_is_valid(r) ? 1 : 0);
    lua_pushstring(L, buf);
    return 1;
}

static int l_ref_get_class(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    push_ref(L, r->klass, nullptr);
    return 1;
}


static int push_objects_of_class(lua_State* L, Il2CppClass* klass);


static int l_get_builtin_resource(lua_State* L) {
    Il2CppClass* target = class_from_arg(L, 1);
    const char* path = luaL_checkstring(L, 2);
    if (!class_metadata_readable(target)) return luaL_error(L, "resource type class metadata is invalid");

    auto mono_type = Class(target).GetMonoType();
    if (!mono_type || !unity_object_alive((Il2CppObject*)mono_type)) return luaL_error(L, "resource MonoType unavailable");

    using mono_type_t = decltype(mono_type);
    using mono_string_t = decltype(CreateMonoString(path));
    using builtin_resource_fn = Il2CppObject* (*)(mono_type_t, mono_string_t);
    static builtin_resource_fn get_builtin_resource =
            (builtin_resource_fn)BNM::GetExternMethod("UnityEngine.Resources::GetBuiltinResource");

    if (!get_builtin_resource)
        return luaL_error(L, "UnityEngine.Resources::GetBuiltinResource not found");

    mono_string_t managed_path = CreateMonoString(path);
    if (!managed_path) return luaL_error(L, "resource path allocation failed");
    Il2CppObject* resource = nullptr;
    try {
        resource = get_builtin_resource(mono_type, managed_path);
    } catch (const std::exception& e) {
        return luaL_error(L, "GetBuiltinResource native exception: %s", e.what() ? e.what() : "unknown");
    } catch (...) {
        return luaL_error(L, "GetBuiltinResource raised an unknown native exception");
    }
    if (!resource) {
        lua_pushnil(L);
        return 1;
    }

    push_object(L, resource);
    return 1;
}

static int l_ref_find_objects(lua_State* L) {
    int off = 0;
    lua_ref* r = closure_self(L, off);
    if (!r->klass) return luaL_error(L, "invalid class");
    return push_objects_of_class(L, r->klass);
}

static void push_ref_closure(lua_State* L, int self_idx, lua_CFunction fn) {
    lua_pushvalue(L, self_idx);
    lua_pushcclosure(L, fn, 1);
}

static lua_CFunction lua_reflect_sugar(const char* key);

static int collection_index(lua_State* L);

static member_info find_lua_member(Il2CppClass* klass, const char* key) {
    struct member_entry {
        Il2CppClass* owner{};
        std::string name;
        member_info member{};
    };
    static thread_local std::vector<member_entry> entries(128);
    std::string_view name(key);
    if (name.size() > 64) return find_member(klass, key);
    auto hash = std::hash<std::string_view>{}(name) ^ ((uintptr_t)klass >> 4);
    auto& entry = entries[hash % entries.size()];
    if (entry.owner == klass && entry.name == name)
        return class_metadata_readable(klass) ? entry.member : member_info{};
    auto member = find_member(klass, key);
    if (cacheable_member(member)) {
        entry.name = name;
        entry.owner = klass;
        entry.member = member;
    }
    return member;
}

static int l_ref_index(lua_State* L) {
    if (lua_type(L, 2) == LUA_TNUMBER) return collection_index(L);
    auto* r = (lua_ref*)luaL_checkudata(L, 1, mt_ref);
    const char* key = luaL_checkstring(L, 2);
    if (strcmp(key, "addr") == 0) {
        if (r->inst > 9007199254740991ULL) return push_pointer(L, r->inst);
        lua_pushnumber(L, (double)r->inst);
        return 1;
    }
    if (strcmp(key, "class_name") == 0) {
        char name[512] = "";
        if (class_metadata_readable(r->klass) && r->klass->name)
            safe_copy_cstring(r->klass->name, name, sizeof(name));
        lua_pushstring(L, name);
        return 1;
    }
    if (strcmp(key, "full_name") == 0) {
        lua_pushstring(L, lua_class_full_name(r->klass).c_str());
        return 1;
    }
    struct sugar_entry {
        const char* name;
        lua_CFunction fn;
    };
    static const sugar_entry sugar[] = {
            {"is_valid", l_ref_is_valid},
            {"get_method", l_ref_get_method},
            {"get_generic_method", l_ref_get_generic_method},
            {"get_field", l_ref_get_field},
            {"set_field", l_ref_set_field},
            {"new", l_ref_new},
            {"get_component", l_ref_get_component},
            {"add_component", l_ref_add_component},
            {"get_component_in_children", l_ref_get_component_in_children},
            {"destroy", l_ref_destroy},
            {"get_class", l_ref_get_class},
            {"debug_info", l_ref_debug_info},
            {"find_objects", l_ref_find_objects}
    };
    for (const auto& s : sugar) {
        if (strcmp(key, s.name) == 0) {
            push_ref_closure(L, 1, s.fn);
            return 1;
        }
    }
    if (lua_CFunction extension = lua_reflect_sugar(key)) {
        push_ref_closure(L, 1, extension);
        return 1;
    }
    if (!r->klass) return luaL_error(L, "invalid class");
    member_info m = find_lua_member(r->klass, key);
    if (!m.found && !m.has_method) return luaL_error(L, "member '%s' not found", key);
    if (m.getter) return invoke_method_info(L, m.getter, (Il2CppObject*)r->inst, 2, 0);
    if (m.field) return read_field(L, r, m.field);
    if (m.found) return luaL_error(L, "property '%s' has no getter", key);
    lua_pushvalue(L, 1);
    lua_pushstring(L, key);
    lua_pushcclosure(L, l_ref_call_member, 2);
    return 1;
}

static int l_ref_newindex(lua_State* L) {
    auto* r = (lua_ref*)luaL_checkudata(L, 1, mt_ref);
    const char* key = luaL_checkstring(L, 2);
    if (!r->klass) return luaL_error(L, "invalid class");
    member_info m = find_lua_member(r->klass, key);
    if (!m.found) return luaL_error(L, "member '%s' not found", key);
    if (m.setter) {
        invoke_method_info(L, m.setter, (Il2CppObject*)r->inst, 3, 1);
        return 0;
    }
    if (m.field) return write_field(L, r, m.field, 3);
    return luaL_error(L, "property '%s' has no setter", key);
}

static int l_ref_tostring(lua_State* L) {
    auto* r = (lua_ref*)luaL_checkudata(L, 1, mt_ref);
    std::string name = r->inst && address_plausible(r->inst) ? lua_unity_object_name((Il2CppObject*)r->inst) : "";
    char buf[320];
    if (!name.empty())
        snprintf(buf, sizeof(buf), "%s<%s @ 0x%llX>", lua_class_full_name(r->klass).c_str(), name.c_str(), (unsigned long long)r->inst);
    else
        snprintf(buf, sizeof(buf), "%s<@ 0x%llX>", lua_class_full_name(r->klass).c_str(), (unsigned long long)r->inst);
    lua_pushstring(L, buf);
    return 1;
}

static int l_ref_gc(lua_State* L) {
    auto* r = (lua_ref*)lua_touserdata(L, 1);
    if (r) {
        free_handle(r->handle);
        r->handle = (Il2CppGCHandle)0;
    }
    return 0;
}

static int l_ref_eq(lua_State* L) {
    auto* a = (lua_ref*)test_udata(L, 1, mt_ref);
    auto* b = (lua_ref*)test_udata(L, 2, mt_ref);
    lua_pushboolean(L, a && b && a->inst == b->inst && (a->inst != 0 || a->klass == b->klass));
    return 1;
}

static int l_method_call_common(lua_State* L, const lua_method* m, int first, int argc) {
    return invoke_method_info(L, m->info, (Il2CppObject*)m->inst, first, argc);
}

static int l_method_call(lua_State* L) {
    auto* m = (lua_method*)luaL_checkudata(L, 1, mt_method);
    return l_method_call_common(L, m, 2, lua_gettop(L) - 1);
}

static lua_method* method_closure_self(lua_State* L, int& offset) {
    auto* m = (lua_method*)lua_touserdata(L, lua_upvalueindex(1));
    offset = (lua_gettop(L) >= 1 && lua_rawequal(L, 1, lua_upvalueindex(1))) ? 1 : 0;
    return m;
}

static int l_method_invoke(lua_State* L) {
    int off = 0;
    lua_method* m = method_closure_self(L, off);
    return l_method_call_common(L, m, off + 1, lua_gettop(L) - off);
}

static int l_method_is_valid(lua_State* L) {
    int off = 0;
    lua_method* m = method_closure_self(L, off);
    lua_pushboolean(L, method_metadata_readable(m->info) && m->info->methodPointer);
    return 1;
}

static int l_method_get_name(lua_State* L) {
    int off = 0;
    lua_method* m = method_closure_self(L, off);
    if (!method_metadata_readable(m->info)) return luaL_error(L, "invalid method");
    char name[512];
    if (!safe_copy_cstring(m->info->name, name, sizeof(name))) return luaL_error(L, "invalid method name");
    lua_pushstring(L, name);
    return 1;
}

static int l_method_get_param_count(lua_State* L) {
    int off = 0;
    lua_method* m = method_closure_self(L, off);
    if (!method_metadata_readable(m->info)) return luaL_error(L, "invalid method metadata");
    lua_pushnumber(L, m->info->parameters_count);
    return 1;
}

static int l_method_get_return_type(lua_State* L) {
    int off = 0;
    lua_method* m = method_closure_self(L, off);
    if (!method_metadata_readable(m->info)) return luaL_error(L, "invalid method metadata");
    lua_pushstring(L, type_full_name(m->info->return_type).c_str());
    return 1;
}

static int l_method_make_generic(lua_State* L) {
    int off = 0;
    lua_method* method = method_closure_self(L, off);
    if (!method_metadata_readable(method->info) || !method->info->is_generic || method->info->is_inflated)
        return luaL_error(L, "make_generic requires an open generic method definition");
    int type_count = lua_gettop(L) - off;
    if (type_count <= 0 || type_count > 32)
        return luaL_error(L, "make_generic expects between 1 and 32 generic type arguments");
    std::vector<CompileTimeClass> generic_types;
    generic_types.reserve((size_t)type_count);
    for (int i = 0; i < type_count; i++) {
        Il2CppClass* type_class = class_from_arg(L, off + 1 + i);
        if (!class_metadata_readable(type_class))
            return luaL_error(L, "generic type argument %d is not a valid class name or class reference", i + 1);
        Class target_class(type_class);
        if (!target_class.GetMonoType())
            return luaL_error(L, "generic type argument %d has no managed System.Type", i + 1);
        generic_types.push_back(target_class.GetCompileTimeClass());
    }
    MethodBase generic_definition(method->info);
    MethodBase closed_method = generic_definition.GetGeneric(generic_types);
    auto* closed_info = closed_method.GetInfo();
    if (!closed_method.IsValid() || !method_metadata_readable(closed_info) || !closed_info->methodPointer ||
        (closed_info->is_generic && !closed_info->is_inflated))
        return luaL_error(L, "IL2CPP could not construct the requested generic method; check generic argument count and constraints");
    push_method(L, closed_info, (Il2CppObject*)method->inst);
    return 1;
}

static int l_method_set_instance(lua_State* L) {
    int off = 0;
    lua_method* m = method_closure_self(L, off);
    bool is_ref = false;
    uintptr_t addr = lua_isnil(L, off + 1) ? 0 : ref_address_at(L, off + 1, is_ref);
    if (addr) {
        if (!method_metadata_readable(m->info)) return luaL_error(L,"method unavailable");
        if (m->info->flags & 0x10) return luaL_error(L,"static method has no receiver");
        auto* owner=method_owner_class(m->info,0);
        if (!managed_argument_fits((Il2CppObject*)addr,owner))
            return luaL_error(L,"receiver is destroyed or incompatible with '%s'",m->info->name);
    }
    auto retained = new_handle((Il2CppObject*)addr);
    if (addr && !retained) return luaL_error(L,"could not retain receiver");
    free_handle(m->handle);
    m->inst = addr;
    m->handle = retained;
    return 0;
}

static int l_method_index(lua_State* L) {
    luaL_checkudata(L, 1, mt_method);
    const char* key = luaL_checkstring(L, 2);
    struct sugar_entry {
        const char* name;
        lua_CFunction fn;
    };
    static const sugar_entry sugar[] = {
            {"invoke", l_method_invoke},
            {"is_valid", l_method_is_valid},
            {"get_name", l_method_get_name},
            {"get_param_count", l_method_get_param_count},
            {"get_return_type", l_method_get_return_type},
            {"make_generic", l_method_make_generic},
            {"set_instance", l_method_set_instance}
    };
    for (const auto& s : sugar) {
        if (strcmp(key, s.name) == 0) {
            push_ref_closure(L, 1, s.fn);
            return 1;
        }
    }
    return luaL_error(L, "method has no member '%s'", key);
}

static int l_method_gc(lua_State* L) {
    auto* m = (lua_method*)lua_touserdata(L, 1);
    if (m) {
        free_handle(m->handle);
        m->handle = (Il2CppGCHandle)0;
    }
    return 0;
}

static int l_method_tostring(lua_State* L) {
    auto* m = (lua_method*)luaL_checkudata(L, 1, mt_method);
    char name[192] = "invalid";
    if (method_metadata_readable(m->info)) safe_copy_cstring(m->info->name, name, sizeof(name));
    char buf[256];
    snprintf(buf, sizeof(buf), "method<%s>", name);
    lua_pushstring(L, buf);
    return 1;
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
