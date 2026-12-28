#pragma once
#include <array>
#include <cstdint>
#include <utility>

namespace explorer_callbacks {

inline constexpr int lua_hook_slot_count = 256;
inline constexpr int lua_hook_float_slot_count = 48;
inline constexpr int lua_hook_int_regs = 8;
inline constexpr int lua_hook_fp_regs = 8;
inline constexpr int lua_hook_max_params = 16;

#define LUA_HOOK_PARAMS uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7, \
                        double d0, double d1, double d2, double d3, double d4, double d5, double d6, double d7
#define LUA_HOOK_REGS {{a0, a1, a2, a3, a4, a5, a6, a7}, {d0, d1, d2, d3, d4, d5, d6, d7}}
#define LUA_HOOK_UNPACK(r) r.x[0], r.x[1], r.x[2], r.x[3], r.x[4], r.x[5], r.x[6], r.x[7], \
                           r.d[0], r.d[1], r.d[2], r.d[3], r.d[4], r.d[5], r.d[6], r.d[7]

struct lua_hook_regs {
    uint64_t x[lua_hook_int_regs];
    double d[lua_hook_fp_regs];
};

struct lua_hook_vec_ret {
    float v[4];
};

using lua_hook_word_fn = uint64_t (*)(LUA_HOOK_PARAMS);
using lua_hook_float_fn = float (*)(LUA_HOOK_PARAMS);
using lua_hook_double_fn = double (*)(LUA_HOOK_PARAMS);
using lua_hook_vec_fn = lua_hook_vec_ret (*)(LUA_HOOK_PARAMS);


inline constexpr int freeze_slots = 48;
using fz_fn = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

struct callback_set {
    uint64_t (*word)(int, const lua_hook_regs&, uintptr_t);
    float (*single)(int, const lua_hook_regs&, uintptr_t);
    double (*real)(int, const lua_hook_regs&, uintptr_t);
    lua_hook_vec_ret (*vector)(int, const lua_hook_regs&, uintptr_t);
    uint64_t (*freeze)(int, void*, const uint64_t*) noexcept;
};

bool select_callbacks(const callback_set& callbacks) noexcept;
extern const std::array<lua_hook_word_fn, lua_hook_slot_count> g_lua_hook_word_thunks;
extern const std::array<lua_hook_float_fn, lua_hook_float_slot_count> g_lua_hook_float_thunks;
extern const std::array<lua_hook_double_fn, lua_hook_float_slot_count> g_lua_hook_double_thunks;
extern const std::array<lua_hook_vec_fn, lua_hook_float_slot_count> g_lua_hook_vec_thunks;
extern const std::array<fz_fn, freeze_slots> g_fz_fns;

}
