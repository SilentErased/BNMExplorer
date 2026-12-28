/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./lua_values.hpp
            Convert Lua and IL2CPP values
*/

#pragma once
#include <string>
#include <unordered_map>
#include <mutex>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <limits>
#include <type_traits>
#include <string_view>
#include <fcntl.h>
#include <unistd.h>

#include "autodetect/variant_namespace.hpp"
extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

using namespace BNM;
using namespace BNM::IL2CPP;
using namespace BNM::Structures::Unity;

enum class value_kind {
    unknown,
    nothing,
    boolean,
    int8,
    uint8,
    int16,
    uint16,
    int32,
    uint32,
    int64,
    uint64,
    float32,
    float64,
    string,
    vec2,
    vec3,
    vec4,
    color,
    enumeration,
    object,
    unsupported
};

static constexpr size_t max_value_slot_bytes = 1024;

struct value_slot {
    alignas(16) uint8_t bytes[max_value_slot_bytes];
};

struct vec_value {
    float c[4];
    int n;
    bool is_color;
};

static const int max_call_args = 16;
static const char* mt_vec = "luabnm.vec";
static const char* mt_ref = "luabnm.ref";
static const char* mt_method = "luabnm.method";
static const char* vec_keys_xyzw[4] = {"x", "y", "z", "w"};
static const char* vec_keys_rgba[4] = {"r", "g", "b", "a"};

static void push_object(lua_State* L, Il2CppObject* obj);
static uintptr_t ref_address_at(lua_State* L, int idx, bool& is_ref);
static uintptr_t lua_check_address(lua_State* L, int idx);
static bool address_plausible(uintptr_t p);
static bool is_readable_bytes(const void* ptr, size_t size);
static bool safe_copy_bytes(const void* ptr, void* output, size_t size);
static bool safe_copy_cstring(const char* value, char* output, size_t capacity);

static int absolute_index(lua_State* L, int idx) {
    return (idx < 0 && idx > LUA_REGISTRYINDEX) ? lua_gettop(L) + idx + 1 : idx;
}

#include "lua_pointer.hpp"

static uintptr_t lua_check_address(lua_State* L, int idx) {
    if (auto* pointer = as_pointer(L, idx)) return *pointer;
    if (lua_type(L, idx) == LUA_TSTRING) {
        size_t text_size = 0;
        const char* text = luaL_checklstring(L, idx, &text_size);
        if (!text || text_size == 0 || text[0] < '0' || text[0] > '9') luaL_argerror(L, idx, "non-negative address string expected");
        int base = text_size > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X') ? 16 : 10;
        errno = 0;
        char* end = nullptr;
        unsigned long long parsed = strtoull(text, &end, base);
        if (errno == ERANGE || end != text + text_size || parsed > static_cast<unsigned long long>(UINTPTR_MAX))
            luaL_argerror(L, idx, "address string is outside the pointer range or malformed");
        return static_cast<uintptr_t>(parsed);
    }
    lua_Number value = luaL_checknumber(L, idx);
    if (!std::isfinite(value) || value < 0 || std::floor(value) != value || value > 9007199254740991.0 ||
        static_cast<long double>(value) > static_cast<long double>(UINTPTR_MAX))
        luaL_argerror(L, idx, "numeric address must be an exact non-negative integer no larger than 2^53 - 1; use a hexadecimal string for larger addresses");
    return static_cast<uintptr_t>(value);
}

static std::string type_full_name(const Il2CppType* t) {
    if (!t || !address_plausible((uintptr_t)t) || !is_readable_bytes(t, sizeof(Il2CppType))) return "";
    try {
        Class c(t);
        if (!c.IsValid()) return "";
        auto* k = c.GetClass();
        if (!k || !address_plausible((uintptr_t)k) || !is_readable_bytes(k, sizeof(Il2CppClass))) return "";
        char class_name[512];
        if (!safe_copy_cstring(k->name, class_name, sizeof(class_name))) return "";
        std::string n = class_name;
        if (k->namespaze) {
            char namespace_name[512];
            if (safe_copy_cstring(k->namespaze, namespace_name, sizeof(namespace_name)) && namespace_name[0] != '\0')
                n = std::string(namespace_name) + "." + n;
        }
        return n;
    } catch (...) {
        return "";
    }
}

static value_kind kind_from_name(const std::string& n) {
    static const std::unordered_map<std::string, value_kind> table = {
        {"System.Void", value_kind::nothing},
        {"System.Boolean", value_kind::boolean},
        {"System.SByte", value_kind::int8},
        {"System.Byte", value_kind::uint8},
        {"System.Int16", value_kind::int16},
        {"System.UInt16", value_kind::uint16},
        {"System.Char", value_kind::uint16},
        {"System.Int32", value_kind::int32},
        {"System.UInt32", value_kind::uint32},
        {"System.Int64", value_kind::int64},
        {"System.UInt64", value_kind::uint64},
        {"System.IntPtr", sizeof(void*) == 4 ? value_kind::uint32 : value_kind::uint64},
        {"System.UIntPtr", sizeof(void*) == 4 ? value_kind::uint32 : value_kind::uint64},
        {"System.Single", value_kind::float32},
        {"System.Double", value_kind::float64},
        {"System.String", value_kind::string},
        {"System.Object", value_kind::object},
        {"UnityEngine.Vector2", value_kind::vec2},
        {"UnityEngine.Vector3", value_kind::vec3},
        {"UnityEngine.Vector4", value_kind::vec4},
        {"UnityEngine.Quaternion", value_kind::vec4},
        {"UnityEngine.Color", value_kind::color}
    };
    auto it = table.find(n);
    return it == table.end() ? value_kind::unknown : it->second;
}

