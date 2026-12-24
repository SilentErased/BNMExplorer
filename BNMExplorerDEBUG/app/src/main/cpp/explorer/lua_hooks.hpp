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

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

static constexpr int lua_hook_slot_count = 256;
static constexpr int lua_hook_float_slot_count = 48;
static constexpr int lua_hook_int_regs = 8;
static constexpr int lua_hook_fp_regs = 8;
static constexpr int lua_hook_max_params = 16;

#define LUA_HOOK_PARAMS uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7, \
                        double d0, double d1, double d2, double d3, double d4, double d5, double d6, double d7
#define LUA_HOOK_REGS {{a0, a1, a2, a3, a4, a5, a6, a7}, {d0, d1, d2, d3, d4, d5, d6, d7}}
#define LUA_HOOK_UNPACK(r) r.x[0], r.x[1], r.x[2], r.x[3], r.x[4], r.x[5], r.x[6], r.x[7], \
                           r.d[0], r.d[1], r.d[2], r.d[3], r.d[4], r.d[5], r.d[6], r.d[7]

struct lua_hook_regs {
    uint64_t x[lua_hook_int_regs];
    double d[lua_hook_fp_regs];
};

enum class lua_hook_struct_abi {
    none,
    general_purpose,
    homogeneous_float,
    homogeneous_double,
    indirect
};

