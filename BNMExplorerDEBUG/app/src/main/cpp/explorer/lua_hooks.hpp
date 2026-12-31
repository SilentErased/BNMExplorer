/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./lua_hooks.hpp
            Dispatch Lua method callbacks
*/

#pragma once
#include <algorithm>
#include <array>
#include <limits>
#include <string_view>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cerrno>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <exception>
#include <mutex>
#include <string>
#include <type_traits>
#include <thread>
#include <utility>
#include <vector>
#include <dobby.h>
#include "lua_runtime.hpp"
#include "symbols.hpp"
#include "variant_callbacks.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

using namespace explorer_callbacks;

enum class lua_hook_struct_abi {
    none,
    general_purpose,
    homogeneous_float,
    homogeneous_double,
    indirect
};

struct lua_hook_field {
    std::string name, alias;
    size_t offset;
    value_kind kind;
};

struct lua_hook_param {
    unsigned direction = 0;
    size_t ref_size = 0;
    std::vector<lua_hook_field> fields;
    value_kind kind = value_kind::unsupported;
    bool in_fp = false;
    bool byref = false;
    int reg = 0;
    bool raw_struct = false;
    size_t raw_size = 0;
    int raw_fp_count = 0;
    std::vector<size_t> raw_fp_offsets;
    lua_hook_struct_abi raw_abi = lua_hook_struct_abi::none;
    std::string type_name;
};

struct lua_hook_entry {
    std::atomic<bool> active{false};
    std::atomic<unsigned> failures{0};
    std::atomic<uint64_t> skipped{0}, busy{0}, nested{0}, detached{0}, inactive{0}, timeouts{0};
    std::atomic<uint64_t> calls{0};
    std::atomic<bool> installed{false};
    std::atomic<bool> installing{false};
    bool is_static = false;
    int param_count = 0;
    int callback_ref = LUA_NOREF;
    uint64_t revision = 0;
    void* address = nullptr;
    MethodInfo* method_info = nullptr;
    std::atomic<void*> original{nullptr};
    value_kind return_kind = value_kind::unsupported;
    lua_hook_param params[lua_hook_max_params];
    lua_hook_param result_type;
    std::string label;
    std::string signature;
};

struct lua_hook_result {
    bool call_original = true;
    uint64_t word = 0;
    float f32 = 0.0f;
    double f64 = 0.0;
    float vec[4] = {0, 0, 0, 0};
};

static auto& lua_hook_entries() {
    static auto entries = std::make_unique<std::array<lua_hook_entry, lua_hook_slot_count>>();
    return *entries;
}
static std::mutex g_lua_hook_install_mutex;
static int g_lua_hook_null_marker = 0;
static int lua_hook_keep_marker = 0;
static thread_local lua_hook_entry* g_lua_hook_current = nullptr;
static thread_local const lua_hook_regs* g_lua_hook_current_regs = nullptr;
static thread_local uintptr_t g_lua_hook_current_caller = 0;
static thread_local unsigned int g_lua_hook_depth = 0;
static thread_local bool g_lua_hook_original_called = false;
static thread_local lua_hook_result g_lua_hook_original_result{};
static thread_local std::exception_ptr g_lua_hook_pending_exception;

static void lua_hook_rethrow_pending_exception() {
    std::exception_ptr pending = g_lua_hook_pending_exception;
    g_lua_hook_pending_exception = nullptr;
    if (pending) std::rethrow_exception(pending);
}

static void* lua_hook_original_pointer(lua_hook_entry& entry) noexcept {
    void* original = entry.original.load(std::memory_order_acquire);
    while (!original && entry.installing.load(std::memory_order_acquire)) {
        std::this_thread::yield();
        original = entry.original.load(std::memory_order_acquire);
    }
    return original;
}

static bool lua_hook_is_word_kind(value_kind kind) {
    switch (kind) {
        case value_kind::boolean:
        case value_kind::int8:
        case value_kind::uint8:
        case value_kind::int16:
        case value_kind::uint16:
        case value_kind::int32:
        case value_kind::uint32:
        case value_kind::int64:
        case value_kind::uint64:
        case value_kind::enumeration:
        case value_kind::string:
        case value_kind::object:
            return true;
        default:
            return false;
    }
}

static bool lua_hook_is_fp_kind(value_kind kind) {
    return kind == value_kind::float32 || kind == value_kind::float64 || kind_is_vector(kind);
}

static float lua_hook_reg_to_float(double reg) {
    float f;
    memcpy(&f, &reg, sizeof(f));
    return f;
}

static double lua_hook_float_to_reg(float f) {
    double reg = 0.0;
    memcpy(&reg, &f, sizeof(f));
    return reg;
}

static void lua_hook_push_word(lua_State* L, value_kind kind, uint64_t raw) {
    if (kind == value_kind::object) {
        push_object(L, (Il2CppObject*)(uintptr_t)raw);
        return;
    }
    if (kind == value_kind::string) {
        auto* value = (BNM::Structures::Mono::String*)(uintptr_t)raw;
        std::string text;
        if (safe_managed_string_to_utf8(value, text)) lua_pushlstring(L, text.data(), text.size());
        else lua_pushnil(L);
        return;
    }
    push_from_memory(L, kind, &raw);
}

static bool lua_hook_validate_struct_layout(const Il2CppType* type, int depth, bool plain = false) {
    if (!type || depth > 8 || !bnm_type_is_value_type(type)) return false;
    Class value_class(type);
    Il2CppClass* class_info = value_class.IsValid() ? value_class.GetClass() : nullptr;
    size_t struct_size = struct_data_size(type);
    if (!class_metadata_readable(class_info) || struct_size == 0) return false;
    uint32_t covered = 0;
    if (plain && struct_size > 16) return false;
    for (auto& field_ref : value_class.GetFields(false)) {
        FieldInfo* field = field_ref.GetInfo();
        if (!field_metadata_readable(field) || !field->type) return false;
        if ((field->type->attrs & 0x10u) != 0) continue;
        if (field->offset < static_cast<int32_t>(sizeof(Il2CppObject))) return false;
        if (plain && (field->type->type == IL2CPP_TYPE_PTR || field->type->type == IL2CPP_TYPE_FNPTR ||
                      field->type->type == IL2CPP_TYPE_I || field->type->type == IL2CPP_TYPE_U)) return false;
        size_t field_offset = static_cast<size_t>(field->offset) - sizeof(Il2CppObject);
        size_t field_size = field_storage_size(field, kind_from_type(field->type));
        if (field_size == 0 || field_offset > struct_size || field_size > struct_size - field_offset) return false;
        if (plain) {
            uint32_t mask = ((1u << field_size) - 1) << field_offset;
            if (mask & covered) return false;
            covered |= mask;
        }
        const auto kind = kind_from_type(field->type);
        if (kind == value_kind::object || kind == value_kind::string || arg_shape_of(field->type) == arg_shape::byref) return false;
        if ((kind == value_kind::unknown || kind == value_kind::unsupported) && !lua_hook_validate_struct_layout(field->type, depth + 1, plain)) return false;
    }
    return !plain || covered == ((1u << struct_size) - 1);
}

static bool lua_hook_collect_hfa(const Il2CppType* type, int depth, size_t base_offset, value_kind& base_kind, std::vector<size_t>& member_offsets) {
    if (!type || depth > 8 || type->byref) return false;
    value_kind kind = kind_from_type(type);
    if (kind == value_kind::float32 || kind == value_kind::float64) {
        if (base_kind != value_kind::unknown && base_kind != kind) return false;
        base_kind = kind;
        member_offsets.push_back(base_offset);
        return member_offsets.size() <= 4;
    }
    if (kind_is_vector(kind)) {
        if (base_kind != value_kind::unknown && base_kind != value_kind::float32) return false;
        base_kind = value_kind::float32;
        for (int i = 0; i < kind_components(kind); ++i) member_offsets.push_back(base_offset + i * sizeof(float));
        return member_offsets.size() <= 4;
    }
    if ((kind != value_kind::unknown && kind != value_kind::unsupported) || !bnm_type_is_value_type(type)) return false;
    Class value_class(type);
    if (!value_class.IsValid()) return false;
    auto fields = value_class.GetFields(false);
    if (fields.empty()) return false;
    for (auto& field_ref : fields) {
        FieldInfo* field = field_ref.GetInfo();
        if (!field_metadata_readable(field) || !field->type) return false;
        if ((field->type->attrs & 0x10u) != 0) continue;
        if (field->offset < static_cast<int32_t>(sizeof(Il2CppObject))) return false;
        size_t field_offset = static_cast<size_t>(field->offset) - sizeof(Il2CppObject);
        if (field_offset > max_value_slot_bytes || base_offset > max_value_slot_bytes - field_offset) return false;
        if (!lua_hook_collect_hfa(field->type, depth + 1, base_offset + field_offset, base_kind, member_offsets)) return false;
    }
    return !member_offsets.empty();
}

static bool lua_hook_struct_classify(const Il2CppType* type, size_t& raw_size, lua_hook_struct_abi& raw_abi, int& fp_count, std::vector<size_t>& fp_offsets, bool plain = false) {
    raw_size = struct_data_size(type);
    raw_abi = lua_hook_struct_abi::none;
    fp_count = 0;
    fp_offsets.clear();
    if (raw_size == 0 || raw_size > max_value_slot_bytes || !lua_hook_validate_struct_layout(type, 0, plain)) return false;
    value_kind base_kind = value_kind::unknown;
    std::vector<size_t> member_offsets;
    if (lua_hook_collect_hfa(type, 0, 0, base_kind, member_offsets)) {
        std::sort(member_offsets.begin(), member_offsets.end());
        size_t member_size = kind_size(base_kind);
        size_t previous_end = 0;
        for (size_t i = 0; i < member_offsets.size(); ++i) {
            size_t offset = member_offsets[i];
            if (offset > raw_size || member_size > raw_size - offset || (i != 0 && offset < previous_end)) return false;
            previous_end = offset + member_size;
        }
        if (member_offsets.size() * member_size != raw_size) return false;
        raw_abi = base_kind == value_kind::float32 ? lua_hook_struct_abi::homogeneous_float : lua_hook_struct_abi::homogeneous_double;
        fp_count = static_cast<int>(member_offsets.size());
        fp_offsets = std::move(member_offsets);
        return true;
    }
    raw_abi = raw_size > 16 ? lua_hook_struct_abi::indirect : lua_hook_struct_abi::general_purpose;
    return true;
}

static value_kind lua_hook_return_storage(const Il2CppType* type, lua_hook_param& result) {
    if (arg_shape_of(type) != arg_shape::inplace ||
        !lua_hook_struct_classify(type, result.raw_size, result.raw_abi, result.raw_fp_count, result.raw_fp_offsets, true))
        return value_kind::unsupported;
    result.type_name = type_full_name(type);
    if (result.type_name.empty()) return value_kind::unsupported;
    result.raw_struct = true;
    if (result.raw_abi == lua_hook_struct_abi::general_purpose && result.raw_size <= sizeof(uint64_t)) return value_kind::uint64;
    if (result.raw_abi == lua_hook_struct_abi::homogeneous_double && result.raw_fp_count == 1) return value_kind::float64;
    if (result.raw_abi == lua_hook_struct_abi::homogeneous_float) {
        switch (result.raw_fp_count) {
            case 1: return value_kind::float32;
            case 2: return value_kind::vec2;
            case 3: return value_kind::vec3;
            case 4: return value_kind::vec4;
        }
    }
    return value_kind::unsupported;
}