static value_kind kind_from_type(const Il2CppType* t) {
    static std::unordered_map<const Il2CppType*, value_kind> cache;
    static std::mutex cache_mtx;
    if (!t || !address_plausible((uintptr_t)t) || !is_readable_bytes(t, sizeof(Il2CppType))) return value_kind::unsupported;
    {
        std::lock_guard<std::mutex> lk(cache_mtx);
        auto it = cache.find(t);
        if (it != cache.end()) return it->second;
    }
    if (t->type == IL2CPP_TYPE_BYREF) {
        const Il2CppType* element_type = t->data.type;
        return element_type && address_plausible((uintptr_t)element_type) && is_readable_bytes(element_type, sizeof(Il2CppType))
            ? kind_from_type(element_type) : value_kind::unsupported;
    }
    value_kind k = value_kind::unknown;
    switch (t->type) {
        case IL2CPP_TYPE_VOID: k = value_kind::nothing; break;
        case IL2CPP_TYPE_BOOLEAN: k = value_kind::boolean; break;
        case IL2CPP_TYPE_CHAR:
        case IL2CPP_TYPE_U2: k = value_kind::uint16; break;
        case IL2CPP_TYPE_I1: k = value_kind::int8; break;
        case IL2CPP_TYPE_U1: k = value_kind::uint8; break;
        case IL2CPP_TYPE_I2: k = value_kind::int16; break;
        case IL2CPP_TYPE_I4: k = value_kind::int32; break;
        case IL2CPP_TYPE_U4: k = value_kind::uint32; break;
        case IL2CPP_TYPE_I8: k = value_kind::int64; break;
        case IL2CPP_TYPE_U8: k = value_kind::uint64; break;
        case IL2CPP_TYPE_R4: k = value_kind::float32; break;
        case IL2CPP_TYPE_R8: k = value_kind::float64; break;
        case IL2CPP_TYPE_STRING: k = value_kind::string; break;
        case IL2CPP_TYPE_PTR:
        case IL2CPP_TYPE_FNPTR:
        case IL2CPP_TYPE_I:
        case IL2CPP_TYPE_U: k = sizeof(void*) == 4 ? value_kind::uint32 : value_kind::uint64; break;
        case IL2CPP_TYPE_ARRAY:
        case IL2CPP_TYPE_SZARRAY:
        case IL2CPP_TYPE_CLASS:
        case IL2CPP_TYPE_OBJECT: k = value_kind::object; break;
        case IL2CPP_TYPE_TYPEDBYREF:
        case IL2CPP_TYPE_VAR:
        case IL2CPP_TYPE_MVAR:
        case IL2CPP_TYPE_INTERNAL: k = value_kind::unsupported; break;
        default: k = kind_from_name(type_full_name(t)); break;
    }
    if (k == value_kind::unknown) {
        Class c(t);
        Il2CppClass* kl = c.IsValid() ? c.GetClass() : nullptr;
        auto& m = BNM::Internal::il2cppMethods;
        if (kl && m.il2cpp_class_is_enum && m.il2cpp_class_is_enum(kl)) k = value_kind::enumeration;
        else if (kl && m.il2cpp_class_is_valuetype && m.il2cpp_class_is_valuetype(kl)) k = value_kind::unsupported;
        else if (kl) k = value_kind::object;
        else k = value_kind::unsupported;
    }
    std::lock_guard<std::mutex> lk(cache_mtx);
    return cache.emplace(t, k).first->second;
}

static value_kind enum_underlying_kind(Il2CppClass* class_info) {
    if (!class_info || !address_plausible((uintptr_t)class_info) || !is_readable_bytes(class_info, sizeof(Il2CppClass))) return value_kind::unsupported;
    uint16_t field_count = 0;
    FieldInfo* fields = nullptr;
    if (!safe_copy_bytes(&class_info->field_count, &field_count, sizeof(field_count)) || field_count > 256 ||
        !safe_copy_bytes(&class_info->fields, &fields, sizeof(fields)) || (field_count && (!fields || !is_readable_bytes(fields, (size_t)field_count * sizeof(FieldInfo))))) return value_kind::unsupported;
    for (uint16_t i = 0; i < field_count; ++i) {
        FieldInfo field{};
        if (!safe_copy_bytes(fields + i, &field, sizeof(field)) || !field.type || !address_plausible((uintptr_t)field.type) ||
            !is_readable_bytes(field.type, sizeof(Il2CppType))) continue;
        char field_name[32];
        if (!safe_copy_cstring(field.name, field_name, sizeof(field_name)) || strcmp(field_name, "value__") != 0) continue;
        value_kind underlying = kind_from_type(field.type);
        switch (underlying) {
            case value_kind::int8:
            case value_kind::uint8:
            case value_kind::int16:
            case value_kind::uint16:
            case value_kind::int32:
            case value_kind::uint32:
            case value_kind::int64:
            case value_kind::uint64:
                return underlying;
            default:
                return value_kind::unsupported;
        }
    }
    return value_kind::unsupported;
}

