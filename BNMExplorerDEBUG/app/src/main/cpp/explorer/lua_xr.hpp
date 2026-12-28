/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                     ./lua_xr.hpp
         Read XR controllers and send haptics
*/

#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include "lua_objects.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

struct xr_input_device {
    uint64_t device_id;
    uint8_t initialized;
};

struct xr_vec2 {
    float x;
    float y;
};

static std::string normalize_feature_name(const char* s) {
    std::string out;
    for (; *s; s++) {
        if (*s == '_' || *s == ' ') continue;
        out += (char)std::tolower((unsigned char)*s);
    }
    return out;
}

static const char* resolve_feature_name(const std::unordered_map<std::string, const char*>& table, const char* name) {
    auto it = table.find(normalize_feature_name(name));
    return it == table.end() ? nullptr : it->second;
}

static const std::unordered_map<std::string, const char*>& xr_bool_features() {
    static const std::unordered_map<std::string, const char*> table = {
        {"primarybutton", "PrimaryButton"},
        {"primarytouch", "PrimaryTouch"},
        {"secondarybutton", "SecondaryButton"},
        {"secondarytouch", "SecondaryTouch"},
        {"gripbutton", "GripButton"},
        {"triggerbutton", "TriggerButton"},
        {"menubutton", "MenuButton"},
        {"primary2daxisclick", "Primary2DAxisClick"},
        {"primary2daxistouch", "Primary2DAxisTouch"},
        {"secondary2daxisclick", "Secondary2DAxisClick"},
        {"secondary2daxistouch", "Secondary2DAxisTouch"}
    };
    return table;
}

static const std::unordered_map<std::string, const char*>& xr_float_features() {
    static const std::unordered_map<std::string, const char*> table = {
        {"trigger", "Trigger"},
        {"grip", "Grip"}
    };
    return table;
}

static const std::unordered_map<std::string, const char*>& xr_vec2_features() {
    static const std::unordered_map<std::string, const char*> table = {
        {"primary2daxis", "Primary2DAxis"},
        {"secondary2daxis", "Secondary2DAxis"}
    };
    return table;
}

static int xr_side_from_arg(lua_State* L, int idx) {
    if (lua_type(L, idx) == LUA_TNUMBER) {
        const auto side = lua_tonumber(L, idx);
        if (std::isfinite(side)) return side == 0 ? 0 : 1;
    } else {
        const char* side = luaL_checkstring(L, idx);
        if (side[0] == 'l' || side[0] == 'L') return 0;
        if (side[0] == 'r' || side[0] == 'R') return 1;
    }
    return luaL_argerror(L, idx, "expected left or right");
}

static MethodInfo* xr_find_static(const char* name, const char* result,
                                  std::initializer_list<std::pair<const char*, bool>> params) {
    auto* klass = find_class_cached("UnityEngine.XR.InputDevices", "");
    if (!klass) return nullptr;
    for (auto* method : find_candidates(klass, name, static_cast<int>(params.size()))) {
        if (!method_metadata_readable(method) || !(method->flags & 0x10) || method->is_generic ||
            !method->methodPointer || type_full_name(method->return_type) != result) continue;
        bool matches = true;
        int index = 0;
        for (const auto& [expected, byref] : params) {
            const auto* param = bnm_method_parameter_type(method, index++);
            if (type_full_name(param) != expected || static_cast<bool>(param->byref) != byref) {
                matches = false;
                break;
            }
        }
        if (matches) return method;
    }
    return nullptr;
}

static bool xr_get_device(int side, uint64_t& device_id) {
    static thread_local Method<xr_input_device> get_device;
    if (!get_device.IsValid())
        get_device = Method<xr_input_device>(xr_find_static("GetDeviceAtXRNode", "UnityEngine.XR.InputDevice",
                                                          {{"UnityEngine.XR.XRNode", false}}));
    if (!get_device.IsValid()) return false;
    xr_input_device dev = get_device(side == 0 ? 4 : 5);
    if (!dev.initialized || dev.device_id == std::numeric_limits<uint64_t>::max()) return false;
    device_id = dev.device_id;
    return true;
}