static void* lua_hook_return_data(lua_hook_result& result, value_kind storage) {
    if (storage == value_kind::float32) return &result.f32;
    if (storage == value_kind::float64) return &result.f64;
    if (kind_is_vector(storage)) return result.vec;
    return &result.word;
}

static void lua_hook_push_bytes(lua_State* L, const lua_hook_param& param, const void* data) {
    lua_createtable(L, 0, 3);
    lua_pushlstring(L, param.type_name.data(), param.type_name.size());
    lua_setfield(L, -2, "type");
    lua_pushinteger(L, static_cast<lua_Integer>(param.raw_size));
    lua_setfield(L, -2, "size");
    lua_pushlstring(L, reinterpret_cast<const char*>(data), param.raw_size);
    lua_setfield(L, -2, "data");
}

static const char* lua_hook_check_bytes(lua_State* L, int index, const lua_hook_param& param) {
    luaL_checktype(L, index, LUA_TTABLE);
    index = absolute_index(L, index);
    lua_pushliteral(L, "type");
    lua_rawget(L, index);
    size_t length = 0;
    const char* name = lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &length) : nullptr;
    if (!name || std::string_view(name, length) != param.type_name)
        luaL_error(L, "expected a %s value table", param.type_name.c_str());
    lua_pop(L, 1);
    lua_pushliteral(L, "size");
    lua_rawget(L, index);
    if (lua_type(L, -1) != LUA_TNUMBER || lua_tonumber(L, -1) != param.raw_size)
        luaL_error(L, "expected a %s value of size %d", param.type_name.c_str(), (int)param.raw_size);
    lua_pop(L, 1);
    lua_pushliteral(L, "data");
    lua_rawget(L, index);
    const char* data = lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &length) : nullptr;
    if (!data || length != param.raw_size)
        luaL_error(L, "expected %d bytes for %s", (int)param.raw_size, param.type_name.c_str());
    lua_pop(L, 1);
    return data;
}

static void lua_hook_push_raw_struct(lua_State* L, const lua_hook_param& param, const lua_hook_regs& regs) {
    std::array<uint8_t, max_value_slot_bytes> raw;
    if (!param.raw_size || param.raw_size > raw.size()) {
        luaL_error(L, "invalid hook struct size");
        return;
    }
    std::fill_n(raw.data(), param.raw_size, 0);
    if (param.raw_abi == lua_hook_struct_abi::indirect) {
        uintptr_t source = static_cast<uintptr_t>(regs.x[param.reg]);
        if (!safe_copy_bytes(reinterpret_cast<const void*>(source), raw.data(), param.raw_size)) {
            lua_pushnil(L);
            return;
        }
    } else if (param.raw_abi == lua_hook_struct_abi::homogeneous_float || param.raw_abi == lua_hook_struct_abi::homogeneous_double) {
        size_t member_size = param.raw_abi == lua_hook_struct_abi::homogeneous_float ? sizeof(float) : sizeof(double);
        for (int i = 0; i < param.raw_fp_count; ++i) {
            size_t offset = param.raw_fp_offsets[static_cast<size_t>(i)];
            if (offset > param.raw_size || member_size > param.raw_size - offset) {
                lua_pushnil(L);
                return;
            }
            memcpy(raw.data() + offset, &regs.d[param.reg + i], member_size);
        }
    } else {
        size_t copied = 0;
        int register_count = static_cast<int>((param.raw_size + sizeof(uint64_t) - 1) / sizeof(uint64_t));
        for (int i = 0; i < register_count; ++i) {
            size_t count = std::min(sizeof(uint64_t), param.raw_size - copied);
            memcpy(raw.data() + copied, &regs.x[param.reg + i], count);
            copied += count;
        }
    }
    lua_hook_push_bytes(L, param, raw.data());
}

static void lua_hook_push_param(lua_State* L, const lua_hook_param& p, const lua_hook_regs& r) {
    if (p.raw_struct) {
        lua_hook_push_raw_struct(L, p, r);
        return;
    }
    if (p.byref) {
        char address_text[32];
        snprintf(address_text, sizeof(address_text), "0x%llX", static_cast<unsigned long long>(r.x[p.reg]));
        lua_pushstring(L, address_text);
        return;
    }
    if (!p.in_fp) {
        lua_hook_push_word(L, p.kind, r.x[p.reg]);
        return;
    }
    if (p.kind == value_kind::float32) {
        lua_pushnumber(L, lua_hook_reg_to_float(r.d[p.reg]));
    } else if (p.kind == value_kind::float64) {
        lua_pushnumber(L, r.d[p.reg]);
    } else {
        int n = kind_components(p.kind);
        float c[4] = {0, 0, 0, 0};
        for (int i = 0; i < n; ++i) c[i] = lua_hook_reg_to_float(r.d[p.reg + i]);
        push_vec(L, c, n, p.kind == value_kind::color);
    }
}

static bool lua_hook_is_null_marker(lua_State* L, int index) {
    return lua_islightuserdata(L, index) && lua_touserdata(L, index) == &g_lua_hook_null_marker;
}

static bool lua_hook_parse_u64_string(const char* text, bool signed_value, uint64_t& value) {
    if (!text || !*text) return false;
    errno = 0;
    char* end = nullptr;
    bool hexadecimal = text[0] == '0' && (text[1] == 'x' || text[1] == 'X');
    if (hexadecimal) {
        unsigned long long parsed = strtoull(text, &end, 16);
        if (errno == ERANGE || end == text || !end || *end != '\0') return false;
        value = static_cast<uint64_t>(parsed);
        return true;
    }
    if (signed_value) {
        long long parsed = strtoll(text, &end, 10);
        if (errno == ERANGE || end == text || !end || *end != '\0') return false;
        value = static_cast<uint64_t>(static_cast<int64_t>(parsed));
        return true;
    }
    if (*text == '-') return false;
    unsigned long long parsed = strtoull(text, &end, 10);
    if (errno == ERANGE || end == text || !end || *end != '\0') return false;
    value = static_cast<uint64_t>(parsed);
    return true;
}

static uint64_t lua_hook_read_word(lua_State* L, int index, value_kind kind) {
    switch (kind) {
        case value_kind::boolean:
            return lua_toboolean(L, index) ? 1ULL : 0ULL;
        case value_kind::int8:
            return (uint64_t)(int64_t)(int8_t)lua_tointeger(L, index);
        case value_kind::uint8:
            return (uint64_t)(uint8_t)lua_tointeger(L, index);
        case value_kind::int16:
            return (uint64_t)(int64_t)(int16_t)lua_tointeger(L, index);
        case value_kind::uint16:
            return (uint64_t)(uint16_t)lua_tointeger(L, index);
        case value_kind::int32:
        case value_kind::enumeration:
            return (uint64_t)(int64_t)(int32_t)lua_tointeger(L, index);
        case value_kind::uint32:
            return (uint64_t)(uint32_t)lua_tointeger(L, index);
        case value_kind::int64:
            if (lua_type(L, index) == LUA_TSTRING) {
                uint64_t value = 0;
                if (!lua_hook_parse_u64_string(lua_tostring(L, index), true, value))
                    return static_cast<uint64_t>(luaL_error(L, "expected a valid signed 64-bit decimal or hexadecimal string"));
                return value;
            } else {
                double number = lua_tonumber(L, index);
                if (!std::isfinite(number) || number < -9223372036854775808.0 || number >= 9223372036854775808.0)
                    return static_cast<uint64_t>(luaL_error(L, "signed 64-bit number is out of range; use a string for exact values"));
                return static_cast<uint64_t>(static_cast<int64_t>(number));
            }
        case value_kind::uint64:
            if (lua_type(L, index) == LUA_TSTRING) {
                uint64_t value = 0;
                if (!lua_hook_parse_u64_string(lua_tostring(L, index), false, value))
                    return static_cast<uint64_t>(luaL_error(L, "expected a valid unsigned 64-bit decimal or hexadecimal string"));
                return value;
            } else {
                double number = lua_tonumber(L, index);
                if (!std::isfinite(number) || number < 0.0 || number >= 18446744073709551616.0)
                    return static_cast<uint64_t>(luaL_error(L, "unsigned 64-bit number is out of range; use a string for exact values"));
                return static_cast<uint64_t>(number);
            }
        case value_kind::string:
            if (lua_hook_is_null_marker(L, index) || lua_isnil(L, index)) return 0;
            if (lua_type(L, index) == LUA_TSTRING) return (uint64_t)(uintptr_t)CreateMonoString(lua_tostring(L, index));
            if (lua_type(L, index) == LUA_TTABLE) {
                lua_getfield(L, index, "addr");
                uint64_t saddr = (lua_isnumber(L, -1) || lua_type(L, -1) == LUA_TSTRING) ? static_cast<uint64_t>(lua_check_address(L, -1)) : 0;
                lua_pop(L, 1);
                return saddr;
            }
            return 0;
        case value_kind::object: {
            if (lua_hook_is_null_marker(L, index) || lua_isnil(L, index)) return 0;
            if (auto* ref = (lua_ref*)test_udata(L, index, mt_ref)) return (uint64_t)ref->inst;
            if (lua_islightuserdata(L, index)) return (uint64_t)(uintptr_t)lua_touserdata(L, index);
            if (lua_isnumber(L, index)) return static_cast<uint64_t>(lua_check_address(L, index));
            if (lua_type(L, index) == LUA_TSTRING) return (uint64_t)(uintptr_t)CreateMonoString(lua_tostring(L, index));
            if (lua_type(L, index) == LUA_TTABLE) {
                lua_getfield(L, index, "addr");
                uint64_t taddr = (lua_isnumber(L, -1) || lua_type(L, -1) == LUA_TSTRING) ? static_cast<uint64_t>(lua_check_address(L, -1)) : 0;
                lua_pop(L, 1);
                return taddr;
            }
            return 0;
        }
        default:
            return 0;
    }
}

struct lua_hook_ref_edit {
    uintptr_t target;
    size_t size;
    alignas(16) uint8_t previous[16], value[16];
};

struct lua_hook_ref_edits {
    lua_hook_ref_edit items[16];
    int count = 0;
    bool in_phase = false;
    bool read_only = false;
    bool redirected = false;
    bool used = false;
    uint64_t revision = 0;
};

static thread_local lua_hook_ref_edits* lua_hook_changes = nullptr;