static value_kind enum_underlying_kind(const Il2CppType* type) {
    if (!type || !address_plausible((uintptr_t)type) || !is_readable_bytes(type, sizeof(Il2CppType))) return value_kind::unsupported;
    Class enum_class(type);
    Il2CppClass* class_info = enum_class.IsValid() ? enum_class.GetClass() : nullptr;
    return enum_underlying_kind(class_info);
}

static size_t kind_size(value_kind k) {
    switch (k) {
        case value_kind::boolean:
        case value_kind::int8:
        case value_kind::uint8: return 1;
        case value_kind::int16:
        case value_kind::uint16: return 2;
        case value_kind::int32:
        case value_kind::uint32:
        case value_kind::float32:
        case value_kind::enumeration: return 4;
        case value_kind::int64:
        case value_kind::uint64:
        case value_kind::float64:
        case value_kind::vec2: return 8;
        case value_kind::string:
        case value_kind::object: return sizeof(void*);
        case value_kind::vec3: return 12;
        case value_kind::vec4:
        case value_kind::color: return 16;
        default: return 0;
    }
}

static bool kind_is_numeric(value_kind k) {
    switch (k) {
        case value_kind::int8:
        case value_kind::uint8:
        case value_kind::int16:
        case value_kind::uint16:
        case value_kind::int32:
        case value_kind::uint32:
        case value_kind::int64:
        case value_kind::uint64:
        case value_kind::float32:
        case value_kind::float64:
        case value_kind::enumeration: return true;
        default: return false;
    }
}

static bool kind_is_vector(value_kind k) {
    return k == value_kind::vec2 || k == value_kind::vec3 || k == value_kind::vec4 || k == value_kind::color;
}

static bool address_plausible(uintptr_t p) {
    return p >= 0x10000 && (p & 0x00FFFFFFFFFFFFFFULL) < 0x0001000000000000ULL;
}

static inline bool is_valid_pointer(const void* ptr) {
    return address_plausible(reinterpret_cast<uintptr_t>(ptr));
}

struct value_pipe_holder {
    int fds[2] = {-1, -1};
    bool failed = false;
    ~value_pipe_holder() {
        if (fds[0] >= 0) close(fds[0]);
        if (fds[1] >= 0) close(fds[1]);
    }
};

static bool safe_copy_bytes(const void* ptr, void* output, size_t size) {
    if (!ptr || !output || size == 0 || size > 4096 || !address_plausible((uintptr_t)ptr)) return false;
    uintptr_t base = (uintptr_t)ptr;
    if (base > UINTPTR_MAX - size) return false;
    static thread_local value_pipe_holder holder;
    if (holder.failed) return false;
    if (holder.fds[0] < 0 && pipe2(holder.fds, O_CLOEXEC | O_NONBLOCK) != 0) {
        holder.failed = true;
        return false;
    }
    ssize_t written;
    do {
        written = write(holder.fds[1], ptr, size);
    } while (written < 0 && errno == EINTR);
    if (written != (ssize_t)size) {
        char sink[256];
        ssize_t remaining = written > 0 ? written : 0;
        while (remaining > 0) {
            ssize_t count;
            do {
                count = read(holder.fds[0], sink, (size_t)remaining < sizeof(sink) ? (size_t)remaining : sizeof(sink));
            } while (count < 0 && errno == EINTR);
            if (count <= 0) break;
            remaining -= count;
        }
        return false;
    }
    size_t total = 0;
    auto* destination = static_cast<uint8_t*>(output);
    while (total < size) {
        ssize_t count;
        do {
            count = read(holder.fds[0], destination + total, size - total);
        } while (count < 0 && errno == EINTR);
        if (count <= 0) {
            char sink[256];
            ssize_t remaining = (ssize_t)(size - total);
            while (remaining > 0) {
                ssize_t drained;
                do {
                    drained = read(holder.fds[0], sink, (size_t)remaining < sizeof(sink) ? (size_t)remaining : sizeof(sink));
                } while (drained < 0 && errno == EINTR);
                if (drained <= 0) break;
                remaining -= drained;
            }
            return false;
        }
        total += (size_t)count;
    }
    return true;
}

static bool is_writable_bytes(const void* ptr, size_t size) {
    if (size == 0) return true;
    if (!ptr || size > 65536) return false;
    uintptr_t cursor = reinterpret_cast<uintptr_t>(ptr) & 0x00ffffffffffffffULL;
    if (!address_plausible(cursor) || cursor > UINTPTR_MAX - size) return false;
    uintptr_t end = cursor + size;
    FILE* maps = fopen("/proc/self/maps", "r");
    if (!maps) return false;
    char line[512];
    bool valid = true;
    while (cursor < end) {
        bool found = false;
        rewind(maps);
        while (fgets(line, sizeof(line), maps)) {
            unsigned long long map_start = 0;
            unsigned long long map_end = 0;
            char permissions[5] = {};
            if (sscanf(line, "%llx-%llx %4s", &map_start, &map_end, permissions) != 3) continue;
            uintptr_t region_start = static_cast<uintptr_t>(map_start);
            uintptr_t region_end = static_cast<uintptr_t>(map_end);
            if (cursor < region_start || cursor >= region_end) continue;
            if (permissions[1] != 'w') {
                valid = false;
                break;
            }
            cursor = std::min(end, region_end);
            found = true;
            break;
        }
        if (!valid || !found) {
            valid = false;
            break;
        }
    }
    fclose(maps);
    return valid;
}