struct lua_hook_param {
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
    std::atomic<uint64_t> skipped{0};
    std::atomic<uint64_t> calls{0};
    std::atomic<bool> installed{false};
    std::atomic<bool> installing{false};
    bool is_static = false;
    int param_count = 0;
    int callback_ref = LUA_NOREF;
    void* address = nullptr;
    MethodInfo* method_info = nullptr;
    std::atomic<void*> original{nullptr};
    value_kind return_kind = value_kind::unsupported;
    lua_hook_param params[lua_hook_max_params];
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

struct lua_hook_vec_ret {
    float v[4];
};

static auto& lua_hook_entries() {
    static auto entries = std::make_unique<std::array<lua_hook_entry, lua_hook_slot_count>>();
    return *entries;
}
static std::mutex g_lua_hook_install_mutex;
static int g_lua_hook_null_marker = 0;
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

static bool lua_hook_validate_struct_layout(const Il2CppType* type, int depth) {
    if (!type || depth > 8 || !bnm_type_is_value_type(type)) return false;
    Class value_class(type);
    Il2CppClass* class_info = value_class.IsValid() ? value_class.GetClass() : nullptr;
    size_t struct_size = struct_data_size(type);
    if (!class_metadata_readable(class_info) || struct_size == 0) return false;
    for (auto& field_ref : value_class.GetFields(false)) {
        FieldInfo* field = field_ref.GetInfo();
        if (!field_metadata_readable(field) || !field->type) return false;
        if ((field->type->attrs & 0x10u) != 0) continue;
        if (field->offset < static_cast<int32_t>(sizeof(Il2CppObject))) return false;
        size_t field_offset = static_cast<size_t>(field->offset) - sizeof(Il2CppObject);
        size_t field_size = field_storage_size(field, kind_from_type(field->type));
        if (field_size == 0 || field_offset > struct_size || field_size > struct_size - field_offset) return false;
        if (bnm_type_is_value_type(field->type) && !lua_hook_validate_struct_layout(field->type, depth + 1)) return false;
    }
    return true;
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
    if (!bnm_type_is_value_type(type)) return false;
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

static bool lua_hook_struct_classify(const Il2CppType* type, size_t& raw_size, lua_hook_struct_abi& raw_abi, int& fp_count, std::vector<size_t>& fp_offsets) {
    raw_size = struct_data_size(type);
    raw_abi = lua_hook_struct_abi::none;
    fp_count = 0;
    fp_offsets.clear();
    if (raw_size == 0 || raw_size > max_value_slot_bytes || !lua_hook_validate_struct_layout(type, 0)) return false;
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
        raw_abi = base_kind == value_kind::float32 ? lua_hook_struct_abi::homogeneous_float : lua_hook_struct_abi::homogeneous_double;
        fp_count = static_cast<int>(member_offsets.size());
        fp_offsets = std::move(member_offsets);
        return true;
    }
    raw_abi = raw_size > 16 ? lua_hook_struct_abi::indirect : lua_hook_struct_abi::general_purpose;
    return true;
}

static void lua_hook_push_raw_struct(lua_State* L, const lua_hook_param& param, const lua_hook_regs& regs) {
    std::vector<uint8_t> raw(param.raw_size, 0);
    if (param.raw_abi == lua_hook_struct_abi::indirect) {
        uintptr_t source = static_cast<uintptr_t>(regs.x[param.reg]);
        if (!safe_copy_bytes(reinterpret_cast<const void*>(source), raw.data(), raw.size())) {
            lua_pushnil(L);
            return;
        }
    } else if (param.raw_abi == lua_hook_struct_abi::homogeneous_float || param.raw_abi == lua_hook_struct_abi::homogeneous_double) {
        size_t member_size = param.raw_abi == lua_hook_struct_abi::homogeneous_float ? sizeof(float) : sizeof(double);
        for (int i = 0; i < param.raw_fp_count; ++i) {
            size_t offset = param.raw_fp_offsets[static_cast<size_t>(i)];
            if (offset > raw.size() || member_size > raw.size() - offset) {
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
    lua_newtable(L);
    lua_pushlstring(L, param.type_name.data(), param.type_name.size());
    lua_setfield(L, -2, "type");
    lua_pushinteger(L, static_cast<lua_Integer>(param.raw_size));
    lua_setfield(L, -2, "size");
    lua_pushlstring(L, reinterpret_cast<const char*>(raw.data()), raw.size());
    lua_setfield(L, -2, "data");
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

static lua_hook_result lua_hook_dispatch(int slot, const lua_hook_regs& regs, uintptr_t caller) {
    lua_hook_result result{};
    lua_hook_entry& entry = lua_hook_entries()[slot];
    try {
        if (!entry.installed.load(std::memory_order_acquire) || !entry.active.load(std::memory_order_acquire)) return result;
        if (g_lua_hook_depth != 0) { ++entry.skipped; return result; }
        std::unique_lock<std::recursive_mutex> lock(g_rt.mtx, std::try_to_lock);
        if (!lock.owns_lock() || !entry.active.load(std::memory_order_acquire)) { ++entry.skipped; return result; }
        lua_State* L = g_rt.state;
        if (!L || entry.callback_ref == LUA_NOREF) return result;
        il2cpp_thread_scope thread_scope;
        if (!BNM::CurrentIl2CppThread()) { ++entry.skipped; return result; }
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
            lua_rawgeti(L, LUA_REGISTRYINDEX, entry.callback_ref);
            int pushed = 0;
            if (!entry.is_static) {
                push_object(L, (Il2CppObject*)(uintptr_t)regs.x[0]);
                ++pushed;
            }
            for (int i = 0; i < entry.param_count; ++i) lua_hook_push_param(L, entry.params[i], regs);
            pushed += entry.param_count;
            double deadline = rt_now() + 0.008;
            g_rt.deadline = previous_deadline > 0 ? std::min(previous_deadline, deadline) : deadline;
            int status = rt_pcall(L, pushed, 1, 0);
            if (status != 0 || rt_now() > deadline) hook_failure(entry);
            else entry.failures.store(0);
            if (status != 0) {
                const char* error = lua_tostring(L, -1);
                try { rt_append_output("[Hook " + std::to_string(slot + 1) + " " + entry.label + "] " + (error ? error : "Lua callback failed")); } catch (...) {}
            } else {
                int value_index = lua_gettop(L);
                if (entry.return_kind == value_kind::nothing) {
                    result.call_original = lua_isnil(L, value_index) || (lua_isboolean(L, value_index) && lua_toboolean(L, value_index)) || lua_hook_is_original_token(L, value_index);
                } else if (lua_isnil(L, value_index) || lua_hook_is_original_token(L, value_index)) {
                    result.call_original = true;
                } else if (kind_is_vector(entry.return_kind)) {
                    result.call_original = false;
                    vec_value v{};
                    if (read_vec(L, value_index, v)) {
                        if (entry.return_kind == value_kind::color && v.n < 4) v.c[3] = 1.0f;
                        int n = kind_components(entry.return_kind);
                        for (int i = 0; i < n; ++i) result.vec[i] = v.c[i];
                    }
                } else {
                    result.call_original = false;
                    if (entry.return_kind == value_kind::float32) result.f32 = (float)lua_tonumber(L, value_index);
                    else if (entry.return_kind == value_kind::float64) result.f64 = (double)lua_tonumber(L, value_index);
                    else result.word = lua_hook_read_word(L, value_index, entry.return_kind);
                }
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

template<int Slot>
static uint64_t lua_hook_word(LUA_HOOK_PARAMS) {
    lua_hook_regs regs = LUA_HOOK_REGS;
    lua_hook_entry& entry = lua_hook_entries()[Slot];
    void* original = lua_hook_original_pointer(entry);
    if (!original) return 0;
    lua_hook_result result = lua_hook_dispatch(Slot, regs, (uintptr_t)__builtin_return_address(0));
    lua_hook_rethrow_pending_exception();
    if (!result.call_original) return result.word;
    if (entry.return_kind == value_kind::nothing) {
        lua_hook_call_original<void>(original, regs);
        return 0;
    }
    return lua_hook_call_original<uint64_t>(original, regs);
}

template<int Slot>
static float lua_hook_float(LUA_HOOK_PARAMS) {
    lua_hook_regs regs = LUA_HOOK_REGS;
    lua_hook_entry& entry = lua_hook_entries()[Slot];
    void* original = lua_hook_original_pointer(entry);
    if (!original) return 0.0f;
    lua_hook_result result = lua_hook_dispatch(Slot, regs, (uintptr_t)__builtin_return_address(0));
    lua_hook_rethrow_pending_exception();
    return result.call_original ? lua_hook_call_original<float>(original, regs) : result.f32;
}

template<int Slot>
static double lua_hook_double(LUA_HOOK_PARAMS) {
    lua_hook_regs regs = LUA_HOOK_REGS;
    lua_hook_entry& entry = lua_hook_entries()[Slot];
    void* original = lua_hook_original_pointer(entry);
    if (!original) return 0.0;
    lua_hook_result result = lua_hook_dispatch(Slot, regs, (uintptr_t)__builtin_return_address(0));
    lua_hook_rethrow_pending_exception();
    return result.call_original ? lua_hook_call_original<double>(original, regs) : result.f64;
}

template<int Slot>
static lua_hook_vec_ret lua_hook_vec(LUA_HOOK_PARAMS) {
    lua_hook_regs regs = LUA_HOOK_REGS;
    lua_hook_entry& entry = lua_hook_entries()[Slot];
    lua_hook_vec_ret out{};
    void* original = lua_hook_original_pointer(entry);
    if (!original) return out;
    lua_hook_result result = lua_hook_dispatch(Slot, regs, (uintptr_t)__builtin_return_address(0));
    lua_hook_rethrow_pending_exception();
    if (result.call_original) return lua_hook_call_original<lua_hook_vec_ret>(original, regs);
    for (int i = 0; i < 4; ++i) out.v[i] = result.vec[i];
    return out;
}

using lua_hook_word_fn = uint64_t (*)(LUA_HOOK_PARAMS);
using lua_hook_float_fn = float (*)(LUA_HOOK_PARAMS);
using lua_hook_double_fn = double (*)(LUA_HOOK_PARAMS);
using lua_hook_vec_fn = lua_hook_vec_ret (*)(LUA_HOOK_PARAMS);

template<int... I>
static constexpr std::array<lua_hook_word_fn, sizeof...(I)> lua_hook_make_word_table(std::integer_sequence<int, I...>) {
    return {{&lua_hook_word<I>...}};
}

template<int... I>
static constexpr std::array<lua_hook_float_fn, sizeof...(I)> lua_hook_make_float_table(std::integer_sequence<int, I...>) {
    return {{&lua_hook_float<I>...}};
}

template<int... I>
static constexpr std::array<lua_hook_double_fn, sizeof...(I)> lua_hook_make_double_table(std::integer_sequence<int, I...>) {
    return {{&lua_hook_double<I>...}};
}

template<int... I>
static constexpr std::array<lua_hook_vec_fn, sizeof...(I)> lua_hook_make_vec_table(std::integer_sequence<int, I...>) {
    return {{&lua_hook_vec<I>...}};
}

static const auto g_lua_hook_word_thunks = lua_hook_make_word_table(std::make_integer_sequence<int, lua_hook_slot_count>{});
static const auto g_lua_hook_float_thunks = lua_hook_make_float_table(std::make_integer_sequence<int, lua_hook_float_slot_count>{});
static const auto g_lua_hook_double_thunks = lua_hook_make_double_table(std::make_integer_sequence<int, lua_hook_float_slot_count>{});
static const auto g_lua_hook_vec_thunks = lua_hook_make_vec_table(std::make_integer_sequence<int, lua_hook_float_slot_count>{});

static std::string lua_hook_short_type(const std::string& full) {
    size_t dot = full.rfind('.');
    std::string name = dot == std::string::npos ? full : full.substr(dot + 1);
    for (auto& c : name) c = (char)tolower((unsigned char)c);
    static const char* aliases[][2] = {
        {"int", "int32"}, {"uint", "uint32"}, {"long", "int64"}, {"ulong", "uint64"}, {"short", "int16"},
        {"ushort", "uint16"}, {"byte", "uint8"}, {"sbyte", "int8"}, {"float", "single"}, {"bool", "boolean"}
    };
    for (auto& a : aliases)
        if (name == a[0]) return a[1];
    return name;
}

static std::vector<std::string> lua_hook_split_signature(const std::string& text) {
    return sig_split(text);
}

static std::string lua_hook_param_type(const MethodInfo* mi, int index) {
    return type_full_name(bnm_method_parameter_type(mi, static_cast<uint32_t>(index)));
}

static std::string lua_hook_method_signature(const MethodInfo* mi) {
    if (!method_metadata_readable(mi)) return "?";
    char method_name[512];
    if (!safe_copy_cstring(mi->name, method_name, sizeof(method_name))) return "?";
    std::string out = std::string(method_name) + "(";
    for (int i = 0; i < (int)mi->parameters_count; ++i) {
        if (i) out += ", ";
        std::string full = lua_hook_param_type(mi, i);
        size_t dot = full.rfind('.');
        out += dot == std::string::npos ? full : full.substr(dot + 1);
    }
    return out + ")";
}

static bool lua_hook_signature_matches(const MethodInfo* mi, const std::vector<std::string>& wanted) {
    if ((size_t)mi->parameters_count != wanted.size()) return false;
    for (int i = 0; i < (int)mi->parameters_count; ++i)
        if (sig_normalize(lua_hook_param_type(mi, i)) != wanted[i]) return false;
    return true;
}

static std::string lua_hook_overload_list(const std::vector<MethodInfo*>& methods) {
    std::string list;
    for (auto* mi : methods) list += "\n  " + lua_hook_method_signature(mi);
    return list;
}

static bool lua_hook_assign_registers(MethodInfo* method, lua_hook_entry& entry, std::string& error) {
    int next_int = 1;
    int next_fp = 0;
    for (int i = 0; i < entry.param_count; ++i) {
        lua_hook_param& param = entry.params[i];
        const Il2CppType* parameter_type = bnm_method_parameter_type(method, static_cast<uint32_t>(i));
        param.kind = kind_from_type(parameter_type);
        if (param.kind == value_kind::enumeration) param.kind = enum_underlying_kind(parameter_type);
        param.byref = arg_shape_of(parameter_type) == arg_shape::byref;
        param.raw_struct = false;
        param.raw_size = 0;
        param.type_name = type_full_name(parameter_type);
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
                error = "parameter " + std::to_string(i + 1) + " (" + param.type_name + "): too many float arguments for a register hook";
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
        int count = (int)lua_tointeger(L, selector_index);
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
                    if (type_full_name(a) != type_full_name(b)) {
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
        auto wanted = lua_hook_split_signature(lua_tostring(L, selector_index));
        for (auto* mi : all)
            if (lua_hook_signature_matches(mi, wanted)) return mi;
        luaL_error(L, "no overload of '%s' matches that signature, available:%s", name, lua_hook_overload_list(all).c_str());
    }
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

static int l_hook_method(lua_State* L) {
    const char* class_name = luaL_checkstring(L, 1);
    const char* method_name = luaL_checkstring(L, 2);
    luaL_checktype(L, 4, LUA_TFUNCTION);
    const char* assembly_name = lua_gettop(L) >= 5 && lua_isstring(L, 5) ? lua_tostring(L, 5) : "";

    il2cpp_thread_scope thread_scope;
    if (!BNM::CurrentIl2CppThread()) return luaL_error(L, "IL2CPP thread attachment is unavailable");
    Il2CppClass* klass = find_class_cached(class_name, assembly_name);
    if (!klass) return luaL_error(L, "class '%s' not found", class_name);

    MethodInfo* method = lua_hook_pick_method(L, klass, method_name, 3);
    if (!method || !method->methodPointer || method->is_generic) return luaL_error(L, "method has no native body or is generic");
    if ((int)method->parameters_count > lua_hook_max_params) return luaL_error(L, "method has too many parameters");
    bool is_static = (method->flags & 0x10) != 0;
    Il2CppClass* owner_class = bnm_method_class(method);
    if (!class_metadata_readable(owner_class)) return luaL_error(L, "hook_method: declaring class metadata is invalid");
    if (!is_static && bnm_class_is_value_type(owner_class))
        return luaL_error(L, "hook_method: value-type instance methods are unsupported because their this pointer is unboxed storage");

    value_kind return_kind = kind_from_type(method->return_type);
    if (return_kind == value_kind::enumeration) return_kind = enum_underlying_kind(method->return_type);
    const bool fp_return = return_kind == value_kind::float32 || return_kind == value_kind::float64 || kind_is_vector(return_kind);
    if (!(return_kind == value_kind::nothing || lua_hook_is_word_kind(return_kind) || fp_return)) {
        std::string return_type = type_full_name(method->return_type);
        return luaL_error(L, "unsupported return type for hook_method: %s", return_type.empty() ? "unknown" : return_type.c_str());
    }

    lua_hook_entry prepared;
    prepared.is_static = is_static;
    prepared.param_count = (int)method->parameters_count;
    prepared.return_kind = return_kind;
    std::string error;
    if (!lua_hook_assign_registers(method, prepared, error)) return luaL_error(L, "hook_method: %s", error.c_str());

    char safe_method_name[512];
    if (!safe_copy_cstring(method->name, safe_method_name, sizeof(safe_method_name))) return luaL_error(L, "hook_method: invalid method name");
    prepared.label = lua_class_full_name(bnm_method_class(method)) + "::" + safe_method_name;
    prepared.signature = type_full_name(method->return_type) + " " + lua_hook_method_signature(method);
    void* address = (void*)method->methodPointer;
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
                    entry.skipped.store(0);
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
    entry.active.store(false, std::memory_order_release);
    if (g_rt.state && entry.callback_ref != LUA_NOREF) luaL_unref(g_rt.state, LUA_REGISTRYINDEX, entry.callback_ref);
    entry.callback_ref = LUA_NOREF;
}

static int lua_hooks_deactivate_all() {
    int disabled = 0;
    for (auto& entry : lua_hook_entries()) {
        if (!entry.installed.load(std::memory_order_acquire) || !entry.active.load()) continue;
        lua_hook_deactivate(entry);
        ++disabled;
    }
    return disabled;
}

static int l_unhook_method(lua_State* L) {
    lua_hook_entry* entry = lua_hook_by_id((int)luaL_checkinteger(L, 1));
    std::lock_guard<std::recursive_mutex> lock(g_rt.mtx);
    bool was_active = entry && entry->active.load();
    if (was_active) lua_hook_deactivate(*entry);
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
    std::lock_guard<std::recursive_mutex> lock(g_rt.mtx);
    lua_hook_entry* entry = lua_hook_check_entry(L);
    if (!entry) return luaL_error(L, "hook %d is not installed", (int)luaL_checkinteger(L, 1));
    lua_pushvalue(L, 2);
    int new_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    if (entry->callback_ref != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, entry->callback_ref);
    entry->callback_ref = new_ref;
    entry->calls.store(0);
    entry->failures.store(0);
    entry->active.store(true, std::memory_order_release);
    lua_pushboolean(L, 1);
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
    lua_pushnumber(L, (double)entry->skipped.load());
    lua_setfield(L, -2, "skipped");
    lua_pushnumber(L, (double)entry->failures.load());
    lua_setfield(L, -2, "failures");
    lua_pushnumber(L, (double)entry->calls.load());
    lua_setfield(L, -2, "calls");
    lua_pushboolean(L, entry->is_static);
    lua_setfield(L, -2, "is_static");
    lua_pushinteger(L, entry->param_count);
    lua_setfield(L, -2, "param_count");
    lua_pushstring(L, lua_hook_kind_label(entry->return_kind));
    lua_setfield(L, -2, "return_type");
    char addr_buf[32];
    snprintf(addr_buf, sizeof(addr_buf), "0x%llX", (unsigned long long)(uintptr_t)entry->address);
    lua_pushstring(L, addr_buf);
    lua_setfield(L, -2, "address");
    return 1;
}

static void lua_hook_fill_regs(lua_State* L, const lua_hook_entry& entry, lua_hook_regs& regs) {
    int index = 1;
    if (!entry.is_static) regs.x[0] = lua_hook_read_word(L, index++, value_kind::object);
    for (int i = 0; i < entry.param_count; ++i, ++index) {
        const lua_hook_param& p = entry.params[i];
        if (index > lua_gettop(L)) break;
        if (p.raw_struct) {
            if (lua_type(L, index) != LUA_TTABLE) luaL_error(L, "hook_original: argument %d must be a %s raw-value table", i + 1, p.type_name.c_str());
            lua_getfield(L, index, "type");
            const char* provided_type = lua_tostring(L, -1);
            bool type_matches = provided_type && p.type_name == provided_type;
            lua_pop(L, 1);
            if (!type_matches) luaL_error(L, "hook_original: argument %d expects %s", i + 1, p.type_name.c_str());
            lua_getfield(L, index, "size");
            bool size_matches = lua_isnumber(L, -1) && static_cast<size_t>(lua_tointeger(L, -1)) == p.raw_size;
            lua_pop(L, 1);
            if (!size_matches) luaL_error(L, "hook_original: argument %d expects a struct size of %d", i + 1, (int)p.raw_size);
            lua_getfield(L, index, "data");
            size_t data_size = 0;
            const char* data = lua_tolstring(L, -1, &data_size);
            if (!data || data_size != p.raw_size) {
                lua_pop(L, 1);
                luaL_error(L, "hook_original: argument %d expects exactly %d raw bytes", i + 1, (int)p.raw_size);
            }
            if (p.raw_abi == lua_hook_struct_abi::indirect) {
                uintptr_t destination = static_cast<uintptr_t>(regs.x[p.reg]);
                if (!destination || !safe_write_bytes(reinterpret_cast<void*>(destination), data, p.raw_size)) {
                    lua_pop(L, 1);
                    luaL_error(L, "hook_original: argument %d has an invalid indirect struct destination", i + 1);
                }
            } else if (p.raw_abi == lua_hook_struct_abi::homogeneous_float || p.raw_abi == lua_hook_struct_abi::homogeneous_double) {
                size_t member_size = p.raw_abi == lua_hook_struct_abi::homogeneous_float ? sizeof(float) : sizeof(double);
                for (int member = 0; member < p.raw_fp_count; ++member) {
                    size_t offset = p.raw_fp_offsets[static_cast<size_t>(member)];
                    if (offset > data_size || member_size > data_size - offset) {
                        lua_pop(L, 1);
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
            lua_pop(L, 1);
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
            vec_value v{};
            if (!read_vec(L, index, v)) luaL_error(L, "hook_original: argument %d must be a vector", i + 1);
            for (int k = 0; k < kind_components(p.kind); ++k) regs.d[p.reg + k] = lua_hook_float_to_reg(v.c[k]);
        }
    }
}

static int l_hook_original(lua_State* L) {
    lua_hook_entry* entry = g_lua_hook_current;
    if (!entry || !g_lua_hook_current_regs) return luaL_error(L, "hook_original can only be used inside a hook callback");
    lua_hook_regs regs = *g_lua_hook_current_regs;
    if (lua_gettop(L) > 0) lua_hook_fill_regs(L, *entry, regs);
    lua_hook_result original_result{};
    original_result.call_original = false;
    void* original = lua_hook_original_pointer(*entry);
    if (kind_is_vector(entry->return_kind)) {
        lua_hook_vec_ret ret = lua_hook_call_original<lua_hook_vec_ret>(original, regs);
        for (int i = 0; i < 4; ++i) original_result.vec[i] = ret.v[i];
        g_lua_hook_original_result = original_result;
        g_lua_hook_original_called = true;
        push_vec(L, ret.v, kind_components(entry->return_kind), entry->return_kind == value_kind::color);
        return 1;
    }
    switch (entry->return_kind) {
        case value_kind::nothing:
            lua_hook_call_original<void>(original, regs);
            lua_pushnil(L);
            break;
        case value_kind::float32:
            original_result.f32 = lua_hook_call_original<float>(original, regs);
            lua_pushnumber(L, original_result.f32);
            break;
        case value_kind::float64:
            original_result.f64 = lua_hook_call_original<double>(original, regs);
            lua_pushnumber(L, original_result.f64);
            break;
        default:
            original_result.word = lua_hook_call_original<uint64_t>(original, regs);
            lua_hook_push_word(L, entry->return_kind, original_result.word);
            break;
    }
    g_lua_hook_original_result = original_result;
    g_lua_hook_original_called = true;
    return 1;
}

static void register_lua_hooks(lua_State* L) {
    static const luaL_Reg functions[] = {
        {"hook_method", l_hook_method},
        {"unhook_method", l_unhook_method},
        {"disable_method_hook", l_unhook_method},
        {"unhook_all_methods", l_unhook_all_methods},
        {"has_method_hook", l_has_method_hook},
        {"hook_list", l_hook_list},
        {"hook_caller", l_hook_caller},
        {"hook_original", l_hook_original},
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