static bool lua_hook_apply_refs(lua_hook_ref_edits& edits) {
    for (int i = 0; i < edits.count; ++i) {
        auto& item = edits.items[i];
        if (!safe_copy_bytes(reinterpret_cast<const void*>(item.target), item.previous, item.size)) return false;
    }
    for (int i = 0; i < edits.count; ++i) {
        auto& item = edits.items[i];
        if (safe_write_bytes(reinterpret_cast<void*>(item.target), item.value, item.size)) continue;
        for (int j = i; j >= 0; --j) {
            auto& undo = edits.items[j];
            safe_write_bytes(reinterpret_cast<void*>(undo.target), undo.previous, undo.size);
        }
        edits.count = 0;
        return false;
    }
    edits.count = 0;
    return true;
}

static void lua_hook_vector(lua_State* L, int index, value_kind kind, float* out) {
    if (!lua_istable(L, index)) luaL_error(L, "expected a vector table");
    index = absolute_index(L, index);
    const int count = kind_components(kind);
    lua_getfield(L, index, "r");
    const bool color = !lua_isnil(L, -1);
    lua_pop(L, 1);
    lua_getfield(L, index, "x");
    const bool named = color || !lua_isnil(L, -1);
    lua_pop(L, 1);
    const auto keys = color ? vec_keys_rgba : vec_keys_xyzw;
    for (int i = 0; i < 4; ++i) {
        if (named) lua_getfield(L, index, keys[i]);
        else lua_rawgeti(L, index, i + 1);
        if (i < count) {
            if (kind == value_kind::color && i == 3 && lua_isnil(L, -1)) out[i] = 1.0f;
            else {
                const double number = luaL_checknumber(L, -1);
                if (!std::isfinite(number) || std::abs(number) > std::numeric_limits<float>::max())
                    luaL_error(L, "vector component %d is outside the finite float range", i + 1);
                out[i] = (float)number;
            }
        } else if (!lua_isnil(L, -1)) luaL_error(L, "expected %d vector components", count);
        lua_pop(L, 1);
    }
}

static void lua_hook_encode_ref(lua_State* L, int index, value_kind kind, uint8_t* data) {
    if (kind_is_vector(kind)) {
        float v[4]{};
        lua_hook_vector(L, index, kind, v);
        memcpy(data, v, kind_size(kind));
        return;
    }
    if (kind == value_kind::boolean) {
        luaL_checktype(L, index, LUA_TBOOLEAN);
        data[0] = lua_toboolean(L, index) != 0;
        return;
    }
    const size_t size = kind_size(kind);
    if (size == 8 && (kind == value_kind::int64 || kind == value_kind::uint64) && lua_type(L, index) == LUA_TSTRING) {
        size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        if (length != strlen(text) || !length || (text[0] != '-' && (text[0] < '0' || text[0] > '9')))
            luaL_error(L, "expected an exact integer string");
        auto bits = lua_hook_read_word(L, index, kind);
        memcpy(data, &bits, size);
        return;
    }
    luaL_checktype(L, index, LUA_TNUMBER);
    double n = lua_tonumber(L, index);
    if (!std::isfinite(n)) luaL_error(L, "expected a finite number");
    if (kind == value_kind::float32) {
        if (std::abs(n) > std::numeric_limits<float>::max()) luaL_error(L, "float out of range");
        float value = (float)n;
        memcpy(data, &value, size);
    } else if (kind == value_kind::float64) memcpy(data, &n, size);
    else {
        const bool sign = kind == value_kind::int8 || kind == value_kind::int16 || kind == value_kind::int32 || kind == value_kind::int64;
        double limit = std::ldexp(1.0, int(size * 8) - int(sign));
        if (n != std::trunc(n) || n < (sign ? -limit : 0) || n >= limit || std::abs(n) > 9007199254740991.0)
            luaL_error(L, "integer out of range or imprecise, use a string for large 64-bit values");
        uint64_t bits = sign ? (uint64_t)(int64_t)n : (uint64_t)n;
        memcpy(data, &bits, size);
    }
}

static const lua_hook_field& lua_hook_lookup_field(lua_State* L, const lua_hook_param& p, int key_index, int index) {
    size_t length = 0;
    const char* name = luaL_checklstring(L, key_index, &length);
    const std::string_view key(name, length);
    const lua_hook_field* match = nullptr;
    for (const auto& f : p.fields) {
        if (key != f.name && (f.alias.empty() || key != f.alias)) continue;
        if (match) luaL_error(L, "ambiguous field on parameter %d", index);
        match = &f;
    }
    if (!match) luaL_error(L, "unknown or unsupported field '%s' on parameter %d", name, index);
    return *match;
}

static int lua_hook_ref_access(lua_State* L, bool write) {
    if (!g_lua_hook_current || !g_lua_hook_current_regs || !lua_hook_changes)
        return luaL_error(L, "reference access requires an active hook callback");
    if (!mt_on_main_thread()) return luaL_error(L, "typed reference access requires the Unity main thread");
    auto& edits = *lua_hook_changes;
    if (write && edits.read_only) return luaL_error(L, "finalizer is read-only");
    if (edits.revision != g_lua_hook_current->revision) return luaL_error(L, "hook registration changed during the call");
    if (edits.redirected) return luaL_error(L, "reference access after forwarding a different address is unsupported");
    const double requested = luaL_checknumber(L, 1);
    if (!(requested >= 1 && requested <= g_lua_hook_current->param_count) || requested != std::floor(requested))
        return luaL_error(L, "expected a one-based parameter number, excluding self");
    const int index = (int)requested;
    const auto& p = g_lua_hook_current->params[index - 1];
    if (!p.byref) return luaL_error(L, "parameter %d is not passed by reference", index);
    if (write && p.direction == 1) return luaL_error(L, "parameter %d is read-only", index);
    if (!p.ref_size) return luaL_error(L, "parameter %d (%s) has no supported reference layout", index, p.type_name.c_str());
    const int args = lua_gettop(L);
    const bool field = args == 2 + int(write);
    if (!field && args != 1 + int(write)) return luaL_error(L, "expected an index, optional field name and a value for writes");
    value_kind kind = p.kind;
    size_t offset = 0;
    if (field) {
        const auto* match = &lua_hook_lookup_field(L, p, 2, index);
        kind = match->kind;
        offset = match->offset;
    } else if (!p.fields.empty()) return luaL_error(L, "parameter %d requires a field name", index);
    const size_t size = kind_size(kind);
    const auto base = (uintptr_t)g_lua_hook_current_regs->x[p.reg];
    if (!base || base > UINTPTR_MAX - p.ref_size || !size || size > 16 || offset + size > p.ref_size)
        return luaL_error(L, "invalid reference for parameter %d", index);
    const auto target = base + offset;
    alignas(16) uint8_t data[16]{};
    if (write) lua_hook_encode_ref(L, args, kind, data);
    edits.used = true;
    for (int i = 0; i < edits.count; ++i) {
        auto& item = edits.items[i];
        if (target + size <= item.target || item.target + item.size <= target) continue;
        if (target != item.target || size != item.size) return luaL_error(L, "overlapping reference edits");
        if (write) memcpy(item.value, data, size);
        else push_from_memory(L, kind, item.value);
        return write ? 0 : 1;
    }
    if (p.direction == 2 && !g_lua_hook_original_called && (!write || field))
        return luaL_error(L, "out parameter %d requires a complete assignment or hook_original first", index);
    if (write) {
        if (edits.count >= 16) return luaL_error(L, "at most 16 pending reference edits per call");
        auto& item = edits.items[edits.count++];
        item.target = target;
        item.size = size;
        memcpy(item.value, data, size);
        return 0;
    }
    if (!safe_copy_bytes(reinterpret_cast<const void*>(target), data, size)) return luaL_error(L, "cannot read parameter %d", index);
    push_from_memory(L, kind, data);
    return 1;
}

static int l_hook_get_ref(lua_State* L) { return lua_hook_ref_access(L, false); }
static int l_hook_set_ref(lua_State* L) { return lua_hook_ref_access(L, true); }

static bool lua_hook_is_original_token(lua_State* L, int index) {
    if (lua_type(L, index) != LUA_TSTRING) return false;
    const char* value = lua_tostring(L, index);
    return value && strcmp(value, "original") == 0;
}

static void hook_failure(lua_hook_entry& entry) noexcept {
    if (entry.failures.fetch_add(1) + 1 >= 3 && entry.active.exchange(false)) {
        try { rt_append_output("[Hook] Disabled " + entry.label + " after three consecutive failures or overruns"); } catch (...) {}
    }
}

static int lua_hook_thunk_ref = LUA_NOREF;
static thread_local lua_hook_result* lua_hook_output = nullptr;

static int lua_hook_check_outputs(lua_State* L) {
    if (!lua_hook_changes) return luaL_error(L, "expected a hook callback");
    const auto& entry = *g_lua_hook_current;
    const auto& regs = *g_lua_hook_current_regs;
    for (int i = 0; i < entry.param_count; ++i) {
        const auto& p = entry.params[i];
        if (!p.byref || p.direction != 2) continue;
        bool assigned = false;
        for (int j = 0; j < lua_hook_changes->count; ++j) {
            const auto& edit = lua_hook_changes->items[j];
            if (edit.target == regs.x[p.reg] && edit.size == p.ref_size) assigned = true;
        }
        if (!assigned) return luaL_error(L, "replacement must assign out parameter %d or call hook_original", i + 1);
    }
    return 0;
}

static int lua_hook_invoke(lua_State* L) {
    auto& entry = *g_lua_hook_current;
    auto& regs = *g_lua_hook_current_regs;
    auto& result = *lua_hook_output;
    lua_rawgeti(L, LUA_REGISTRYINDEX, entry.callback_ref);
    int pushed = 0;
    if (!entry.is_static) {
        push_object(L, (Il2CppObject*)(uintptr_t)regs.x[0]);
        ++pushed;
    }
    if (!lua_checkstack(L,entry.param_count+8)) return luaL_error(L,"hook callback stack full");
    for (int i = 0; i < entry.param_count; ++i) lua_hook_push_param(L, entry.params[i], regs);
    pushed += entry.param_count;
    lua_call(L,pushed,1);
    int value_index = lua_gettop(L);
    if (entry.return_kind == value_kind::nothing) {
        result.call_original = lua_isnil(L, value_index) || (lua_isboolean(L, value_index) && lua_toboolean(L, value_index)) || lua_hook_is_original_token(L, value_index);
    } else if (lua_isnil(L, value_index) || lua_hook_is_original_token(L, value_index)) {
        result.call_original = true;
    } else if (entry.result_type.raw_struct) {
        result.call_original = false;
        auto* data = lua_hook_check_bytes(L, value_index, entry.result_type);
        memcpy(lua_hook_return_data(result, entry.return_kind), data, entry.result_type.raw_size);
    } else if (kind_is_vector(entry.return_kind)) {
        result.call_original = false;
        lua_hook_vector(L, value_index, entry.return_kind, result.vec);
    } else {
        result.call_original = false;
        if (entry.return_kind == value_kind::float32) result.f32 = (float)luaL_checknumber(L, value_index);
        else if (entry.return_kind == value_kind::float64) result.f64 = (double)luaL_checknumber(L, value_index);
        else result.word = lua_hook_read_word(L, value_index, entry.return_kind);
    }
    if (lua_hook_changes->used && !result.call_original && !g_lua_hook_original_called) return lua_hook_check_outputs(L);
    return 0;
}