static bool safe_write_bytes(void* ptr, const void* source, size_t size) {
    if (size == 0) return true;
    if (!ptr || !source || size > 65536 || !is_writable_bytes(ptr, size)) return false;
    uintptr_t base = reinterpret_cast<uintptr_t>(ptr);
    if (base > UINTPTR_MAX - size) return false;
    static thread_local value_pipe_holder holder;
    if (holder.failed) return false;
    if (holder.fds[0] < 0 && pipe2(holder.fds, O_CLOEXEC | O_NONBLOCK) != 0) {
        holder.failed = true;
        return false;
    }
    const auto* input = static_cast<const uint8_t*>(source);
    auto* output = static_cast<uint8_t*>(ptr);
    size_t offset = 0;
    while (offset < size) {
        size_t chunk = std::min<size_t>(256, size - offset);
        ssize_t written;
        do {
            written = write(holder.fds[1], input + offset, chunk);
        } while (written < 0 && errno == EINTR);
        if (written != static_cast<ssize_t>(chunk)) return false;
        ssize_t copied;
        do {
            copied = read(holder.fds[0], output + offset, chunk);
        } while (copied < 0 && errno == EINTR);
        if (copied != static_cast<ssize_t>(chunk)) {
            uint8_t sink[256];
            size_t remaining = copied > 0 ? chunk - static_cast<size_t>(copied) : chunk;
            while (remaining > 0) {
                ssize_t drained;
                do {
                    drained = read(holder.fds[0], sink, remaining < sizeof(sink) ? remaining : sizeof(sink));
                } while (drained < 0 && errno == EINTR);
                if (drained <= 0) break;
                remaining -= static_cast<size_t>(drained);
            }
            return false;
        }
        offset += chunk;
    }
    return true;
}

static bool is_readable_bytes(const void* ptr, size_t size) {
    if (!ptr || size == 0 || size > 16U * 1024U * 1024U || !address_plausible((uintptr_t)ptr)) return false;
    uintptr_t base = (uintptr_t)ptr;
    if (base > UINTPTR_MAX - size) return false;
    uint8_t scratch[1024];
    size_t offset = 0;
    while (offset < size) {
        size_t chunk = size - offset;
        if (chunk > sizeof(scratch)) chunk = sizeof(scratch);
        if (!safe_copy_bytes((const void*)(base + offset), scratch, chunk)) return false;
        offset += chunk;
    }
    return true;
}

static bool safe_copy_cstring(const char* value, char* output, size_t capacity) {
    if (!value || !output || capacity < 2 || capacity > 4096 || !address_plausible((uintptr_t)value)) return false;
    size_t offset = 0;
    while (offset < capacity - 1) {
        char chunk[32];
        size_t count = capacity - 1 - offset;
        if (count > sizeof(chunk)) count = sizeof(chunk);
        uintptr_t base = (uintptr_t)value;
        if (base > UINTPTR_MAX - offset) return false;
        if (!safe_copy_bytes((const void*)(base + offset), chunk, count)) {
            bool copied = false;
            for (size_t i = 0; i < count; i++) {
                if (!safe_copy_bytes((const void*)(base + offset + i), &chunk[i], 1)) return false;
                copied = true;
                if (chunk[i] == '\0') {
                    memcpy(output + offset, chunk, i + 1);
                    return true;
                }
            }
            if (!copied) return false;
        }
        for (size_t i = 0; i < count; i++) {
            output[offset + i] = chunk[i];
            if (chunk[i] == '\0') return true;
        }
        offset += count;
    }
    output[capacity - 1] = '\0';
    return false;
}

static bool safe_cstring_equals(const char* value, const char* expected) {
    if (!value || !expected) return false;
    char local[512];
    if (!safe_copy_cstring(value, local, sizeof(local))) return false;
    return strcmp(local, expected) == 0;
}

