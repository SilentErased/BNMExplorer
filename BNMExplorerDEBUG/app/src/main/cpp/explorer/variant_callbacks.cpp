#include "variant_callbacks.hpp"
#include <atomic>

namespace explorer_callbacks {

static std::atomic<const callback_set*> selected{nullptr};

bool select_callbacks(const callback_set& callbacks) noexcept {
    const callback_set* expected = nullptr;
    return selected.compare_exchange_strong(expected, &callbacks, std::memory_order_acq_rel) || expected == &callbacks;
}

template<int slot>
static uint64_t lua_hook_word(LUA_HOOK_PARAMS) {
    auto* callbacks = selected.load(std::memory_order_acquire);
    if (!callbacks) return {};
    const lua_hook_regs regs = LUA_HOOK_REGS;
    return callbacks->word(slot, regs, reinterpret_cast<uintptr_t>(__builtin_return_address(0)));
}

template<int slot>
static float lua_hook_float(LUA_HOOK_PARAMS) {
    auto* callbacks = selected.load(std::memory_order_acquire);
    if (!callbacks) return {};
    const lua_hook_regs regs = LUA_HOOK_REGS;
    return callbacks->single(slot, regs, reinterpret_cast<uintptr_t>(__builtin_return_address(0)));
}

template<int slot>
static double lua_hook_double(LUA_HOOK_PARAMS) {
    auto* callbacks = selected.load(std::memory_order_acquire);
    if (!callbacks) return {};
    const lua_hook_regs regs = LUA_HOOK_REGS;
    return callbacks->real(slot, regs, reinterpret_cast<uintptr_t>(__builtin_return_address(0)));
}

template<int slot>
static lua_hook_vec_ret lua_hook_vec(LUA_HOOK_PARAMS) {
    auto* callbacks = selected.load(std::memory_order_acquire);
    if (!callbacks) return {};
    const lua_hook_regs regs = LUA_HOOK_REGS;
    return callbacks->vector(slot, regs, reinterpret_cast<uintptr_t>(__builtin_return_address(0)));
}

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

constinit const std::array<lua_hook_word_fn, lua_hook_slot_count> g_lua_hook_word_thunks = lua_hook_make_word_table(std::make_integer_sequence<int, lua_hook_slot_count>{});
constinit const std::array<lua_hook_float_fn, lua_hook_float_slot_count> g_lua_hook_float_thunks = lua_hook_make_float_table(std::make_integer_sequence<int, lua_hook_float_slot_count>{});
constinit const std::array<lua_hook_double_fn, lua_hook_float_slot_count> g_lua_hook_double_thunks = lua_hook_make_double_table(std::make_integer_sequence<int, lua_hook_float_slot_count>{});
constinit const std::array<lua_hook_vec_fn, lua_hook_float_slot_count> g_lua_hook_vec_thunks = lua_hook_make_vec_table(std::make_integer_sequence<int, lua_hook_float_slot_count>{});

template<int slot>
static uint64_t fz_hook(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7) noexcept {
    auto* callbacks = selected.load(std::memory_order_acquire);
    if (!callbacks || !callbacks->freeze) return 0;
    const uint64_t args[] = {a0,a1,a2,a3,a4,a5,a6,a7};
    return callbacks->freeze(slot, __builtin_return_address(0), args);
}

template<int... slots>
static constexpr std::array<fz_fn, sizeof...(slots)> fz_make_table(std::integer_sequence<int, slots...>) {
    return {{fz_hook<slots>...}};
}

constinit const std::array<fz_fn, freeze_slots> g_fz_fns = fz_make_table(std::make_integer_sequence<int, freeze_slots>{});

}