static lua_hook_result lua_hook_dispatch(int slot, const lua_hook_regs& regs, uintptr_t caller) {
    lua_hook_result result{};
    lua_hook_entry& entry = lua_hook_entries()[slot];
    try {
        if (!entry.installed.load(std::memory_order_acquire) || !entry.active.load(std::memory_order_acquire)) return result;
        if (g_lua_hook_depth != 0) { ++entry.nested; ++entry.skipped; return result; }
        std::unique_lock<std::recursive_mutex> lock(g_rt.mtx, std::try_to_lock);
        if (!lock.owns_lock()) { ++entry.busy; ++entry.skipped; return result; }
        if (!entry.active.load(std::memory_order_acquire)) { ++entry.inactive; ++entry.skipped; return result; }
        lua_State* L = g_rt.state;
        if (!L || entry.callback_ref == LUA_NOREF) { ++entry.inactive; ++entry.skipped; return result; }
        il2cpp_thread_scope thread_scope;
        if (!BNM::CurrentIl2CppThread()) { ++entry.detached; ++entry.skipped; return result; }
        int required_stack = 1 + (entry.is_static ? 0 : 1) + entry.param_count;
        if (!lua_checkstack(L, required_stack + 8)) { hook_failure(entry); return result; }
        entry.calls.fetch_add(1, std::memory_order_relaxed);
        int base = lua_gettop(L);
        double previous_deadline = g_rt.deadline;
        lua_hook_entry* previous_entry = g_lua_hook_current;
        const lua_hook_regs* previous_regs = g_lua_hook_current_regs;
        uintptr_t previous_caller = g_lua_hook_current_caller;
        bool previous_original_called = g_lua_hook_original_called;
        lua_hook_result previous_original_result = g_lua_hook_original_result;
        std::exception_ptr previous_pending_exception = g_lua_hook_pending_exception;
        g_lua_hook_pending_exception = nullptr;
        g_lua_hook_current = &entry;
        g_lua_hook_current_regs = &regs;
        g_lua_hook_current_caller = caller;
        g_lua_hook_original_called = false;
        g_lua_hook_original_result = lua_hook_result{};
        ++g_lua_hook_depth;
        try {
            rt_push_error_handler(L);
            lua_rawgeti(L,LUA_REGISTRYINDEX,lua_hook_thunk_ref);
            lua_hook_ref_edits edits;
            edits.revision = entry.revision;
            lua_hook_changes = &edits;
            lua_hook_output = &result;
            double deadline = rt_now() + 0.008;
            g_rt.deadline = previous_deadline > 0 ? std::min(previous_deadline, deadline) : deadline;
            int status = rt_pcall(L, 0, 0, base + 1);
            lua_hook_output = nullptr;
            lua_hook_changes = nullptr;
            const bool late = rt_now() > g_rt.deadline;
            if (late) ++entry.timeouts;
            if (entry.revision != edits.revision || !entry.active.load() || g_rt.stop_requested.load()) result = {};
            else if (status != 0 || late) { result = {}; hook_failure(entry); }
            else if (edits.count && !lua_hook_apply_refs(edits)) {
                result = {};
                hook_failure(entry);
                rt_append_output("[Hook] Reference write failed for " + entry.label);
            } else entry.failures.store(0);
            if (status != 0) {
                const char* error = lua_tostring(L, -1);
                try { rt_append_output("[Hook " + std::to_string(slot + 1) + " " + entry.label + "] " + (error ? error : "Lua callback failed")); } catch (...) {}
            }
            if (g_lua_hook_original_called && result.call_original) {
                result = g_lua_hook_original_result;
                result.call_original = false;
            }
            g_rt.deadline = previous_deadline;
            g_lua_hook_current = previous_entry;
            g_lua_hook_current_regs = previous_regs;
            g_lua_hook_current_caller = previous_caller;
            g_lua_hook_original_called = previous_original_called;
            g_lua_hook_original_result = previous_original_result;
            g_lua_hook_pending_exception = previous_pending_exception;
            --g_lua_hook_depth;
            lua_settop(L, base);
        } catch (...) {
            lua_hook_output = nullptr;
            lua_hook_changes = nullptr;
            hook_failure(entry);
            g_lua_hook_pending_exception = previous_pending_exception;
            if (g_lua_hook_original_called) {
                result = g_lua_hook_original_result;
                result.call_original = false;
            } else result.call_original = true;
            g_rt.deadline = previous_deadline;
            g_lua_hook_current = previous_entry;
            g_lua_hook_current_regs = previous_regs;
            g_lua_hook_current_caller = previous_caller;
            g_lua_hook_original_called = previous_original_called;
            g_lua_hook_original_result = previous_original_result;
            if (g_lua_hook_depth) --g_lua_hook_depth;
            try { lua_settop(L, base); } catch (...) {}
        }
    } catch (const std::exception& e) {
        try { rt_append_output(std::string("HookDispatchException: ") + e.what()); } catch (...) {}
    } catch (...) {
        try { rt_append_output("HookDispatchException: unknown native exception"); } catch (...) {}
    }
    return result;
}

template<typename R>
static R lua_hook_call_original(void* original, const lua_hook_regs& r) {
    using fn_t = R (*)(LUA_HOOK_PARAMS);
    auto fn = (fn_t)original;
    if constexpr (std::is_void_v<R>) {
        if (fn) fn(LUA_HOOK_UNPACK(r));
    } else {
        return fn ? fn(LUA_HOOK_UNPACK(r)) : R{};
    }
}

static uint64_t dispatch_word(int slot, const lua_hook_regs& regs, uintptr_t caller) {
    lua_hook_entry& entry = lua_hook_entries()[slot];
    void* original = lua_hook_original_pointer(entry);
    if (!original) return 0;
    lua_hook_result result = lua_hook_dispatch(slot, regs, caller);
    lua_hook_rethrow_pending_exception();
    if (!result.call_original) return result.word;
    if (entry.return_kind == value_kind::nothing) {
        lua_hook_call_original<void>(original, regs);
        return 0;
    }
    return lua_hook_call_original<uint64_t>(original, regs);
}

static float dispatch_float(int slot, const lua_hook_regs& regs, uintptr_t caller) {
    lua_hook_entry& entry = lua_hook_entries()[slot];
    void* original = lua_hook_original_pointer(entry);
    if (!original) return 0.0f;
    lua_hook_result result = lua_hook_dispatch(slot, regs, caller);
    lua_hook_rethrow_pending_exception();
    return result.call_original ? lua_hook_call_original<float>(original, regs) : result.f32;
}

static double dispatch_double(int slot, const lua_hook_regs& regs, uintptr_t caller) {
    lua_hook_entry& entry = lua_hook_entries()[slot];
    void* original = lua_hook_original_pointer(entry);
    if (!original) return 0.0;
    lua_hook_result result = lua_hook_dispatch(slot, regs, caller);
    lua_hook_rethrow_pending_exception();
    return result.call_original ? lua_hook_call_original<double>(original, regs) : result.f64;
}

static lua_hook_vec_ret dispatch_vec(int slot, const lua_hook_regs& regs, uintptr_t caller) {
    lua_hook_entry& entry = lua_hook_entries()[slot];
    lua_hook_vec_ret out{};
    void* original = lua_hook_original_pointer(entry);
    if (!original) return out;
    lua_hook_result result = lua_hook_dispatch(slot, regs, caller);
    lua_hook_rethrow_pending_exception();
    if (result.call_original) return lua_hook_call_original<lua_hook_vec_ret>(original, regs);
    for (int i = 0; i < 4; ++i) out.v[i] = result.vec[i];
    return out;
}