static BNM::Structures::Mono::String* xr_usage_string(lua_State* L, const char* usage) {
    auto& api = BNM::Internal::il2cppMethods;
    if (!api.il2cpp_gchandle_get_target || !api.il2cpp_gchandle_new || !api.il2cpp_gchandle_free)
        return CreateMonoString(usage);
    lua_pushlightuserdata(L, const_cast<char*>(usage));
    lua_rawget(L, LUA_REGISTRYINDEX);
    auto* ref = static_cast<lua_ref*>(test_udata(L, -1, mt_ref));
    auto* target = ref && ref->handle ? api.il2cpp_gchandle_get_target(ref->handle) : nullptr;
    lua_pop(L, 1);
    if (target) return reinterpret_cast<BNM::Structures::Mono::String*>(target);
    auto* feature = CreateMonoString(usage);
    if (!feature) return nullptr;
    lua_pushlightuserdata(L, const_cast<char*>(usage));
    push_object(L, reinterpret_cast<Il2CppObject*>(feature));
    ref = static_cast<lua_ref*>(test_udata(L, -1, mt_ref));
    if (ref && ref->handle) lua_rawset(L, LUA_REGISTRYINDEX);
    else lua_pop(L, 2);
    return feature;
}

template <typename T>
static bool xr_try_get(lua_State* L, const char* method_name, const char* extern_name, const char* value_type, uint64_t device_id, const char* usage, T* out) {
    using feature_fn = bool (*)(uint64_t, BNM::Structures::Mono::String*, T*);
    static thread_local Method<bool> method;
    static thread_local feature_fn fn = nullptr;
    static thread_local const char* cached_name = nullptr;
    if (cached_name != method_name || (!method.IsValid() && !fn)) {
        method = Method<bool>(xr_find_static(method_name, "System.Boolean",
                                            {{"System.UInt64", false}, {"System.String", false}, {value_type, true}}));
        fn = method.IsValid() ? nullptr : reinterpret_cast<feature_fn>(BNM::GetExternMethod(extern_name));
        cached_name = method_name;
    }
    if (!method.IsValid() && !fn) return false;
    auto* feature = xr_usage_string(L, usage);
    if (!feature) return false;
    return method.IsValid() ? method(device_id, feature, out) : fn(device_id, feature, out);
}

static int l_xr_read_hand(lua_State* L) {
    int side = xr_side_from_arg(L, 1);
    uint64_t device_id = 0;
    bool primary = false, secondary = false;
    float trigger = 0, grip = 0;
    if (xr_get_device(side, device_id)) {
        auto read_button = [&](const char* usage, bool& out) {
            if (!xr_try_get<bool>(L, "TryGetFeatureValue_bool", "UnityEngine.XR.InputDevices::TryGetFeatureValue_bool", "System.Boolean", device_id, usage, &out)) out = false;
        };
        auto read_axis = [&](const char* usage, float& out) {
            if (!xr_try_get<float>(L, "TryGetFeatureValue_float", "UnityEngine.XR.InputDevices::TryGetFeatureValue_float", "System.Single", device_id, usage, &out) || !std::isfinite(out)) out = 0;
        };
        read_button("PrimaryButton", primary);
        if (lua_isboolean(L, 2)) secondary = lua_toboolean(L, 2);
        else read_button("SecondaryButton", secondary);
        read_axis("Trigger", trigger);
        read_axis("Grip", grip);
    }
    lua_pushboolean(L, primary);
    lua_pushboolean(L, secondary);
    lua_pushnumber(L, trigger);
    lua_pushnumber(L, grip);
    return 4;
}

static int l_xr_is_available(lua_State* L) {
    Class input_devices("UnityEngine.XR", "InputDevices");
    lua_pushboolean(L, input_devices.IsValid());
    return 1;
}

static int l_xr_get_bool_feature(lua_State* L) {
    const char* usage = resolve_feature_name(xr_bool_features(), luaL_checkstring(L, 1));
    if (!usage) return luaL_error(L, "unknown bool feature '%s'", lua_tostring(L, 1));
    int side = xr_side_from_arg(L, 2);
    uint64_t device_id = 0;
    bool value = false;
    if (!xr_get_device(side, device_id) ||
        !xr_try_get<bool>(L, "TryGetFeatureValue_bool", "UnityEngine.XR.InputDevices::TryGetFeatureValue_bool", "System.Boolean", device_id, usage, &value))
        value = false;
    lua_pushboolean(L, value);
    return 1;
}