static void append_utf8_codepoint(std::string& output, uint32_t codepoint) {
    if (codepoint <= 0x7F) {
        output.push_back((char)codepoint);
    } else if (codepoint <= 0x7FF) {
        output.push_back((char)(0xC0 | (codepoint >> 6)));
        output.push_back((char)(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0xFFFF) {
        output.push_back((char)(0xE0 | (codepoint >> 12)));
        output.push_back((char)(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back((char)(0x80 | (codepoint & 0x3F)));
    } else {
        output.push_back((char)(0xF0 | (codepoint >> 18)));
        output.push_back((char)(0x80 | ((codepoint >> 12) & 0x3F)));
        output.push_back((char)(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back((char)(0x80 | (codepoint & 0x3F)));
    }
}

static bool safe_managed_string_to_utf8(const BNM::Structures::Mono::String* value, std::string& output, size_t max_chars = 512) {
    output.clear();
    if (!value || max_chars == 0 || max_chars > 1024) return false;
    uintptr_t base = (uintptr_t)value;
    if (!address_plausible(base) || base > UINTPTR_MAX - sizeof(Il2CppObject) - sizeof(int32_t)) return false;
    if (!is_readable_bytes(value, sizeof(Il2CppObject))) return false;
    int32_t length = 0;
    uintptr_t length_address = base + sizeof(Il2CppObject);
    if (!safe_copy_bytes((const void*)length_address, &length, sizeof(length)) || length < 0 || length > 1000000) return false;
    size_t take = std::min<size_t>((size_t)length, max_chars);
    if (take == 0) return true;
    if (take > (SIZE_MAX / sizeof(uint16_t))) return false;
    uintptr_t chars_address = length_address + sizeof(int32_t);
    if (chars_address > UINTPTR_MAX - take * sizeof(uint16_t)) return false;
    uint16_t chars[1024];
    if (!safe_copy_bytes((const void*)chars_address, chars, take * sizeof(uint16_t))) return false;
    output.reserve(take * 3 + 4);
    for (size_t i = 0; i < take; i++) {
        uint32_t codepoint = chars[i];
        if (codepoint >= 0xD800 && codepoint <= 0xDBFF) {
            if (i + 1 < take && chars[i + 1] >= 0xDC00 && chars[i + 1] <= 0xDFFF) {
                codepoint = 0x10000 + ((codepoint - 0xD800) << 10) + (chars[++i] - 0xDC00);
            } else {
                codepoint = 0xFFFD;
            }
        } else if (codepoint >= 0xDC00 && codepoint <= 0xDFFF) {
            codepoint = 0xFFFD;
        }
        append_utf8_codepoint(output, codepoint);
    }
    if ((size_t)length > take) output += "...";
    return true;
}

static constexpr size_t max_struct_bytes = max_value_slot_bytes;

static size_t struct_data_size(const Il2CppType* t) {
    if (!t || !address_plausible((uintptr_t)t) || !is_readable_bytes(t, sizeof(Il2CppType)) || !bnm_type_is_value_type(t)) return 0;
    try {
        Class c(t);
        auto* k = c.IsValid() ? c.GetClass() : nullptr;
        if (!k || !is_readable_bytes(k, sizeof(Il2CppClass)) || k->instance_size <= sizeof(Il2CppObject)) return 0;
        size_t n = (size_t)k->instance_size - sizeof(Il2CppObject);
        return n <= max_struct_bytes ? n : 0;
    } catch (...) {
        return 0;
    }
}

enum class arg_shape {
    normal,
    byref,
    inplace
};

static arg_shape arg_shape_of(const Il2CppType* t) {
    if (!t || !address_plausible((uintptr_t)t) || !is_readable_bytes(t, sizeof(Il2CppType))) return arg_shape::normal;
    if (t->byref || t->type == IL2CPP_TYPE_BYREF) return arg_shape::byref;
    value_kind k = kind_from_type(t);
    if ((k == value_kind::unsupported || k == value_kind::unknown) && bnm_type_is_value_type(t)) return arg_shape::inplace;
    return arg_shape::normal;
}

static int kind_components(value_kind k) {
    switch (k) {
        case value_kind::vec2: return 2;
        case value_kind::vec3: return 3;
        case value_kind::vec4:
        case value_kind::color: return 4;
        default: return 0;
    }
}

static bool read_vec(lua_State* L, int idx, vec_value& out) {
    idx = absolute_index(L, idx);
    out = {};
    if (!lua_istable(L, idx)) return false;
    lua_getfield(L, idx, "r");
    bool color = lua_isnumber(L, -1) != 0;
    lua_pop(L, 1);
    const char** keys = color ? vec_keys_rgba : vec_keys_xyzw;
    int count = 0;
    for (int i = 0; i < 4; i++) {
        lua_getfield(L, idx, keys[i]);
        if (lua_isnumber(L, -1)) {
            out.c[i] = (float)lua_tonumber(L, -1);
            count = i + 1;
        }
        lua_pop(L, 1);
    }
    if (count == 0) {
        for (int i = 0; i < 4; i++) {
            lua_rawgeti(L, idx, i + 1);
            if (lua_isnumber(L, -1)) {
                out.c[i] = (float)lua_tonumber(L, -1);
                count = i + 1;
            }
            lua_pop(L, 1);
        }
    }
    out.n = count;
    out.is_color = color;
    return count > 0;
}

static void push_vec(lua_State* L, const float* c, int n, bool is_color) {
    lua_createtable(L, 0, n);
    const char** keys = is_color ? vec_keys_rgba : vec_keys_xyzw;
    for (int i = 0; i < n; i++) {
        lua_pushnumber(L, c[i]);
        lua_setfield(L, -2, keys[i]);
    }
    luaL_getmetatable(L, mt_vec);
    lua_setmetatable(L, -2);
}

static int vec_arith(lua_State* L, char op) {
    vec_value a, b;
    bool a_vec = read_vec(L, 1, a);
    bool b_vec = read_vec(L, 2, b);
    float out[4] = {0, 0, 0, 0};
    int n = 0;
    bool is_color = false;
    if (a_vec && b_vec) {
        n = a.n < b.n ? a.n : b.n;
        is_color = a.is_color;
        for (int i = 0; i < n; i++) {
            switch (op) {
                case '+': out[i] = a.c[i] + b.c[i]; break;
                case '-': out[i] = a.c[i] - b.c[i]; break;
                case '*': out[i] = a.c[i] * b.c[i]; break;
                default: out[i] = b.c[i] != 0.0f ? a.c[i] / b.c[i] : 0.0f; break;
            }
        }
    } else if (a_vec && lua_isnumber(L, 2) && (op == '*' || op == '/')) {
        float s = (float)lua_tonumber(L, 2);
        n = a.n;
        is_color = a.is_color;
        for (int i = 0; i < n; i++) out[i] = op == '*' ? a.c[i] * s : (s != 0.0f ? a.c[i] / s : 0.0f);
    } else if (b_vec && lua_isnumber(L, 1) && op == '*') {
        float s = (float)lua_tonumber(L, 1);
        n = b.n;
        is_color = b.is_color;
        for (int i = 0; i < n; i++) out[i] = b.c[i] * s;
    } else {
        return luaL_error(L, "invalid vector operation");
    }
    push_vec(L, out, n, is_color);
    return 1;
}

static int l_vec_add(lua_State* L) { return vec_arith(L, '+'); }
static int l_vec_sub(lua_State* L) { return vec_arith(L, '-'); }
static int l_vec_mul(lua_State* L) { return vec_arith(L, '*'); }
static int l_vec_div(lua_State* L) { return vec_arith(L, '/'); }

static int l_vec_unm(lua_State* L) {
    vec_value a;
    if (!read_vec(L, 1, a)) return luaL_error(L, "vector expected");
    float out[4] = {0, 0, 0, 0};
    for (int i = 0; i < a.n; i++) out[i] = -a.c[i];
    push_vec(L, out, a.n, a.is_color);
    return 1;
}

static int l_vec_eq(lua_State* L) {
    vec_value a, b;
    if (!read_vec(L, 1, a) || !read_vec(L, 2, b) || a.n != b.n) {
        lua_pushboolean(L, 0);
        return 1;
    }
    for (int i = 0; i < a.n; i++) {
        if (a.c[i] != b.c[i]) {
            lua_pushboolean(L, 0);
            return 1;
        }
    }
    lua_pushboolean(L, 1);
    return 1;
}

static int l_vec_tostring(lua_State* L) {
    vec_value a;
    if (!read_vec(L, 1, a)) {
        lua_pushstring(L, "vec(?)");
        return 1;
    }
    char buf[128];
    int len = snprintf(buf, sizeof(buf), "(");
    for (int i = 0; i < a.n && len < (int)sizeof(buf) - 24; i++)
        len += snprintf(buf + len, sizeof(buf) - len, i ? ", %g" : "%g", a.c[i]);
    snprintf(buf + len, sizeof(buf) - len, ")");
    lua_pushstring(L, buf);
    return 1;
}

static int l_vec_length(lua_State* L) {
    vec_value a;
    if (!read_vec(L, 1, a)) return luaL_error(L, "vector expected");
    double sum = 0;
    for (int i = 0; i < a.n; i++) sum += (double)a.c[i] * a.c[i];
    lua_pushnumber(L, std::sqrt(sum));
    return 1;
}

static int l_vec_normalized(lua_State* L) {
    vec_value a;
    if (!read_vec(L, 1, a)) return luaL_error(L, "vector expected");
    double sum = 0;
    for (int i = 0; i < a.n; i++) sum += (double)a.c[i] * a.c[i];
    double len = std::sqrt(sum);
    float out[4] = {0, 0, 0, 0};
    for (int i = 0; i < a.n; i++) out[i] = len > 0 ? (float)(a.c[i] / len) : 0.0f;
    push_vec(L, out, a.n, a.is_color);
    return 1;
}

static int l_vec_dot(lua_State* L) {
    vec_value a, b;
    if (!read_vec(L, 1, a) || !read_vec(L, 2, b)) return luaL_error(L, "vector expected");
    int n = a.n < b.n ? a.n : b.n;
    double sum = 0;
    for (int i = 0; i < n; i++) sum += (double)a.c[i] * b.c[i];
    lua_pushnumber(L, sum);
    return 1;
}

static int l_vec_distance(lua_State* L) {
    vec_value a, b;
    if (!read_vec(L, 1, a) || !read_vec(L, 2, b)) return luaL_error(L, "vector expected");
    int n = a.n < b.n ? a.n : b.n;
    double sum = 0;
    for (int i = 0; i < n; i++) {
        double d = (double)a.c[i] - b.c[i];
        sum += d * d;
    }
    lua_pushnumber(L, std::sqrt(sum));
    return 1;
}

static int make_vec_from_args(lua_State* L, int n, bool is_color, float last_default) {
    float c[4] = {0, 0, 0, 0};
    c[n - 1] = last_default;
    int argc = lua_gettop(L);
    for (int i = 0; i < n && i < argc; i++) c[i] = (float)luaL_checknumber(L, i + 1);
    push_vec(L, c, n, is_color);
    return 1;
}

static int l_vec2(lua_State* L) { return make_vec_from_args(L, 2, false, 0.0f); }
static int l_vec3(lua_State* L) { return make_vec_from_args(L, 3, false, 0.0f); }
static int l_vec4(lua_State* L) { return make_vec_from_args(L, 4, false, 0.0f); }
static int l_quat(lua_State* L) { return make_vec_from_args(L, 4, false, 1.0f); }
static int l_color(lua_State* L) { return make_vec_from_args(L, 4, true, 1.0f); }

template<typename T>
static T lua_check_integral(lua_State* L, int idx) {
    const double value = luaL_checknumber(L, idx);
    bool invalid = !std::isfinite(value) || std::trunc(value) != value;
    if constexpr (std::is_signed_v<T> && sizeof(T) == sizeof(int64_t)) {
        invalid = invalid || value < -9223372036854775808.0 || value >= 9223372036854775808.0;
    } else if constexpr (!std::is_signed_v<T> && sizeof(T) == sizeof(uint64_t)) {
        invalid = invalid || value < 0.0 || value >= 18446744073709551616.0;
    } else {
        invalid = invalid || value < static_cast<double>(std::numeric_limits<T>::lowest()) ||
                  value > static_cast<double>(std::numeric_limits<T>::max());
    }
    if (invalid) luaL_argerror(L, idx, "integer is outside the native parameter range");
    return static_cast<T>(value);
}

static int64_t lua_check_int64(lua_State* L, int idx) {
    if (lua_type(L, idx) != LUA_TSTRING) return lua_check_integral<int64_t>(L, idx);
    size_t size = 0;
    const char* text = luaL_checklstring(L, idx, &size);
    const int base = size > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X') ? 16 : 10;
    errno = 0;
    char* end = nullptr;
    const long long value = strtoll(text, &end, base);
    if (size == 0 || errno == ERANGE || end != text + size)
        luaL_argerror(L, idx, "invalid signed 64-bit integer");
    return static_cast<int64_t>(value);
}

static uint64_t lua_check_uint64(lua_State* L, int idx) {
    if (auto* pointer = as_pointer(L, idx)) return *pointer;
    if (lua_type(L, idx) != LUA_TSTRING) return lua_check_integral<uint64_t>(L, idx);
    size_t size = 0;
    const char* text = luaL_checklstring(L, idx, &size);
    size_t start = 0;
    while (start < size && strchr(" \t\n\r\v\f", text[start]) && text[start] != '\0') ++start;
    if (start == size || text[start] == '-') luaL_argerror(L, idx, "invalid unsigned 64-bit integer");
    const int base = size > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X') ? 16 : 10;
    errno = 0;
    char* end = nullptr;
    const unsigned long long value = strtoull(text, &end, base);
    if (errno == ERANGE || end != text + size)
        luaL_argerror(L, idx, "invalid unsigned 64-bit integer");
    return static_cast<uint64_t>(value);
}

static auto lua_managed_string(lua_State* L, int idx) {
    size_t size = 0;
    const char* text = luaL_checklstring(L, idx, &size);
    if (size > UINT32_MAX) luaL_argerror(L, idx, "managed string is too long");
    if (memchr(text, '\0', size) && !BNM::Internal::il2cppMethods.il2cpp_string_new_len)
        luaL_argerror(L, idx, "embedded zero bytes need il2cpp_string_new_len");
    auto* value = CreateMonoString(std::string_view(text, size));
    if (!value) luaL_error(L, "could not allocate a managed string");
    return value;
}

static void* lua_to_arg(lua_State* L, int idx, value_kind k, value_slot& slot) {
    memset(slot.bytes, 0, sizeof(slot.bytes));
    switch (k) {
        case value_kind::boolean:
            slot.bytes[0] = lua_toboolean(L, idx) ? 1 : 0;
            return slot.bytes;
        case value_kind::int8: {
            int8_t v = lua_check_integral<int8_t>(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::uint8: {
            uint8_t v = lua_check_integral<uint8_t>(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::int16: {
            int16_t v = lua_check_integral<int16_t>(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::uint16: {
            uint16_t v = lua_check_integral<uint16_t>(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::int32:
        case value_kind::enumeration: {
            int32_t v = lua_check_integral<int32_t>(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::uint32: {
            uint32_t v = 0;
            if (sizeof(void*) == 4 && (as_pointer(L, idx) || lua_type(L, idx) == LUA_TSTRING)) {
                uint64_t raw = lua_check_uint64(L, idx);
                if (raw > UINT32_MAX) luaL_argerror(L, idx, "unsigned 32-bit integer out of range");
                v = static_cast<uint32_t>(raw);
            } else v = lua_check_integral<uint32_t>(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::int64: {
            int64_t v = lua_check_int64(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::uint64: {
            uint64_t v = lua_check_uint64(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::float32: {
            float v = (float)luaL_checknumber(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::float64: {
            double v = luaL_checknumber(L, idx);
            memcpy(slot.bytes, &v, sizeof(v));
            return slot.bytes;
        }
        case value_kind::string:
            if (lua_isnil(L, idx)) return nullptr;
            return lua_managed_string(L, idx);
        case value_kind::vec2:
        case value_kind::vec3:
        case value_kind::vec4:
        case value_kind::color: {
            vec_value v;
            if (!read_vec(L, idx, v)) luaL_error(L, "argument %d: vector table expected", idx);
            if (k == value_kind::color && v.n < 4) v.c[3] = 1.0f;
            memcpy(slot.bytes, v.c, kind_size(k));
            return slot.bytes;
        }
        case value_kind::object: {
            if (lua_isnil(L, idx)) return nullptr;
            if (lua_type(L, idx) == LUA_TSTRING) return lua_managed_string(L, idx);
            bool is_ref = false;
            uintptr_t addr = ref_address_at(L, idx, is_ref);
            return (void*)addr;
        }
        default:
            luaL_error(L, "argument %d: unsupported parameter type", idx);
            return nullptr;
    }
}

static void* slot_source(value_kind k, void* arg, value_slot& slot) {
    if (k == value_kind::string || k == value_kind::object) {
        memset(slot.bytes, 0, sizeof(slot.bytes));
        memcpy(slot.bytes, &arg, sizeof(arg));
        return slot.bytes;
    }
    return arg;
}

static void lua_push_int64_exact(lua_State* L, int64_t value) {
    constexpr int64_t max_exact = 9007199254740991LL;
    if (value >= -max_exact && value <= max_exact) {
        lua_pushnumber(L, static_cast<lua_Number>(value));
        return;
    }
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%lld", static_cast<long long>(value));
    lua_pushstring(L, buffer);
}

static void lua_push_uint64_exact(lua_State* L, uint64_t value) {
    constexpr uint64_t max_exact = 9007199254740991ULL;
    if (value <= max_exact) {
        lua_pushnumber(L, static_cast<lua_Number>(value));
        return;
    }
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%llu", static_cast<unsigned long long>(value));
    lua_pushstring(L, buffer);
}

static void push_from_memory(lua_State* L, value_kind k, const void* mem) {
    switch (k) {
        case value_kind::boolean: lua_pushboolean(L, *(const uint8_t*)mem != 0); break;
        case value_kind::int8: lua_pushnumber(L, *(const int8_t*)mem); break;
        case value_kind::uint8: lua_pushnumber(L, *(const uint8_t*)mem); break;
        case value_kind::int16: lua_pushnumber(L, *(const int16_t*)mem); break;
        case value_kind::uint16: lua_pushnumber(L, *(const uint16_t*)mem); break;
        case value_kind::int32:
        case value_kind::enumeration: lua_pushnumber(L, *(const int32_t*)mem); break;
        case value_kind::uint32: lua_pushnumber(L, *(const uint32_t*)mem); break;
        case value_kind::int64: lua_push_int64_exact(L, *(const int64_t*)mem); break;
        case value_kind::uint64: lua_push_uint64_exact(L, *(const uint64_t*)mem); break;
        case value_kind::float32: lua_pushnumber(L, *(const float*)mem); break;
        case value_kind::float64: lua_pushnumber(L, *(const double*)mem); break;
        case value_kind::string: {
            BNM::Structures::Mono::String* value = nullptr;
            memcpy(&value, mem, sizeof(value));
            std::string text;
            if (safe_managed_string_to_utf8(value, text)) lua_pushlstring(L, text.data(), text.size());
            else lua_pushnil(L);
            break;
        }
        case value_kind::vec2: push_vec(L, (const float*)mem, 2, false); break;
        case value_kind::vec3: push_vec(L, (const float*)mem, 3, false); break;
        case value_kind::vec4: push_vec(L, (const float*)mem, 4, false); break;
        case value_kind::color: push_vec(L, (const float*)mem, 4, true); break;
        case value_kind::object: push_object(L, *(Il2CppObject* const*)mem); break;
        default: lua_pushnil(L); break;
    }
}

static void push_return(lua_State* L, value_kind k, void* ret) {
    if (!ret) {
        lua_pushnil(L);
        return;
    }
    if (k == value_kind::string) {
        std::string text;
        if (safe_managed_string_to_utf8((BNM::Structures::Mono::String*)ret, text)) lua_pushlstring(L, text.data(), text.size());
        else lua_pushnil(L);
        return;
    }
    if (k == value_kind::object) {
        push_object(L, (Il2CppObject*)ret);
        return;
    }
    uintptr_t base = reinterpret_cast<uintptr_t>(ret);
    size_t size = kind_size(k);
    value_slot value;
    if (!size || size > sizeof(value.bytes) || base > UINTPTR_MAX - sizeof(Il2CppObject) ||
        !safe_copy_bytes(reinterpret_cast<const void*>(base + sizeof(Il2CppObject)), value.bytes, size)) {
        luaL_error(L, "native return value is unreadable");
        return;
    }
    push_from_memory(L, k, value.bytes);
}

static bool lua_matches_kind(lua_State* L, int idx, value_kind k, bool strict) {
    int t = lua_type(L, idx);
    if (k == value_kind::boolean) return t == LUA_TBOOLEAN;
    if (sizeof(void*) == 4 && k == value_kind::uint32 && (as_pointer(L,idx) || (!strict && t == LUA_TSTRING))) return true;
    if (kind_is_numeric(k)) return t == LUA_TNUMBER || (k == value_kind::uint64 && as_pointer(L, idx)) || (!strict && t == LUA_TSTRING && (k == value_kind::uint64 || k == value_kind::int64));
    if (kind_is_vector(k)) return t == LUA_TTABLE;
    if (k == value_kind::string) return t == LUA_TSTRING || t == LUA_TNIL;
    if (k == value_kind::object) {
        if (t == LUA_TUSERDATA || t == LUA_TNIL) return true;
        return !strict && (t == LUA_TNUMBER || t == LUA_TSTRING);
    }
    return false;
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