static std::vector<std::string> lua_hook_split_signature(lua_State* L, int index) {
    size_t size = 0;
    const char* text = lua_tolstring(L, index, &size);
    if (size > 8192 || strlen(text) != size) luaL_error(L, "hook_method: invalid signature length");
    std::string_view input(text, size);
    auto trim = [](std::string_view v) {
        const auto first = v.find_first_not_of(" \t\r\n");
        if (first == v.npos) return std::string_view{};
        return v.substr(first, v.find_last_not_of(" \t\r\n") - first + 1);
    };
    input = trim(input);
    if (input.starts_with('(') && input.ends_with(')')) input = trim(input.substr(1, input.size() - 2));
    std::vector<std::string> parts;
    if (input.empty()) return parts;
    size_t start = 0;
    int depth = 0;
    char stack[32];
    for (size_t i = 0; i <= input.size(); ++i) {
        const char c = i == input.size() ? ',' : input[i];
        if (c == '<' || c == '[') {
            if (depth == 32) luaL_error(L, "hook_method: signature nesting exceeds 32");
            stack[depth++] = c == '<' ? '>' : ']';
        } else if (c == '>' || c == ']') {
            if (!depth || stack[--depth] != c) luaL_error(L, "hook_method: mismatched signature brackets");
        } else if (c == '(' || c == ')') luaL_error(L, "hook_method: pass only the parameter types");
        if (c != ',' || depth) continue;
        auto token = trim(input.substr(start, i - start));
        start = i + 1;
        auto prefix = token.substr(0, token.find_first_of(" \t\r\n"));
        bool byref = prefix == "ref" || prefix == "out" || prefix == "in";
        if (byref) token = trim(token.substr(prefix.size()));
        std::string type;
        for (auto ch : token) if (ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n') type += ch;
        if (type.empty() || (type.find('&') != type.npos && (byref || type.size() == 1 || type.find('&') != type.size() - 1)))
            luaL_error(L, "hook_method: invalid parameter %d", (int)parts.size() + 1);
        if (byref) type = std::string(prefix) + " " + type + "&";
        parts.push_back(std::move(type));
    }
    if (depth) luaL_error(L, "hook_method: unclosed signature bracket");
    return parts;
}

static const Il2CppType* lua_hook_element_type(const Il2CppType* type) {
    if (!type || !is_readable_bytes(type, sizeof(Il2CppType))) return nullptr;
    if (type->type != IL2CPP_TYPE_BYREF) return type;
    auto* element = type->data.type;
    return element && is_readable_bytes(element, sizeof(Il2CppType)) && element->type != IL2CPP_TYPE_BYREF ? element : nullptr;
}

static const char* lua_hook_direction(const Il2CppType* type) {
    if (arg_shape_of(type) != arg_shape::byref) return "value";
    switch (type->attrs & 3u) {
        case 1: return "in";
        case 2: return "out";
        default: return "ref";
    }
}

static std::string lua_hook_param_type(const MethodInfo* mi, int index) {
    auto* type = bnm_method_parameter_type(mi, static_cast<uint32_t>(index));
    auto* element = lua_hook_element_type(type);
    if (!element) return "?";
    auto name = type_full_name(element);
    if (arg_shape_of(type) == arg_shape::byref && !name.ends_with("&")) name += "&";
    return name;
}

static std::string lua_hook_method_signature(const MethodInfo* mi) {
    if (!method_metadata_readable(mi)) return "?";
    char method_name[512];
    if (!safe_copy_cstring(mi->name, method_name, sizeof(method_name))) return "?";
    std::string out = std::string(method_name) + "(";
    for (int i = 0; i < (int)mi->parameters_count; ++i) {
        if (i) out += ", ";
        std::string full = lua_hook_param_type(mi, i);
        out += full;
    }
    return out + ")";
}

static bool lua_hook_signature_matches(const MethodInfo* mi, const std::vector<std::string>& wanted, bool implicit_ref = false) {
    if ((size_t)mi->parameters_count != wanted.size()) return false;
    for (int i = 0; i < (int)mi->parameters_count; ++i) {
        auto actual = lua_hook_param_type(mi, i);
        auto expected = wanted[i];
        auto space = expected.find(' ');
        if (space != expected.npos) {
            auto* type = bnm_method_parameter_type(mi, static_cast<uint32_t>(i));
            if (expected.substr(0, space) != lua_hook_direction(type)) return false;
            expected.erase(0, space + 1);
        }
        if (implicit_ref && actual.ends_with("&") && !expected.ends_with("&")) actual.pop_back();
        if (expected.find('.') != expected.npos ? actual != expected : sig_normalize(actual) != sig_normalize(expected)) return false;
    }
    return true;
}

static std::string lua_hook_overload_list(const std::vector<MethodInfo*>& methods) {
    std::string list;
    for (auto* mi : methods) list += "\n  " + lua_hook_method_signature(mi);
    return list;
}

static bool lua_hook_ref_kind(const Il2CppType* type, value_kind kind) {
    if (type->type == IL2CPP_TYPE_PTR || type->type == IL2CPP_TYPE_FNPTR ||
        type->type == IL2CPP_TYPE_I || type->type == IL2CPP_TYPE_U) return false;
    return kind == value_kind::boolean || kind_is_numeric(kind) || kind_is_vector(kind);
}

static const Il2CppType* l_class_type(Il2CppClass* klass);

static void lua_hook_prepare_fields(lua_hook_param& param, const Il2CppType* type) {
    if (lua_hook_ref_kind(type, param.kind)) {
        param.ref_size = kind_size(param.kind);
        return;
    }
    if (param.kind != value_kind::unsupported && param.kind != value_kind::unknown && type->type != IL2CPP_TYPE_VALUETYPE) return;
    Class klass(type);
    if (!klass.IsValid() || !class_metadata_readable(klass.GetClass())) return;
    if (type->byref) {
        type = l_class_type(klass.GetClass());
        if (!type || !is_readable_bytes(type, sizeof(Il2CppType))) return;
    }
    if (!lua_hook_validate_struct_layout(type, 0)) return;
    const size_t total = struct_data_size(type);
    for (auto& field_ref : klass.GetFields(false)) {
        auto* field = field_ref.GetInfo();
        if (!field_metadata_readable(field) || !field->type) return;
        if ((field->type->attrs & 0x10u) != 0) continue;
        auto kind = kind_from_type(field->type);
        if (kind == value_kind::enumeration) kind = enum_underlying_kind(field->type);
        if (!lua_hook_ref_kind(field->type, kind)) continue;
        const size_t offset = (size_t)field->offset - sizeof(Il2CppObject);
        if (offset >= total || kind_size(kind) > total - offset) return;
        char name[256];
        if (!safe_copy_cstring(field->name, name, sizeof(name))) return;
        std::string alias;
        if (name[0] == 'm' && name[1] == '_' && name[2]) {
            alias = name + 2;
            if (alias[0] >= 'A' && alias[0] <= 'Z') alias[0] += 'a' - 'A';
        }
        param.fields.push_back({name, alias, offset, kind});
    }
    if (param.byref && !param.fields.empty()) param.ref_size = total;
}

static bool lua_hook_assign_registers(MethodInfo* method, lua_hook_entry& entry, std::string& error) {
    int next_int = entry.is_static && UNITY_VER > 174 ? 0 : 1;
    int next_fp = 0;
    for (int i = 0; i < entry.param_count; ++i) {
        lua_hook_param& param = entry.params[i];
        const Il2CppType* parameter_type = bnm_method_parameter_type(method, static_cast<uint32_t>(i));
        const auto* element = lua_hook_element_type(parameter_type);
        if (!element) {
            error = "parameter " + std::to_string(i + 1) + " has unreadable type metadata";
            return false;
        }
        param.kind = kind_from_type(element);
        if (param.kind == value_kind::enumeration) param.kind = enum_underlying_kind(element);
        param.byref = arg_shape_of(parameter_type) == arg_shape::byref;
        if (!param.byref && param.kind == value_kind::object && bnm_type_is_value_type(element)) {
            error = "parameter " + std::to_string(i + 1) + " is a value type with inconsistent class metadata";
            return false;
        }
        param.raw_struct = false;
        param.raw_size = 0;
        param.type_name = type_full_name(element);
        if (param.byref) {
            param.direction = parameter_type->attrs & 3u;
            lua_hook_prepare_fields(param, element);
        }
        if (param.byref || lua_hook_is_word_kind(param.kind)) {
            if (next_int >= lua_hook_int_regs - 1) {
                error = "parameter " + std::to_string(i + 1) + " (" + param.type_name + "): too many integer arguments for a register hook";
                return false;
            }
            param.in_fp = false;
            param.reg = next_int++;
        } else if (lua_hook_is_fp_kind(param.kind)) {
            int need = (param.kind == value_kind::float32 || param.kind == value_kind::float64) ? 1 : kind_components(param.kind);
            if (next_fp + need > lua_hook_fp_regs) {
                error = "parameter " + std::to_string(i + 1) + " (" + param.type_name + ") needs " + std::to_string(need) +
                        " floating-point slots, " + std::to_string(lua_hook_fp_regs - next_fp) + " remain. Stack arguments are unsupported";
                return false;
            }
            param.in_fp = true;
            param.reg = next_fp;
            next_fp += need;
        } else if (arg_shape_of(parameter_type) == arg_shape::inplace) {
            if (!lua_hook_struct_classify(parameter_type, param.raw_size, param.raw_abi, param.raw_fp_count, param.raw_fp_offsets)) {
                error = "parameter " + std::to_string(i + 1) + " (" + param.type_name + "): struct layout cannot be classified safely";
                return false;
            }
            param.raw_struct = true;
            lua_hook_prepare_fields(param, element);
            if (param.raw_abi == lua_hook_struct_abi::homogeneous_float || param.raw_abi == lua_hook_struct_abi::homogeneous_double) {
                if (next_fp + param.raw_fp_count > lua_hook_fp_regs) {
                    error = "parameter " + std::to_string(i + 1) + " (" + param.type_name + "): homogeneous aggregate is stack-passed and cannot be captured by this hook";
                    return false;
                }
                param.in_fp = true;
                param.reg = next_fp;
                next_fp += param.raw_fp_count;
            } else {
                if (param.raw_abi == lua_hook_struct_abi::general_purpose && param.raw_size <= 16) {
                    Class struct_class(parameter_type);
                    Il2CppClass* class_info = struct_class.IsValid() ? struct_class.GetClass() : nullptr;
                    if (!class_metadata_readable(class_info)) {
                        error = "parameter " + std::to_string(i + 1) + " (" + param.type_name + "): struct alignment metadata is unavailable";
                        return false;
                    }
                    if (class_info->minimumAlignment >= 16 && (next_int & 1) != 0) ++next_int;
                }
                int registers_needed = param.raw_abi == lua_hook_struct_abi::indirect ? 1 : static_cast<int>((param.raw_size + sizeof(uint64_t) - 1) / sizeof(uint64_t));
                if (next_int + registers_needed > lua_hook_int_regs - 1) {
                    error = "parameter " + std::to_string(i + 1) + " (" + param.type_name + "): aggregate is stack-passed and cannot be captured by this hook";
                    return false;
                }
                param.in_fp = false;
                param.reg = next_int;
                next_int += registers_needed;
            }
        } else {
            error = "parameter " + std::to_string(i + 1) + " has an unsupported type: " + (param.type_name.empty() ? std::string("unknown") : param.type_name);
            return false;
        }
    }
    return true;
}

static MethodInfo* lua_hook_pick_method(lua_State* L, Il2CppClass* klass, const char* name, int selector_index) {
    int type = lua_type(L, selector_index);
    if (type == LUA_TNUMBER) {
        const lua_Number requested = lua_tonumber(L, selector_index);
        if (!(requested >= -1 && requested <= 255) || std::floor(requested) != requested)
            luaL_error(L, "hook_method: the parameter count must be an integer from 0 to 255");
        const int count = static_cast<int>(requested);
        const auto& found = find_candidates(klass, name, count);
        if (found.empty()) luaL_error(L, "method '%s' with %d parameters not found", name, count);
        if (found.size() > 1) {
            bool identical = true;
            for (size_t i = 1; i < found.size(); ++i) {
                if ((int)found[i]->parameters_count != (int)found[0]->parameters_count) {
                    identical = false;
                    break;
                }
                for (uint32_t p = 0; p < found[0]->parameters_count; ++p) {
                    const Il2CppType* a = bnm_method_parameter_type(found[0], p);
                    const Il2CppType* b = bnm_method_parameter_type(found[i], p);
                    if (arg_shape_of(a) != arg_shape_of(b) || type_full_name(a) != type_full_name(b)) {
                        identical = false;
                        break;
                    }
                }
                if (!identical) break;
            }
            if (!identical)
                luaL_error(L, "method '%s' has several overloads with %d parameters, pass a signature string:%s", name, count, lua_hook_overload_list(found).c_str());
        }
        return found.front();
    }
    const auto& all = find_candidates(klass, name, -1);
    if (all.empty()) luaL_error(L, "method '%s' not found", name);
    if (type == LUA_TSTRING) {
        auto wanted = lua_hook_split_signature(L, selector_index);
        for (bool implicit_ref : {false,true}) {
            MethodInfo* match = nullptr;
            for (auto* mi : all) {
                if (!lua_hook_signature_matches(mi, wanted, implicit_ref)) continue;
                if (match && match != mi) luaL_error(L, "ambiguous hook signature for '%s', specify full parameter types and & for byref:%s", name, lua_hook_overload_list(all).c_str());
                match = mi;
            }
            if (match) return match;
        }
        luaL_error(L, "no overload of '%s' matches that signature, available:%s", name, lua_hook_overload_list(all).c_str());
    }
    if (type != LUA_TNIL) luaL_error(L, "hook_method: expected a count, signature string or nil");
    if (all.size() > 1)
        luaL_error(L, "method '%s' has several overloads, pass a parameter count or a signature:%s", name, lua_hook_overload_list(all).c_str());
    return all.front();
}

static int lua_hook_allocate_slot(void* address, value_kind return_kind, bool& reuse) {
    for (int i = 0; i < lua_hook_slot_count; ++i) {
        if (lua_hook_entries()[i].installed.load(std::memory_order_acquire) && lua_hook_entries()[i].address == address) {
            reuse = true;
            return i;
        }
    }
    reuse = false;
    const bool needs_float_slot = return_kind == value_kind::float32 || return_kind == value_kind::float64 || kind_is_vector(return_kind);
    if (needs_float_slot) {
        for (int i = 0; i < lua_hook_float_slot_count; ++i)
            if (!lua_hook_entries()[i].installed.load(std::memory_order_acquire)) return i;
        return -1;
    }
    for (int i = lua_hook_slot_count - 1; i >= 0; --i)
        if (!lua_hook_entries()[i].installed.load(std::memory_order_acquire)) return i;
    return -1;
}

static bool lua_hook_target_patchable(void* address, void* replacement, std::string& error) {
    uintptr_t target_address = reinterpret_cast<uintptr_t>(address);
    uintptr_t replacement_address = reinterpret_cast<uintptr_t>(replacement);
    uint64_t distance = target_address > replacement_address ? target_address - replacement_address : replacement_address - target_address;
    size_t patch_size = distance < (1ULL << 32) ? 12 : 16;
    uint32_t instructions[4] = {};
    if (!safe_copy_bytes(address, instructions, patch_size)) {
        error = "target does not expose a readable Dobby ARM64 patch window";
        return false;
    }
    size_t instruction_count = patch_size / sizeof(uint32_t);
    for (size_t i = 0; i < instruction_count; ++i) {
        uint32_t instruction = instructions[i];
        bool is_return = (instruction & 0xFFFFFC1Fu) == 0xD65F0000u;
        bool is_branch_register = (instruction & 0xFFFFFC1Fu) == 0xD61F0000u;
        bool is_short_forwarder = i == 0 && (instruction & 0xFC000000u) == 0x14000000u;
        if ((is_return || is_branch_register) && i + 1 < instruction_count) {
            error = "target terminates before Dobby's ARM64 patch window; refusing a potentially overlapping hook";
            return false;
        }
        if (is_short_forwarder) {
            error = "target begins with an unconditional branch and may be a short forwarding stub";
            return false;
        }
    }
    return true;
}

static int lua_hook_prepare(lua_State* L, lua_hook_entry& prepared, int assembly_index) {
    const char* class_name = luaL_checkstring(L, 1);
    const char* method_name = luaL_checkstring(L, 2);
    const char* assembly_name = lua_isstring(L, assembly_index) ? lua_tostring(L, assembly_index) : "";
    if (!BNM::CurrentIl2CppThread()) return luaL_error(L, "IL2CPP thread attachment is unavailable");
    Il2CppClass* klass = find_class_cached(class_name, assembly_name);
    if (!klass) return luaL_error(L, "class '%s' not found", class_name);

    MethodInfo* method = lua_hook_pick_method(L, klass, method_name, 3);
    if (!method || !method->methodPointer || method->is_generic) return luaL_error(L, "method has no native body or is generic");
    if (arg_shape_of(method->return_type) == arg_shape::byref)
        return luaL_error(L, "hook_method: by-reference returns are unsupported");
    if ((int)method->parameters_count > lua_hook_max_params) return luaL_error(L, "method has too many parameters");
    bool is_static = (method->flags & 0x10) != 0;
    Il2CppClass* owner_class = bnm_method_class(method);
    if (!class_metadata_readable(owner_class)) return luaL_error(L, "hook_method: declaring class metadata is invalid");
    if (!is_static && bnm_class_is_value_type(owner_class))
        return luaL_error(L, "hook_method: value-type instance methods are unsupported because their this pointer is unboxed storage");

    value_kind return_kind = kind_from_type(method->return_type);
    if (return_kind == value_kind::enumeration) return_kind = enum_underlying_kind(method->return_type);
    else if (return_kind == value_kind::unsupported || return_kind == value_kind::unknown)
        return_kind = lua_hook_return_storage(method->return_type, prepared.result_type);
    if (return_kind == value_kind::object && bnm_type_is_value_type(method->return_type))
        return luaL_error(L, "hook_method: value return has inconsistent class metadata");
    const bool fp_return = return_kind == value_kind::float32 || return_kind == value_kind::float64 || kind_is_vector(return_kind);
    if (!(return_kind == value_kind::nothing || lua_hook_is_word_kind(return_kind) || fp_return)) {
        std::string return_type = type_full_name(method->return_type);
        return luaL_error(L, "hook_method: unsupported return type %s (custom results need a verified layout of at most 8 general bytes, 1-4 floats or 1 double)", return_type.empty() ? "unknown" : return_type.c_str());
    }

    prepared.is_static = is_static;
    prepared.param_count = (int)method->parameters_count;
    prepared.return_kind = return_kind;
    std::string error;
    if (!lua_hook_assign_registers(method, prepared, error)) return luaL_error(L, "hook_method: %s", error.c_str());

    char safe_method_name[512];
    if (!safe_copy_cstring(method->name, safe_method_name, sizeof(safe_method_name))) return luaL_error(L, "hook_method: invalid method name");
    prepared.label = lua_class_full_name(bnm_method_class(method)) + "::" + safe_method_name;
    prepared.signature = type_full_name(method->return_type) + " " + lua_hook_method_signature(method);
    if (prepared.result_type.raw_struct) lua_hook_prepare_fields(prepared.result_type, method->return_type);
    prepared.method_info = method;
    prepared.address = (void*)method->methodPointer;
    return 0;
}

static int l_hook_method(lua_State* L) {
    luaL_checktype(L, 4, LUA_TFUNCTION);
    il2cpp_thread_scope thread_scope;
    lua_hook_entry prepared;
    lua_hook_prepare(L, prepared, 5);
    auto* method = prepared.method_info;
    void* address = prepared.address;
    const auto return_kind = prepared.return_kind;
    std::string error;
    void* probe_replacement = (void*)g_lua_hook_word_thunks[0];
    if (return_kind == value_kind::float32) probe_replacement = (void*)g_lua_hook_float_thunks[0];
    else if (return_kind == value_kind::float64) probe_replacement = (void*)g_lua_hook_double_thunks[0];
    else if (kind_is_vector(return_kind)) probe_replacement = (void*)g_lua_hook_vec_thunks[0];
    if (!native_hook_target_registered(address) && !lua_hook_target_patchable(address, probe_replacement, error))
        return luaL_error(L, "hook_method: %s", error.c_str());

    journal_scope marker("hook", prepared.label);
    if (!marker.ok) return luaL_error(L, "hook installs paused, check recovery and workspace storage");
    lua_pushvalue(L, 4);
    int callback_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    int slot = -1;
    std::string install_error;

    {
        std::lock_guard<std::mutex> install_lock(g_lua_hook_install_mutex);
        std::lock_guard<std::recursive_mutex> runtime_lock(g_rt.mtx);
        if (mt_owns_hook_target(address)) {
            install_error = "hook_method: native address is reserved by the main-thread dispatcher";
        } else if (g_tick_address.load(std::memory_order_acquire) == address) {
            install_error = "hook_method: native address is already reserved by the tick dispatcher";
        } else {
            bool reuse = false;
            slot = lua_hook_allocate_slot(address, return_kind, reuse);
            if (slot < 0) {
                install_error = "hook slot limit reached";
            } else {
                lua_hook_entry& entry = lua_hook_entries()[slot];
                if (reuse && entry.method_info != method) {
                    install_error = "hook_method: native address is shared by different MethodInfo records; shared bodies are not safe to alias";
                } else if (reuse && (entry.return_kind != return_kind || entry.signature != prepared.signature)) {
                    install_error = "hook_method: native address is already registered with a different signature";
                } else if (!reuse && !native_hook_target_reserve(address)) {
                    install_error = "hook_method: native address is already registered by another hook subsystem";
                } else if (!reuse) {
                    entry.active.store(false, std::memory_order_release);
                    entry.is_static = prepared.is_static;
                    entry.param_count = prepared.param_count;
                    entry.return_kind = prepared.return_kind;
                    entry.result_type = prepared.result_type;
                    for (int i = 0; i < prepared.param_count; ++i) entry.params[i] = prepared.params[i];
                    entry.label = prepared.label;
                    entry.signature = prepared.signature;
                    entry.address = address;
                    entry.method_info = method;
                    entry.callback_ref = callback_ref;

                    dobby_dummy_func_t replacement = (dobby_dummy_func_t)g_lua_hook_word_thunks[slot];
                    if (return_kind == value_kind::float32) replacement = (dobby_dummy_func_t)g_lua_hook_float_thunks[slot];
                    else if (return_kind == value_kind::float64) replacement = (dobby_dummy_func_t)g_lua_hook_double_thunks[slot];
                    else if (kind_is_vector(return_kind)) replacement = (dobby_dummy_func_t)g_lua_hook_vec_thunks[slot];
                    dobby_dummy_func_t original = nullptr;
                    entry.installing.store(true, std::memory_order_release);
                    int status = DobbyHook(address, replacement, &original);
                    if (status != RT_SUCCESS || !original) {
                        if (status == RT_SUCCESS) DobbyDestroy(address);
                        native_hook_target_release(address);
                        entry.installing.store(false, std::memory_order_release);
                        luaL_unref(L, LUA_REGISTRYINDEX, entry.callback_ref);
                        entry.callback_ref = LUA_NOREF;
                        entry.address = nullptr;
                        entry.method_info = nullptr;
                        entry.original.store(nullptr, std::memory_order_release);
                        entry.label.clear();
                        entry.signature.clear();
                        char address_text[32] = {};
                        snprintf(address_text, sizeof(address_text), "0x%llX", (unsigned long long)(uintptr_t)address);
                        install_error = "hook_method: native hook failed for " + prepared.label + " (" + prepared.signature + ") at " + address_text + ", status=" + std::to_string(status);
                        callback_ref = LUA_NOREF;
                    } else {
                        entry.original.store((void*)original, std::memory_order_release);
                        entry.installed.store(true, std::memory_order_release);
                        entry.installing.store(false, std::memory_order_release);
                        callback_ref = LUA_NOREF;
                    }
                } else {
                    entry.active.store(false, std::memory_order_release);
                    int previous_ref = entry.callback_ref;
                    entry.callback_ref = callback_ref;
                    entry.is_static = prepared.is_static;
                    entry.param_count = prepared.param_count;
                    for (int i = 0; i < prepared.param_count; ++i) entry.params[i] = prepared.params[i];
                    entry.label = prepared.label;
                    entry.signature = prepared.signature;
                    entry.method_info = method;
                    if (previous_ref != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, previous_ref);
                    callback_ref = LUA_NOREF;
                }
                if (install_error.empty()) {
                    ++entry.revision;
                    entry.skipped.store(0);
                    entry.busy=0; entry.nested=0; entry.detached=0; entry.inactive=0; entry.timeouts=0;
                    entry.failures.store(0);
                    entry.calls.store(0, std::memory_order_release);
                    entry.active.store(true, std::memory_order_release);
                }
            }
        }
    }

    if (callback_ref != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, callback_ref);
    if (!install_error.empty()) return luaL_error(L, "%s", install_error.c_str());
    lua_pushinteger(L, slot + 1);
    return 1;
}

static lua_hook_entry* lua_hook_by_id(int id) {
    return id >= 1 && id <= lua_hook_slot_count && lua_hook_entries()[id - 1].installed.load(std::memory_order_acquire) ? &lua_hook_entries()[id - 1] : nullptr;
}

static void lua_hook_deactivate(lua_hook_entry& entry) {
    ++entry.revision;
    entry.active.store(false, std::memory_order_release);
    if (g_rt.state && entry.callback_ref != LUA_NOREF) luaL_unref(g_rt.state, LUA_REGISTRYINDEX, entry.callback_ref);
    entry.callback_ref = LUA_NOREF;
}

static int lua_hooks_deactivate_all() {
    int disabled = 0;
    for (auto& entry : lua_hook_entries()) {
        if (!entry.installed.load(std::memory_order_acquire)) continue;
        const bool was_active = entry.active.load();
        lua_hook_deactivate(entry);
        if (was_active) ++disabled;
    }
    return disabled;
}

static int l_unhook_method(lua_State* L) {
    lua_hook_entry* entry = lua_hook_by_id((int)luaL_checkinteger(L, 1));
    std::lock_guard<std::recursive_mutex> lock(g_rt.mtx);
    bool was_active = entry && entry->active.load();
    if (entry && entry->installed.load()) lua_hook_deactivate(*entry);
    lua_pushboolean(L, was_active);
    return 1;
}

static int l_unhook_all_methods(lua_State* L) {
    std::lock_guard<std::recursive_mutex> lock(g_rt.mtx);
    lua_pushinteger(L, lua_hooks_deactivate_all());
    return 1;
}

static int l_has_method_hook(lua_State* L) {
    lua_hook_entry* entry = lua_hook_by_id((int)luaL_checkinteger(L, 1));
    lua_pushboolean(L, entry && entry->active.load());
    return 1;
}

static int l_hook_list(lua_State* L) {
    lua_newtable(L);
    int row = 0;
    for (int i = 0; i < lua_hook_slot_count; ++i) {
        lua_hook_entry& entry = lua_hook_entries()[i];
        if (!entry.installed.load(std::memory_order_acquire)) continue;
        lua_newtable(L);
        lua_pushinteger(L, i + 1);
        lua_setfield(L, -2, "id");
        lua_pushstring(L, entry.label.c_str());
        lua_setfield(L, -2, "name");
        lua_pushstring(L, entry.signature.c_str());
        lua_setfield(L, -2, "signature");
        lua_pushboolean(L, entry.active.load());
        lua_setfield(L, -2, "active");
        lua_pushnumber(L, (double)entry.busy.load()); lua_setfield(L, -2, "lock_busy");
        lua_pushnumber(L, (double)entry.nested.load()); lua_setfield(L, -2, "recursion");
        lua_pushnumber(L, (double)entry.detached.load()); lua_setfield(L, -2, "thread_unavailable");
        lua_pushnumber(L, (double)entry.inactive.load()); lua_setfield(L, -2, "inactive");
        lua_pushnumber(L, (double)entry.timeouts.load()); lua_setfield(L, -2, "timeouts");
        lua_pushnumber(L, (double)entry.skipped.load());
        lua_setfield(L, -2, "skipped");
        lua_pushnumber(L, (double)entry.failures.load());
        lua_setfield(L, -2, "failures");
        lua_pushnumber(L, (double)entry.calls.load());
        lua_setfield(L, -2, "calls");
        lua_rawseti(L, -2, ++row);
    }
    return 1;
}

static int l_hook_caller(lua_State* L) {
    if (!g_lua_hook_current) return luaL_error(L, "hook_caller can only be used inside a hook callback");
    symbols_ensure();
    lua_pushstring(L, symbols_describe(g_lua_hook_current_caller).c_str());
    return 1;
}

static const char* lua_hook_kind_label(value_kind k) {
    switch (k) {
        case value_kind::nothing: return "void";
        case value_kind::boolean: return "bool";
        case value_kind::int8: return "int8";
        case value_kind::uint8: return "uint8";
        case value_kind::int16: return "int16";
        case value_kind::uint16: return "uint16";
        case value_kind::int32: return "int32";
        case value_kind::uint32: return "uint32";
        case value_kind::int64: return "int64";
        case value_kind::uint64: return "uint64";
        case value_kind::float32: return "float";
        case value_kind::float64: return "double";
        case value_kind::string: return "string";
        case value_kind::vec2: return "vec2";
        case value_kind::vec3: return "vec3";
        case value_kind::vec4: return "vec4";
        case value_kind::color: return "color";
        case value_kind::enumeration: return "enum";
        case value_kind::object: return "object";
        default: return "unsupported";
    }
}

static lua_hook_entry* lua_hook_check_entry(lua_State* L) {
    int id = (int)luaL_checkinteger(L, 1);
    if (id < 1 || id > lua_hook_slot_count || !lua_hook_entries()[id - 1].installed.load(std::memory_order_acquire))
        return nullptr;
    return &lua_hook_entries()[id - 1];
}

static int l_set_hook_callback(lua_State* L) {
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_hook_entry* entry = lua_hook_check_entry(L);
    if (!entry) return luaL_error(L, "hook %d is not installed", (int)luaL_checkinteger(L, 1));
    lua_pushvalue(L, 2);
    int new_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    std::lock_guard<std::recursive_mutex> lock(g_rt.mtx);
    if (entry->callback_ref != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, entry->callback_ref);
    ++entry->revision;
    entry->callback_ref = new_ref;
    entry->calls.store(0);
    entry->failures.store(0);
    entry->active.store(true, std::memory_order_release);
    lua_pushboolean(L, 1);
    return 1;
}

static void lua_hook_field_names(lua_State* L, const lua_hook_param& p) {
    lua_createtable(L, (int)p.fields.size(), 0);
    int row = 0;
    for (const auto& field : p.fields) {
        lua_pushstring(L, field.name.c_str());
        lua_rawseti(L, -2, ++row);
    }
}

static void lua_hook_describe(lua_State* L, const lua_hook_entry* entry) {
    lua_pushboolean(L, entry->is_static);
    lua_setfield(L, -2, "is_static");
    lua_pushinteger(L, entry->param_count);
    lua_setfield(L, -2, "param_count");
    lua_createtable(L, entry->param_count, 0);
    for (int i = 0; i < entry->param_count; ++i) {
        const auto& p = entry->params[i];
        lua_createtable(L, 0, 4);
        lua_pushstring(L, p.type_name.c_str());
        lua_setfield(L, -2, "type");
        lua_pushstring(L, !p.byref ? "value" : p.direction == 1 ? "in" : p.direction == 2 ? "out" : "ref");
        lua_setfield(L, -2, "mode");
        lua_pushboolean(L, p.ref_size != 0);
        lua_setfield(L, -2, "typed_ref");
        lua_hook_field_names(L, p);
        lua_setfield(L, -2, "fields");
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "parameters");
    lua_pushstring(L, entry->result_type.raw_struct ? entry->result_type.type_name.c_str() : lua_hook_kind_label(entry->return_kind));
    lua_setfield(L, -2, "return_type");
    lua_hook_field_names(L, entry->result_type);
    lua_setfield(L, -2, "return_fields");
    lua_pushnumber(L, (lua_Number)entry->revision);
    lua_setfield(L, -2, "revision");
}

static int l_hook_signature(lua_State* L) {
    lua_settop(L, 4);
    il2cpp_thread_scope thread_scope;
    lua_hook_entry prepared;
    lua_hook_prepare(L, prepared, 4);
    lua_newtable(L);
    lua_pushstring(L, prepared.label.c_str());
    lua_setfield(L, -2, "name");
    lua_pushstring(L, prepared.signature.c_str());
    lua_setfield(L, -2, "signature");
    lua_hook_describe(L, &prepared);
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "active");
    for (int i = 0; i < lua_hook_slot_count; ++i) {
        const auto& entry = lua_hook_entries()[i];
        if (!entry.installed.load() || entry.address != prepared.address) continue;
        if (entry.method_info != prepared.method_info)
            return luaL_error(L, "hook_signature: another method shares this compiled body");
        lua_pushinteger(L, i + 1);
        lua_setfield(L, -2, "id");
        lua_pushboolean(L, entry.active.load());
        lua_setfield(L, -2, "active");
        lua_pushnumber(L, (lua_Number)entry.revision);
        lua_setfield(L, -2, "revision");
        break;
    }
    return 1;
}