static int l_xr_get_float_feature(lua_State* L) {
    const char* usage = resolve_feature_name(xr_float_features(), luaL_checkstring(L, 1));
    if (!usage) return luaL_error(L, "unknown float feature '%s'", lua_tostring(L, 1));
    int side = xr_side_from_arg(L, 2);
    uint64_t device_id = 0;
    float value = 0.0f;
    if (!xr_get_device(side, device_id) ||
        !xr_try_get<float>(L, "TryGetFeatureValue_float", "UnityEngine.XR.InputDevices::TryGetFeatureValue_float", "System.Single", device_id, usage, &value) || !std::isfinite(value))
        value = 0.0f;
    lua_pushnumber(L, value);
    return 1;
}

static int l_xr_get_vector2_feature(lua_State* L) {
    const char* usage = resolve_feature_name(xr_vec2_features(), luaL_checkstring(L, 1));
    if (!usage) return luaL_error(L, "unknown vector2 feature '%s'", lua_tostring(L, 1));
    int side = xr_side_from_arg(L, 2);
    uint64_t device_id = 0;
    xr_vec2 value = {0.0f, 0.0f};
    if (!xr_get_device(side, device_id) ||
        !xr_try_get<xr_vec2>(L, "TryGetFeatureValue_Vector2f", "UnityEngine.XR.InputDevices::TryGetFeatureValue_Vector2f", "UnityEngine.Vector2", device_id, usage, &value) || !std::isfinite(value.x) || !std::isfinite(value.y))
        value = {0.0f, 0.0f};
    float out[2] = {value.x, value.y};
    push_vec(L, out, 2, false);
    return 1;
}

static int l_xr_send_haptic_impulse(lua_State* L) {
    int side = xr_side_from_arg(L, 1);
    const auto amplitude = luaL_checknumber(L, 2);
    const auto duration = luaL_checknumber(L, 3);
    if (!std::isfinite(amplitude) || amplitude < 0 || amplitude > 1)
        return luaL_argerror(L, 2, "expected finite amplitude from 0 to 1");
    if (!std::isfinite(duration) || duration < 0 || duration > std::numeric_limits<float>::max())
        return luaL_argerror(L, 3, "expected finite nonnegative duration in seconds");
    uint64_t device_id = 0;
    if (!xr_get_device(side, device_id)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    using impulse_fn = bool (*)(uint64_t, uint32_t, float, float);
    static thread_local Method<bool> method;
    static thread_local impulse_fn fn = nullptr;
    if (!method.IsValid() && !fn) {
        method = Method<bool>(xr_find_static("SendHapticImpulse", "System.Boolean",
                                             {{"System.UInt64", false}, {"System.UInt32", false},
                                              {"System.Single", false}, {"System.Single", false}}));
        if (!method.IsValid()) fn = reinterpret_cast<impulse_fn>(
            BNM::GetExternMethod("UnityEngine.XR.InputDevices::SendHapticImpulse"));
    }
    const auto amp = static_cast<float>(amplitude);
    const auto seconds = static_cast<float>(duration);
    const bool accepted = method.IsValid() ? method(device_id, 0u, amp, seconds) : (fn && fn(device_id, 0u, amp, seconds));
    lua_pushboolean(L, accepted);
    return 1;
}

static void register_xr(lua_State* L) {
    lua_newtable(L);
    lua_pushcfunction(L, l_xr_read_hand);
    lua_setfield(L, -2, "read_hand");
    lua_pushcfunction(L, l_xr_is_available);
    lua_setfield(L, -2, "is_available");
    lua_pushcfunction(L, l_xr_get_bool_feature);
    lua_setfield(L, -2, "get_bool_feature");
    lua_pushcfunction(L, l_xr_get_float_feature);
    lua_setfield(L, -2, "get_float_feature");
    lua_pushcfunction(L, l_xr_get_vector2_feature);
    lua_setfield(L, -2, "get_vector2_feature");
    lua_pushcfunction(L, l_xr_send_haptic_impulse);
    lua_setfield(L, -2, "send_haptic_impulse");
    lua_setglobal(L, "xr");
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