static int l_get_hook(lua_State* L) {
    lua_hook_entry* entry = lua_hook_check_entry(L);
    if (!entry) {
        lua_pushnil(L);
        return 1;
    }
    lua_newtable(L);
    lua_pushinteger(L, (lua_Integer)(entry - lua_hook_entries().data()) + 1);
    lua_setfield(L, -2, "id");
    lua_pushstring(L, entry->label.c_str());
    lua_setfield(L, -2, "name");
    lua_pushstring(L, entry->signature.c_str());
    lua_setfield(L, -2, "signature");
    lua_pushboolean(L, entry->active.load());
    lua_setfield(L, -2, "active");
    lua_pushnumber(L, (double)entry->busy.load()); lua_setfield(L, -2, "lock_busy");
    lua_pushnumber(L, (double)entry->nested.load()); lua_setfield(L, -2, "recursion");
    lua_pushnumber(L, (double)entry->detached.load()); lua_setfield(L, -2, "thread_unavailable");
    lua_pushnumber(L, (double)entry->inactive.load()); lua_setfield(L, -2, "inactive");
    lua_pushnumber(L, (double)entry->timeouts.load()); lua_setfield(L, -2, "timeouts");
    lua_pushnumber(L, (double)entry->skipped.load());
    lua_setfield(L, -2, "skipped");
    lua_pushnumber(L, (double)entry->failures.load());
    lua_setfield(L, -2, "failures");
    lua_pushnumber(L, (double)entry->calls.load());
    lua_setfield(L, -2, "calls");
    lua_hook_describe(L, entry);
    char addr_buf[32];
    snprintf(addr_buf, sizeof(addr_buf), "0x%llX", (unsigned long long)(uintptr_t)entry->address);
    lua_pushstring(L, addr_buf);
    lua_setfield(L, -2, "address");
    return 1;
}

static void lua_hook_fill_regs(lua_State* L, const lua_hook_entry& entry, lua_hook_regs& regs) {
    const int provided = lua_gettop(L);
    int index = 1;
    if (!entry.is_static) {
        if (lua_touserdata(L, index) != &lua_hook_keep_marker) regs.x[0] = lua_hook_read_word(L, index, value_kind::object);
        ++index;
    }
    for (int i = 0; i < entry.param_count; ++i, ++index) {
        const lua_hook_param& p = entry.params[i];
        if (index > provided) break;
        if (lua_touserdata(L, index) == &lua_hook_keep_marker) continue;
        if (p.raw_struct) {
            const char* data = lua_hook_check_bytes(L, index, p);
            const size_t data_size = p.raw_size;
            if (p.raw_abi == lua_hook_struct_abi::indirect) {
                auto base = reinterpret_cast<uintptr_t>(lua_newuserdata(L, data_size + 15));
                auto aligned = (base + 15) & ~uintptr_t(15);
                memcpy(reinterpret_cast<void*>(aligned), data, data_size);
                regs.x[p.reg] = aligned;
            } else if (p.raw_abi == lua_hook_struct_abi::homogeneous_float || p.raw_abi == lua_hook_struct_abi::homogeneous_double) {
                size_t member_size = p.raw_abi == lua_hook_struct_abi::homogeneous_float ? sizeof(float) : sizeof(double);
                for (int member = 0; member < p.raw_fp_count; ++member) {
                    size_t offset = p.raw_fp_offsets[static_cast<size_t>(member)];
                    if (offset > data_size || member_size > data_size - offset) {
                        luaL_error(L, "hook_original: argument %d has invalid homogeneous struct layout", i + 1);
                    }
                    regs.d[p.reg + member] = 0.0;
                    memcpy(&regs.d[p.reg + member], data + offset, member_size);
                }
            } else {
                size_t copied = 0;
                int register_count = static_cast<int>((p.raw_size + sizeof(uint64_t) - 1) / sizeof(uint64_t));
                for (int word = 0; word < register_count; ++word) {
                    uint64_t value = 0;
                    size_t count = std::min(sizeof(uint64_t), p.raw_size - copied);
                    memcpy(&value, data + copied, count);
                    regs.x[p.reg + word] = value;
                    copied += count;
                }
            }
        } else if (!p.in_fp) {
            if (p.byref) {
                if (lua_isnumber(L, index)) regs.x[p.reg] = static_cast<uint64_t>(lua_check_address(L, index));
                else {
                    bool is_ref = false;
                    regs.x[p.reg] = ref_address_at(L, index, is_ref);
                }
            } else {
                regs.x[p.reg] = lua_hook_read_word(L, index, p.kind);
            }
        } else if (p.kind == value_kind::float32) {
            regs.d[p.reg] = lua_hook_float_to_reg((float)luaL_checknumber(L, index));
        } else if (p.kind == value_kind::float64) {
            regs.d[p.reg] = luaL_checknumber(L, index);
        } else {
            float v[4]{};
            lua_hook_vector(L, index, p.kind, v);
            for (int k = 0; k < kind_components(p.kind); ++k) regs.d[p.reg + k] = lua_hook_float_to_reg(v[k]);
        }
    }
}

static int l_hook_original(lua_State* L) {
    lua_hook_entry* entry = g_lua_hook_current;
    if (!entry || !g_lua_hook_current_regs) return luaL_error(L, "hook_original can only be used inside a hook callback");
    if (lua_hook_changes && lua_hook_changes->in_phase)
        return luaL_error(L, "mod:patch calls the original automatically");
    lua_hook_regs regs = *g_lua_hook_current_regs;
    if (lua_gettop(L) > 0) lua_hook_fill_regs(L, *entry, regs);
    if (lua_hook_changes) {
        auto& edits = *lua_hook_changes;
        for (int i = 0; i < entry->param_count; ++i) {
            const auto& p = entry->params[i];
            if (p.byref && regs.x[p.reg] != g_lua_hook_current_regs->x[p.reg]) {
                if (edits.used) return luaL_error(L, "hook_original: cannot redirect a typed reference");
                edits.redirected = true;
            }
        }
        if (edits.count && (edits.revision != entry->revision || !entry->active.load() || g_rt.stop_requested.load() || rt_now() > g_rt.deadline))
            return luaL_error(L, "hook_original: reference edits expired");
        if (edits.count && !lua_hook_apply_refs(edits)) return luaL_error(L, "hook_original: reference write failed");
    }
    lua_hook_result original_result{};
    original_result.call_original = false;
    void* original = lua_hook_original_pointer(*entry);
    const auto kind = entry->return_kind;
    if (kind_is_vector(kind)) {
        const auto ret = lua_hook_call_original<lua_hook_vec_ret>(original, regs);
        std::copy_n(ret.v, kind_components(kind), original_result.vec);
    } else if (kind == value_kind::nothing) lua_hook_call_original<void>(original, regs);
    else if (kind == value_kind::float32) original_result.f32 = lua_hook_call_original<float>(original, regs);
    else if (kind == value_kind::float64) original_result.f64 = lua_hook_call_original<double>(original, regs);
    else original_result.word = lua_hook_call_original<uint64_t>(original, regs);
    g_lua_hook_original_result = original_result;
    g_lua_hook_original_called = true;
    if (entry->result_type.raw_struct)
        lua_hook_push_bytes(L, entry->result_type, lua_hook_return_data(original_result, kind));
    else if (kind_is_vector(kind)) push_vec(L, original_result.vec, kind_components(kind), kind == value_kind::color);
    else if (kind == value_kind::nothing) lua_pushnil(L);
    else if (kind == value_kind::float32) lua_pushnumber(L, original_result.f32);
    else if (kind == value_kind::float64) lua_pushnumber(L, original_result.f64);
    else lua_hook_push_word(L, kind, original_result.word);
    return 1;
}

static int lua_hook_phase(lua_State* L) {
    auto* edits = lua_hook_changes;
    if (!edits || edits->in_phase) return luaL_error(L, "invalid patch phase");
    luaL_checktype(L, 1, LUA_TBOOLEAN);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const bool read_only = lua_toboolean(L, 1);
    lua_remove(L, 1);
    const int count = edits->count;
    const bool used = edits->used;
    lua_hook_ref_edit saved[16];
    if (count) memcpy(saved, edits->items, count * sizeof(*saved));
    edits->read_only = read_only;
    edits->in_phase = true;
    const int status = lua_pcall(L, lua_gettop(L) - 1, 0, 0);
    edits->in_phase = false;
    edits->read_only = false;
    if (status || lua_gettimeout(L)) {
        edits->count = count;
        edits->used = used;
        if (count) memcpy(edits->items, saved, count * sizeof(*saved));
        if (lua_gettimeout(L)) return luaL_error(L, "script timeout");
        lua_pushboolean(L, 0);
        lua_insert(L, -2);
        return 2;
    }
    lua_pushboolean(L, 1);
    return 1;
}

static int lua_hook_patch_value(lua_State* L) {
    if (!lua_hook_changes || !lua_hook_changes->in_phase) return luaL_error(L, "patch context expired");
    const auto& entry = *g_lua_hook_current;
    const auto number = luaL_checknumber(L, 1);
    if (!(number >= 0 && number <= entry.param_count) || number != std::floor(number))
        return luaL_error(L, "invalid parameter number");
    int index = (int)number;
    const auto& p = index ? entry.params[index - 1] : entry.result_type;
    const auto kind = index ? p.kind : entry.return_kind;
    if (p.byref) return luaL_error(L, "use a typed reference");
    if (p.raw_struct) {
        const auto* bytes = lua_hook_check_bytes(L, 2, p);
        if (lua_gettop(L) == 2) {
            lua_hook_push_bytes(L, p, bytes);
            return 1;
        }
        const auto& field = lua_hook_lookup_field(L, p, 3, index);
        const size_t size = kind_size(field.kind);
        if (!size || size > 16 || field.offset + size > p.raw_size || p.raw_size > max_value_slot_bytes)
            return luaL_error(L, "invalid value field layout");
        alignas(16) uint8_t data[16]{};
        if (lua_gettop(L) == 3) {
            memcpy(data, bytes + field.offset, size);
            push_from_memory(L, field.kind, data);
        } else {
            value_slot copy;
            memcpy(copy.bytes, bytes, p.raw_size);
            lua_hook_encode_ref(L, 4, field.kind, data);
            memcpy(copy.bytes + field.offset, data, size);
            lua_hook_push_bytes(L, p, copy.bytes);
        }
        return 1;
    }
    if (lua_gettop(L) != 2) return luaL_error(L, "field access requires a struct");
    if (kind == value_kind::string || kind == value_kind::object) {
        if (lua_isnil(L, 2) || lua_hook_is_null_marker(L, 2)) {
            lua_pushlightuserdata(L, &g_lua_hook_null_marker);
            return 1;
        }
        if (kind == value_kind::object) return luaL_error(L, "managed object edits are limited to null");
        luaL_checktype(L, 2, LUA_TSTRING);
        if (lua_objlen(L, 2) != strlen(lua_tostring(L, 2))) return luaL_error(L, "embedded zero in string");
        if (!index && lua_hook_is_original_token(L, 2)) return luaL_error(L, "reserved original token");
        return 1;
    }
    if (!kind_size(kind) || kind_size(kind) > 16) return luaL_error(L, "unsupported patch value");
    alignas(16) uint8_t data[16]{};
    lua_hook_encode_ref(L, 2, kind, data);
    push_from_memory(L, kind, data);
    return 1;
}

static int lua_hook_in_phase(lua_State* L) {
    lua_pushboolean(L, lua_hook_changes && lua_hook_changes->in_phase);
    return 1;
}

static void lua_hook_mod_api(lua_State* L) {
    lua_createtable(L, 0, 5);
    lua_pushcfunction(L, lua_hook_in_phase);
    lua_setfield(L, -2, "in_phase");
    lua_pushcfunction(L, lua_hook_phase);
    lua_setfield(L, -2, "phase");
    lua_pushcfunction(L, lua_hook_patch_value);
    lua_setfield(L, -2, "value");
    lua_pushcfunction(L, lua_hook_check_outputs);
    lua_setfield(L, -2, "check_outputs");
    lua_pushlightuserdata(L, &lua_hook_keep_marker);
    lua_setfield(L, -2, "keep");
}

static void register_lua_hooks(lua_State* L) {
    lua_pushcfunction(L, lua_hook_invoke);
    lua_hook_thunk_ref = luaL_ref(L,LUA_REGISTRYINDEX);
    static const luaL_Reg functions[] = {
        {"hook_signature", l_hook_signature},
        {"hook_method", l_hook_method},
        {"unhook_method", l_unhook_method},
        {"disable_method_hook", l_unhook_method},
        {"unhook_all_methods", l_unhook_all_methods},
        {"has_method_hook", l_has_method_hook},
        {"hook_list", l_hook_list},
        {"hook_caller", l_hook_caller},
        {"hook_original", l_hook_original},
        {"hook_get_ref", l_hook_get_ref},
        {"hook_set_ref", l_hook_set_ref},
        {"set_hook_callback", l_set_hook_callback},
        {"get_hook", l_get_hook},
        {nullptr, nullptr}
    };
    for (const luaL_Reg* f = functions; f->name; ++f) {
        lua_pushcfunction(L, f->func);
        lua_setglobal(L, f->name);
    }
    lua_pushlightuserdata(L, &g_lua_hook_null_marker);
    lua_setglobal(L, "HOOK_NULL");
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
