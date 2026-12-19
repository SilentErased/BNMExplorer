/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./lua_signal.hpp
          Control cameras and receive input
*/

#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <atomic>
#include <cstddef>
#include <cmath>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "autodetect/variant_namespace.hpp"
#include "signal_capture.hpp"
#include "signal_frame_store.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

    struct signal_input_event {
        std::string type;
        std::string key;
        std::string code;
        int button = -1;
        double x = 0.0;
        double y = 0.0;
        double dx = 0.0;
        double dy = 0.0;
        uint64_t sequence = 0;
        double timestamp = 0.0;
    };

    struct signal_camera_entry {
        BNM::UnityEngine::Camera* camera = nullptr;
        int id = 0;
        std::string name;
        bool enabled = false;
        bool active = false;
        float depth = 0.0f;
        int target_width = 0;
        int target_height = 0;
    };

    static std::mutex g_signal_input_mutex;
    static std::deque<signal_input_event> g_signal_input_queue;
    static uint64_t g_signal_input_sequence = 0;
    static constexpr size_t g_signal_input_limit = 2048;
    static int g_signal_keyboard_callback_ref = LUA_NOREF;
    static int g_signal_mouse_move_callback_ref = LUA_NOREF;
    static int g_signal_mouse_down_callback_ref = LUA_NOREF;
    static int g_signal_mouse_up_callback_ref = LUA_NOREF;
    static int g_signal_mouse_wheel_callback_ref = LUA_NOREF;
    static std::atomic<uint32_t> g_signal_input_callback_mask{0};
    static constexpr uint32_t signal_input_keyboard_mask = 1u << 0;
    static constexpr uint32_t signal_input_mouse_move_mask = 1u << 1;
    static constexpr uint32_t signal_input_mouse_down_mask = 1u << 2;
    static constexpr uint32_t signal_input_mouse_up_mask = 1u << 3;
    static constexpr uint32_t signal_input_mouse_wheel_mask = 1u << 4;
    static std::mutex g_signal_camera_mutex;
    static std::vector<signal_camera_entry> g_signal_camera_cache;
    static std::chrono::steady_clock::time_point g_signal_camera_cache_time{};
    static bool g_signal_camera_cache_inactive = true;
    struct signal_camera_scan_diagnostics {
        bool camera_class_valid = false;
        int main_camera_id = 0;
        int all_cameras_count = -1;
        bool all_cameras_array_valid = false;
        int all_cameras_array_count = 0;
        bool find_objects_array_valid = false;
        int find_objects_array_count = 0;
        bool resources_array_valid = false;
        int resources_array_count = 0;
        int accepted = 0;
        int rejected_invalid = 0;
        int rejected_game_object = 0;
        int rejected_scene = 0;
        int rejected_instance_id = 0;
    };
    static std::mutex g_signal_camera_diagnostics_mutex;
    static signal_camera_scan_diagnostics g_signal_camera_diagnostics;
    static BNM::UnityEngine::Camera* g_signal_selected_camera = nullptr;
    static Il2CppGCHandle g_signal_selected_camera_handle = 0;
    static int g_signal_selected_camera_id = 0;
    static BNM::UnityEngine::GameObject* g_signal_capture_object = nullptr;
    static BNM::UnityEngine::Camera* g_signal_capture_camera = nullptr;
    static BNM::UnityEngine::RenderTexture* g_signal_capture_texture = nullptr;
    static Il2CppGCHandle g_signal_capture_object_handle = 0;
    static Il2CppGCHandle g_signal_capture_camera_handle = 0;
    static Il2CppGCHandle g_signal_capture_texture_handle = 0;
    static BNM::UnityEngine::RenderTexture* g_signal_manual_readback_texture = nullptr;
    static Il2CppGCHandle g_signal_manual_readback_texture_handle = 0;
    static bool g_signal_manual_async_readback = false;
    static int g_signal_capture_width = 0;
    static int g_signal_capture_height = 0;
    static int g_signal_async_readback_width = 0;
    static int g_signal_async_readback_height = 0;
    static int g_signal_capture_fps = 0;
    static int g_signal_capture_graphics_api = 0;
    static float g_signal_view_yaw = 0.0f;
    static float g_signal_view_pitch = 0.0f;
    static bool g_signal_view_world_enabled = false;
    static bool g_signal_view_world_detached = false;
    static float g_signal_view_world_x = 0.0f;
    static float g_signal_view_world_y = 0.0f;
    static float g_signal_view_world_z = 0.0f;

    struct alignas(8) signal_async_gpu_readback_request {
        void* pointer;
        int32_t version;
    };

    struct alignas(8) signal_scriptable_render_context {
        void* pointer;
        void* safety_version_node;
        int32_t safety_version;
        int32_t safety_static_id;
    };

    static_assert(sizeof(signal_async_gpu_readback_request) == 16);
    static_assert(sizeof(signal_scriptable_render_context) == 24);
    static std::atomic<bool> g_signal_async_readback_pending{false};
    static bool g_signal_async_cleanup_pending = false;
    static bool g_signal_before_render_registered = false;
    static bool g_signal_srp_end_camera_registered = false;
    static bool g_signal_srp_capture_mode = false;
    static BNM::UnityEngine::UnityAction<>* g_signal_before_render_action = nullptr;
    static BNM::Delegate<void>* g_signal_async_readback_action = nullptr;
    static BNM::Delegate<void>* g_signal_srp_end_camera_action = nullptr;
    static Il2CppGCHandle g_signal_before_render_action_handle = 0;
    static Il2CppGCHandle g_signal_async_readback_action_handle = 0;
    static Il2CppGCHandle g_signal_srp_end_camera_action_handle = 0;
    static std::chrono::steady_clock::time_point g_signal_last_async_capture{};

    static BNM::UnityEngine::Texture2D* g_signal_readback_texture = nullptr;
    static Il2CppGCHandle g_signal_readback_texture_handle = 0;
    static bool g_signal_sync_readback = false;
    static std::vector<uint8_t> g_signal_flip_buffer;

#define SIGNAL_COPY_CAMERA_PROPERTY(value_type, getter_name, setter_name) \
    { \
        static auto get_value = BNM::Class("UnityEngine", "Camera").GetMethod(getter_name, 0).cast<value_type>(); \
        static auto set_value = BNM::Class("UnityEngine", "Camera").GetMethod(setter_name, 1).cast<void>(); \
        if (get_value.IsValid() && set_value.IsValid()) { \
            value_type copied_value = get_value[(void*)source](); \
            set_value[(void*)target](copied_value); \
        } \
    }

    static void signal_copy_camera_settings(BNM::UnityEngine::Camera* target, BNM::UnityEngine::Camera* source) {
        static auto copy_from = BNM::Class("UnityEngine", "Camera").GetMethod("CopyFrom", 1).cast<void>();
        if (copy_from.IsValid()) {
            copy_from[(void*)target](source);
        } else {
            SIGNAL_COPY_CAMERA_PROPERTY(float, "get_fieldOfView", "set_fieldOfView")
            SIGNAL_COPY_CAMERA_PROPERTY(float, "get_nearClipPlane", "set_nearClipPlane")
            SIGNAL_COPY_CAMERA_PROPERTY(float, "get_farClipPlane", "set_farClipPlane")
            SIGNAL_COPY_CAMERA_PROPERTY(float, "get_orthographicSize", "set_orthographicSize")
            SIGNAL_COPY_CAMERA_PROPERTY(int, "get_cullingMask", "set_cullingMask")
            SIGNAL_COPY_CAMERA_PROPERTY(int, "get_clearFlags", "set_clearFlags")
            SIGNAL_COPY_CAMERA_PROPERTY(int, "get_depthTextureMode", "set_depthTextureMode")
            SIGNAL_COPY_CAMERA_PROPERTY(BNM::Structures::Unity::Color, "get_backgroundColor", "set_backgroundColor")
        }
        static auto set_stereo_target_eye = BNM::Class("UnityEngine", "Camera").GetMethod("set_stereoTargetEye", 1).cast<void>();
        if (set_stereo_target_eye.IsValid()) set_stereo_target_eye[(void*)target](0);
    }

    static void signal_apply_view_rotation() {
        if (!g_signal_capture_object || !g_signal_capture_object->IsValid()) return;
        auto* transform = g_signal_capture_object->GetTransform();
        if (!transform || !transform->IsValid()) return;
        auto rotation = BNM::Structures::Unity::Quaternion::FromEuler(g_signal_view_yaw, g_signal_view_pitch, 0.0f);
        if (g_signal_view_world_enabled) {
            transform->SetPosition(BNM::Structures::Unity::Vector3(g_signal_view_world_x, g_signal_view_world_y, g_signal_view_world_z));
            transform->SetRotation(rotation);
        } else {
            transform->SetLocalRotation(rotation);
        }
    }

    static void signal_reset_view_rotation() {
        if (g_signal_view_world_detached && g_signal_capture_object && g_signal_capture_object->IsValid() && g_signal_selected_camera && g_signal_selected_camera->IsValid()) {
            auto* capture_transform = g_signal_capture_object->GetTransform();
            auto* source_transform = g_signal_selected_camera->GetTransform();
            if (capture_transform && capture_transform->IsValid() && source_transform && source_transform->IsValid()) {
                capture_transform->SetParent(source_transform, false);
                capture_transform->SetLocalPosition(BNM::Structures::Unity::Vector3(0.0f, 0.0f, 0.0f));
                capture_transform->SetLocalRotation(BNM::Structures::Unity::Quaternion());
            }
        }
        g_signal_view_yaw = 0.0f;
        g_signal_view_pitch = 0.0f;
        g_signal_view_world_enabled = false;
        g_signal_view_world_detached = false;
        g_signal_view_world_x = 0.0f;
        g_signal_view_world_y = 0.0f;
        g_signal_view_world_z = 0.0f;
        signal_apply_view_rotation();
    }

    static void signal_queue_input(signal_input_event event) {
        uint32_t required_mask = 0;
        if (event.type == "key_down" || event.type == "key_up") required_mask = signal_input_keyboard_mask;
        else if (event.type == "mouse_move") required_mask = signal_input_mouse_move_mask;
        else if (event.type == "mouse_down") required_mask = signal_input_mouse_down_mask;
        else if (event.type == "mouse_up") required_mask = signal_input_mouse_up_mask;
        else if (event.type == "mouse_wheel") required_mask = signal_input_mouse_wheel_mask;
        if (required_mask == 0 || (g_signal_input_callback_mask.load(std::memory_order_acquire) & required_mask) == 0) return;
        std::lock_guard<std::mutex> lock(g_signal_input_mutex);
        event.sequence = ++g_signal_input_sequence;
        if (g_signal_input_queue.size() >= g_signal_input_limit) {
            auto move_event = std::find_if(g_signal_input_queue.begin(), g_signal_input_queue.end(), [](const signal_input_event& queued) {
                return queued.type == "mouse_move";
            });
            if (move_event != g_signal_input_queue.end()) g_signal_input_queue.erase(move_event);
            else g_signal_input_queue.pop_front();
        }
        g_signal_input_queue.push_back(std::move(event));
    }

    static bool signal_camera_in_loaded_scene(BNM::UnityEngine::Camera* camera) {
        if (!camera || !camera->IsValid()) return false;
        auto* game_object = camera->GetGameObject();
        if (!game_object || !game_object->IsValid()) return false;
        static auto get_scene = BNM::Class("UnityEngine", "GameObject").GetMethod("get_scene", 0).cast<BNM::UnityEngine::SceneManagement::Scene>();
        if (!get_scene.IsValid()) return true;
        auto scene = get_scene[(void*)game_object]();
        return scene.IsValid() && scene.GetIsLoaded();
    }

    static std::vector<signal_camera_entry> signal_scan_cameras(bool include_inactive) {
        std::vector<signal_camera_entry> result;
        std::unordered_set<uintptr_t> seen;
        signal_camera_scan_diagnostics diagnostics;
        diagnostics.camera_class_valid = BNM::Defaults::Get<BNM::UnityEngine::Camera>().ToClass().IsValid();
        auto* main_camera = BNM::UnityEngine::Camera::GetMain();
        if (main_camera && main_camera->IsValid()) diagnostics.main_camera_id = main_camera->GetInstanceID();
        auto append_camera = [&](BNM::UnityEngine::Camera* camera, bool require_loaded_scene) {
            if (!camera || !camera->IsValid()) {
                ++diagnostics.rejected_invalid;
                return;
            }
            uintptr_t address = reinterpret_cast<uintptr_t>(camera);
            if (seen.find(address) != seen.end()) return;
            int id = camera->GetInstanceID();
            if (id == 0) {
                ++diagnostics.rejected_instance_id;
                return;
            }
            auto* game_object = camera->GetGameObject();
            if (!game_object || !game_object->IsValid()) {
                ++diagnostics.rejected_game_object;
                return;
            }
            if (require_loaded_scene && !signal_camera_in_loaded_scene(camera)) {
                ++diagnostics.rejected_scene;
                return;
            }
            seen.insert(address);
            auto* game_object_name = game_object->GetName();
            if (game_object_name && game_object_name->str() == "BNMExplorer Signal Camera") return;
            signal_camera_entry entry;
            entry.camera = camera;
            entry.id = id;
            auto* name = camera->GetName();
            entry.name = name ? name->str() : std::string("Camera");
            entry.enabled = camera->GetEnabled();
            entry.active = game_object->GetActiveInHierarchy();
            entry.depth = camera->GetDepth();
            auto* target = camera->GetTargetTexture();
            if (target && target->IsValid()) {
                entry.target_width = target->GetWidth();
                entry.target_height = target->GetHeight();
            }
            result.push_back(std::move(entry));
        };
        diagnostics.all_cameras_count = BNM::UnityEngine::Camera::GetAllCamerasCount();
        auto* enabled_cameras = BNM::UnityEngine::Camera::GetAllCameras();
        if (enabled_cameras) {
            diagnostics.all_cameras_array_valid = true;
            diagnostics.all_cameras_array_count = static_cast<int>(enabled_cameras->GetCapacity());
            auto* data = enabled_cameras->GetData();
            for (BNM::IL2CPP::il2cpp_array_size_t i = 0; i < enabled_cameras->GetCapacity(); ++i) append_camera(data[i], false);
        }
        if (include_inactive) {
            auto* scene_cameras = BNM::UnityEngine::Object::FindObjectsOfType<BNM::UnityEngine::Camera*>(true);
            if (scene_cameras) {
                diagnostics.find_objects_array_valid = true;
                diagnostics.find_objects_array_count = static_cast<int>(scene_cameras->GetCapacity());
                auto* data = scene_cameras->GetData();
                for (BNM::IL2CPP::il2cpp_array_size_t i = 0; i < scene_cameras->GetCapacity(); ++i) append_camera(data[i], false);
            }
            auto* all_cameras = BNM::UnityEngine::Resources::FindObjectsOfTypeAll<BNM::UnityEngine::Camera>();
            if (all_cameras) {
                diagnostics.resources_array_valid = true;
                diagnostics.resources_array_count = static_cast<int>(all_cameras->GetCapacity());
                auto* data = all_cameras->GetData();
                for (BNM::IL2CPP::il2cpp_array_size_t i = 0; i < all_cameras->GetCapacity(); ++i) append_camera(data[i], true);
            }
        }
        if (main_camera && main_camera->IsValid()) append_camera(main_camera, false);
        std::stable_sort(result.begin(), result.end(), [](const signal_camera_entry& a, const signal_camera_entry& b) {
            if (a.active != b.active) return a.active > b.active;
            if (a.enabled != b.enabled) return a.enabled > b.enabled;
            if (a.depth != b.depth) return a.depth > b.depth;
            return a.name < b.name;
        });
        diagnostics.accepted = static_cast<int>(result.size());
        {
            std::lock_guard<std::mutex> lock(g_signal_camera_diagnostics_mutex);
            g_signal_camera_diagnostics = diagnostics;
        }
        return result;
    }

    static std::vector<signal_camera_entry> signal_get_cameras(bool include_inactive, bool force_refresh) {
        const auto now = std::chrono::steady_clock::now();
        {
            std::lock_guard<std::mutex> lock(g_signal_camera_mutex);
            if (!force_refresh && g_signal_camera_cache_inactive == include_inactive && now - g_signal_camera_cache_time < std::chrono::milliseconds(1200)) return g_signal_camera_cache;
        }
        auto scanned = signal_scan_cameras(include_inactive);
        {
            std::lock_guard<std::mutex> lock(g_signal_camera_mutex);
            g_signal_camera_cache = scanned;
            g_signal_camera_cache_inactive = include_inactive;
            g_signal_camera_cache_time = now;
        }
        return scanned;
    }

    static bool signal_make_camera_entry(BNM::UnityEngine::Camera* camera, signal_camera_entry& entry) {
        if (!camera || !camera->IsValid()) return false;
        auto* game_object = camera->GetGameObject();
        if (!game_object || !game_object->IsValid()) return false;
        int id = camera->GetInstanceID();
        if (id == 0) return false;
        entry.camera = camera;
        entry.id = id;
        auto* name = camera->GetName();
        entry.name = name ? name->str() : std::string("Camera");
        entry.enabled = camera->GetEnabled();
        entry.active = game_object->GetActiveInHierarchy();
        entry.depth = camera->GetDepth();
        auto* target = camera->GetTargetTexture();
        if (target && target->IsValid()) {
            entry.target_width = target->GetWidth();
            entry.target_height = target->GetHeight();
        }
        return true;
    }

    static bool signal_is_camera_reference(const lua_ref* reference) {
        if (!reference || !reference->klass || !class_metadata_readable(reference->klass)) return false;
        auto camera_class = BNM::Defaults::Get<BNM::UnityEngine::Camera>().ToClass();
        if (!camera_class.IsValid() || !camera_class.GetClass()) return false;
        for (BNM::Class current(reference->klass); current.IsValid() && current.GetClass(); current = current.GetParent()) {
            if (current.GetClass() == camera_class.GetClass()) return true;
        }
        return false;
    }

    static void signal_push_camera(lua_State* L, const signal_camera_entry& camera) {
        lua_createtable(L, 0, 9);
        lua_pushinteger(L, camera.id);
        lua_setfield(L, -2, "id");
        lua_pushlstring(L, camera.name.data(), camera.name.size());
        lua_setfield(L, -2, "name");
        lua_pushboolean(L, camera.enabled);
        lua_setfield(L, -2, "enabled");
        lua_pushboolean(L, camera.active);
        lua_setfield(L, -2, "active");
        lua_pushnumber(L, camera.depth);
        lua_setfield(L, -2, "depth");
        lua_pushinteger(L, camera.target_width);
        lua_setfield(L, -2, "target_width");
        lua_pushinteger(L, camera.target_height);
        lua_setfield(L, -2, "target_height");
        lua_pushboolean(L, camera.camera && camera.camera == BNM::UnityEngine::Camera::GetMain());
        lua_setfield(L, -2, "is_main");
    }

    static void signal_destroy_capture_objects() noexcept {
        auto* capture_camera = g_signal_capture_camera;
        auto* capture_object = g_signal_capture_object;
        auto* capture_texture = g_signal_capture_texture;
        auto capture_camera_handle = g_signal_capture_camera_handle;
        auto capture_object_handle = g_signal_capture_object_handle;
        auto capture_texture_handle = g_signal_capture_texture_handle;
        auto manual_readback_texture_handle = g_signal_manual_readback_texture_handle;
        auto* readback_texture = g_signal_readback_texture;
        auto readback_texture_handle = g_signal_readback_texture_handle;
        g_signal_capture_camera = nullptr;
        g_signal_capture_object = nullptr;
        g_signal_capture_texture = nullptr;
        g_signal_manual_readback_texture = nullptr;
        g_signal_capture_camera_handle = 0;
        g_signal_capture_object_handle = 0;
        g_signal_capture_texture_handle = 0;
        g_signal_manual_readback_texture_handle = 0;
        g_signal_manual_async_readback = false;
        g_signal_readback_texture = nullptr;
        g_signal_readback_texture_handle = 0;
        g_signal_capture_width = 0;
        g_signal_capture_height = 0;
        g_signal_async_readback_width = 0;
        g_signal_async_readback_height = 0;
        g_signal_capture_fps = 0;
        g_signal_capture_graphics_api = 0;
        g_signal_srp_capture_mode = false;
        g_signal_sync_readback = false;
        g_signal_view_world_enabled = false;
        g_signal_view_world_detached = false;
        g_signal_view_world_x = 0.0f;
        g_signal_view_world_y = 0.0f;
        g_signal_view_world_z = 0.0f;
        try {
            if (capture_camera && capture_camera->IsValid()) {
                capture_camera->SetEnabled(false);
                capture_camera->SetTargetTexture(nullptr);
            }
        } catch (...) {
            try { signal_capture::report_error("Signal camera cleanup failed"); } catch (...) {}
        }
        try {
            if (capture_texture && capture_texture->IsValid()) {
                capture_texture->Release();
                BNM::UnityEngine::Object::Destroy(capture_texture);
            }
        } catch (...) {
            try { signal_capture::report_error("Signal RenderTexture cleanup failed"); } catch (...) {}
        }
        try {
            if (readback_texture && readback_texture->IsValid()) BNM::UnityEngine::Object::Destroy(readback_texture);
        } catch (...) {
            try { signal_capture::report_error("Signal ReadPixels Texture2D cleanup failed"); } catch (...) {}
        }
        try {
            if (capture_object && capture_object->IsValid()) BNM::UnityEngine::Object::Destroy(capture_object);
        } catch (...) {
            try { signal_capture::report_error("Signal capture GameObject cleanup failed"); } catch (...) {}
        }
        try { free_handle(readback_texture_handle); } catch (...) {}
        try { free_handle(manual_readback_texture_handle); } catch (...) {}
        try { free_handle(capture_texture_handle); } catch (...) {}
        try { free_handle(capture_camera_handle); } catch (...) {}
        try { free_handle(capture_object_handle); } catch (...) {}
        g_signal_flip_buffer.clear();
        try { g_signal_flip_buffer.shrink_to_fit(); } catch (...) {}
    }

    static void signal_remove_before_render() noexcept {
        if (g_signal_before_render_registered && g_signal_before_render_action) {
            try {
                static auto remove = BNM::Class("UnityEngine", "Application").GetMethod("remove_onBeforeRender", 1).cast<void>();
                if (remove.IsValid()) remove((void*)g_signal_before_render_action);
            } catch (...) {
                try { signal_capture::report_error("Could not unregister Unity Application.onBeforeRender callback"); } catch (...) {}
            }
            g_signal_before_render_registered = false;
        }
        if (g_signal_srp_end_camera_registered && g_signal_srp_end_camera_action) {
            try {
                static auto remove_end = BNM::Class("UnityEngine.Rendering", "RenderPipelineManager").GetMethod("remove_endCameraRendering", 1).cast<void>();
                if (remove_end.IsValid()) remove_end((void*)g_signal_srp_end_camera_action);
            } catch (...) {
                try { signal_capture::report_error("Could not unregister RenderPipelineManager.endCameraRendering callback"); } catch (...) {}
            }
            g_signal_srp_end_camera_registered = false;
        }
    }

    static void signal_camera_stop_native() noexcept {
        try {
            if (g_signal_capture_camera && g_signal_capture_camera->IsValid()) g_signal_capture_camera->SetEnabled(false);
        } catch (...) {
            try { signal_capture::report_error("Could not disable the Signal capture camera during shutdown"); } catch (...) {}
        }
        try { signal_reset_view_rotation(); } catch (...) {}
        try { signal_capture::stop(); } catch (...) {
            try { signal_capture::report_error("Signal encoder stop failed"); } catch (...) {}
        }
        signal_remove_before_render();
        if (g_signal_async_readback_pending.load(std::memory_order_acquire)) {
            g_signal_async_cleanup_pending = true;
            return;
        }
        g_signal_async_cleanup_pending = false;
        signal_destroy_capture_objects();
    }

    static bool signal_create_async_readback_action();

    static bool signal_read_pixels_sync() {
        if (!g_signal_readback_texture || !g_signal_readback_texture->IsValid() || !g_signal_capture_texture || !g_signal_capture_texture->IsValid()) {
            signal_capture::report_error("The Signal ReadPixels texture became invalid");
            signal_camera_stop_native();
            return false;
        }
        static auto get_pixels = BNM::Class("UnityEngine", "Texture2D").GetMethod("GetPixels32", 0).cast<BNM::Structures::Mono::Array<uint32_t>*>();
        if (!get_pixels.IsValid()) {
            signal_capture::report_error("Unity Texture2D.GetPixels32 was not found");
            signal_camera_stop_native();
            return false;
        }
        BNM::UnityEngine::RenderTexture* previous = nullptr;
        bool active_saved = false;
        bool read_ok = false;
        try {
            previous = BNM::UnityEngine::RenderTexture::GetActive();
            active_saved = true;
            BNM::UnityEngine::RenderTexture::SetActive(g_signal_capture_texture);
            g_signal_readback_texture->ReadPixels(BNM::Structures::Unity::Rect(0.0f, 0.0f, (float)g_signal_capture_width, (float)g_signal_capture_height), 0, 0, false);
            read_ok = true;
        } catch (const std::exception& error) {
            signal_capture::report_error(std::string("Unity Texture2D.ReadPixels failed: ") + (error.what() ? error.what() : "managed exception"));
        } catch (...) {
            signal_capture::report_error("Unity Texture2D.ReadPixels failed");
        }
        if (active_saved) {
            try {
                BNM::UnityEngine::RenderTexture::SetActive(previous);
            } catch (...) {
                signal_capture::report_error("Could not restore RenderTexture.active after ReadPixels");
                read_ok = false;
            }
        }
        if (!read_ok) {
            signal_camera_stop_native();
            return false;
        }
        try {
            auto* pixels = get_pixels[(void*)g_signal_readback_texture]();
            const size_t width = static_cast<size_t>(g_signal_capture_width);
            const size_t height = static_cast<size_t>(g_signal_capture_height);
            if (!pixels || !is_valid_pointer(pixels) || static_cast<size_t>(pixels->GetLength()) < width * height) {
                signal_capture::report_error("Unity Texture2D.GetPixels32 returned an invalid buffer");
                signal_camera_stop_native();
                return false;
            }
            const size_t stride = width * 4;
            const uint8_t* source_data = reinterpret_cast<const uint8_t*>(pixels->GetData());
            if (!source_data || !is_valid_pointer(source_data)) {
                signal_capture::report_error("Unity Texture2D.GetPixels32 returned an unreadable pixel buffer");
                signal_camera_stop_native();
                return false;
            }
            g_signal_flip_buffer.resize(stride * height);
            for (size_t row = 0; row < height; ++row)
                memcpy(g_signal_flip_buffer.data() + row * stride, source_data + (height - 1 - row) * stride, stride);
            if (!signal_capture::submit_rgba(g_signal_flip_buffer.data(), g_signal_flip_buffer.size(), g_signal_capture_width, g_signal_capture_height)) {
                signal_capture::report_error("Signal rejected the ReadPixels frame buffer");
                signal_camera_stop_native();
                return false;
            }
            return true;
        } catch (const std::exception& error) {
            signal_capture::report_error(std::string("Signal pixel conversion failed: ") + (error.what() ? error.what() : "unknown error"));
        } catch (...) {
            signal_capture::report_error("Signal pixel conversion failed");
        }
        signal_camera_stop_native();
        return false;
    }

    static bool signal_issue_async_readback(void* texture, int width, int height) {
        if (g_signal_sync_readback) return signal_read_pixels_sync();
        if (g_signal_async_readback_pending.load(std::memory_order_acquire)) return false;
        if (!texture || width <= 0 || height <= 0) {
            signal_capture::report_error("Signal AsyncGPUReadback received an invalid texture or size");
            signal_camera_stop_native();
            return false;
        }
        try {
            if (!signal_create_async_readback_action()) {
                signal_capture::report_error("Could not create the Unity AsyncGPUReadback callback delegate");
                signal_camera_stop_native();
                return false;
            }
            static auto texture_class = BNM::Class("UnityEngine", "Texture");
            static auto texture_format_class = BNM::Class("UnityEngine", "TextureFormat");
            static auto request_class = BNM::Class("UnityEngine.Rendering", "AsyncGPUReadbackRequest");
            static auto action_class = BNM::Class("System", "Action`1").GetGeneric({request_class.GetCompileTimeClass()});
            static auto request_readback = BNM::Class("UnityEngine.Rendering", "AsyncGPUReadback").GetMethod("Request", {
                    texture_class.GetCompileTimeClass(),
                    BNM::Defaults::Get<int>(),
                    texture_format_class.GetCompileTimeClass(),
                    action_class.GetCompileTimeClass()
            }).cast<signal_async_gpu_readback_request>();
            if (!request_readback.IsValid()) {
                signal_capture::report_error("Unity AsyncGPUReadback.Request(Texture, int, TextureFormat, Action<Request>) was not found");
                signal_camera_stop_native();
                return false;
            }
            g_signal_async_readback_pending.store(true, std::memory_order_release);
            g_signal_async_readback_width = width;
            g_signal_async_readback_height = height;
            auto request = request_readback(texture, 0, 4, (void*)g_signal_async_readback_action);
            if (!request.pointer) {
                g_signal_async_readback_pending.store(false, std::memory_order_release);
                g_signal_async_readback_width = 0;
                g_signal_async_readback_height = 0;
                signal_capture::report_error("Unity AsyncGPUReadback.Request returned an invalid request");
                signal_camera_stop_native();
                return false;
            }
            return true;
        } catch (const std::exception& error) {
            g_signal_async_readback_pending.store(false, std::memory_order_release);
            g_signal_async_readback_width = 0;
            g_signal_async_readback_height = 0;
            try { signal_capture::report_error(std::string("Signal AsyncGPUReadback request failed: ") + (error.what() ? error.what() : "unknown error")); } catch (...) {}
            try { signal_camera_stop_native(); } catch (...) {}
        } catch (...) {
            g_signal_async_readback_pending.store(false, std::memory_order_release);
            g_signal_async_readback_width = 0;
            g_signal_async_readback_height = 0;
            try { signal_capture::report_error("Signal AsyncGPUReadback request failed"); } catch (...) {}
            try { signal_camera_stop_native(); } catch (...) {}
        }
        return false;
    }

    static void signal_srp_end_camera_rendering(signal_scriptable_render_context context, BNM::UnityEngine::Camera* camera) noexcept {
        try {
            if (!g_signal_srp_capture_mode || !camera || camera != g_signal_capture_camera) return;
            if (!signal_capture::enabled() || !signal_capture::encoder_ready()) return;
            if (g_signal_async_readback_pending.load(std::memory_order_acquire)) return;
            const auto now = std::chrono::steady_clock::now();
            const auto interval = std::chrono::microseconds(1000000 / std::max(1, g_signal_capture_fps));
            if (g_signal_last_async_capture.time_since_epoch().count() != 0 && now - g_signal_last_async_capture < interval) return;
            g_signal_last_async_capture = now;
            signal_issue_async_readback((void*)g_signal_capture_texture, g_signal_capture_width, g_signal_capture_height);
        } catch (const std::exception& error) {
            try { signal_capture::report_error(std::string("Signal SRP render callback failed: ") + (error.what() ? error.what() : "unknown error")); } catch (...) {}
            try { signal_camera_stop_native(); } catch (...) {}
        } catch (...) {
            try { signal_capture::report_error("Signal SRP render callback failed"); } catch (...) {}
            try { signal_camera_stop_native(); } catch (...) {}
        }
    }

    static bool signal_register_srp_end_camera_rendering() {
        if (g_signal_srp_end_camera_registered) return true;
        if (!g_signal_srp_end_camera_action) {
            auto context_class = BNM::Class("UnityEngine.Rendering", "ScriptableRenderContext");
            auto camera_class = BNM::Class("UnityEngine", "Camera");
            auto action_class = BNM::Class("System", "Action`2").GetGeneric({context_class.GetCompileTimeClass(), camera_class.GetCompileTimeClass()});
            if (!context_class.IsValid() || !camera_class.IsValid() || !action_class.IsValid()) return false;
            g_signal_srp_end_camera_action = BNM::PRIVATE_DELEGATES::CreateDelegateFromCallable<void, signal_scriptable_render_context, BNM::UnityEngine::Camera*>(action_class, [](signal_scriptable_render_context context, BNM::UnityEngine::Camera* camera) {
                signal_srp_end_camera_rendering(context, camera);
            });
            if (!g_signal_srp_end_camera_action) return false;
            g_signal_srp_end_camera_action_handle = new_handle((Il2CppObject*)g_signal_srp_end_camera_action);
            if (!g_signal_srp_end_camera_action_handle) return false;
        }
        static auto add = BNM::Class("UnityEngine.Rendering", "RenderPipelineManager").GetMethod("add_endCameraRendering", 1).cast<void>();
        if (!add.IsValid()) return false;
        add((void*)g_signal_srp_end_camera_action);
        g_signal_srp_end_camera_registered = true;
        return true;
    }

    static void signal_async_readback_complete_impl(signal_async_gpu_readback_request request) {
        if (!g_signal_async_readback_pending.load(std::memory_order_acquire)) return;
        if (g_signal_async_cleanup_pending || !signal_capture::enabled()) {
            g_signal_async_readback_pending.store(false, std::memory_order_release);
            if (g_signal_async_cleanup_pending) {
                g_signal_async_cleanup_pending = false;
                signal_destroy_capture_objects();
            }
            return;
        }
        static auto request_class = BNM::Class("UnityEngine.Rendering", "AsyncGPUReadbackRequest");
        static auto has_error = request_class.GetMethod("HasError", 0).cast<bool>();
        static auto get_data_raw = request_class.GetMethod("GetDataRaw", 1).cast<void*>();
        static auto get_layer_data_size = request_class.GetMethod("GetLayerDataSize", 0).cast<int>();
        if (!has_error.IsValid() || !get_data_raw.IsValid() || !get_layer_data_size.IsValid()) {
            signal_capture::report_error("Unity AsyncGPUReadbackRequest data accessors were not found");
            g_signal_async_readback_pending.store(false, std::memory_order_release);
            signal_camera_stop_native();
            return;
        }
        if (has_error[(void*)&request]()) {
            signal_capture::report_error("Unity AsyncGPUReadback failed to read the selected RenderTexture");
            g_signal_async_readback_pending.store(false, std::memory_order_release);
            signal_camera_stop_native();
            return;
        }
        void* data = get_data_raw[(void*)&request](0);
        int size = get_layer_data_size[(void*)&request]();
        const int width = g_signal_async_readback_width;
        const int height = g_signal_async_readback_height;
        const size_t expected = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
        if (!data || size < 0 || width <= 0 || height <= 0 || static_cast<size_t>(size) < expected || !signal_capture::submit_rgba(static_cast<const uint8_t*>(data), static_cast<size_t>(size), width, height)) {
            signal_capture::report_error("Unity AsyncGPUReadback returned an invalid RGBA32 buffer");
            g_signal_async_readback_pending.store(false, std::memory_order_release);
            g_signal_async_readback_width = 0;
            g_signal_async_readback_height = 0;
            signal_camera_stop_native();
            return;
        }
        g_signal_async_readback_pending.store(false, std::memory_order_release);
        g_signal_async_readback_width = 0;
        g_signal_async_readback_height = 0;
        if (g_signal_async_cleanup_pending) {
            g_signal_async_cleanup_pending = false;
            signal_destroy_capture_objects();
        }
    }

    static void signal_async_readback_complete(signal_async_gpu_readback_request request) noexcept {
        try {
            signal_async_readback_complete_impl(request);
        } catch (const std::exception& error) {
            g_signal_async_readback_pending.store(false, std::memory_order_release);
            try { signal_capture::report_error(std::string("Signal AsyncGPUReadback completion failed: ") + (error.what() ? error.what() : "unknown error")); } catch (...) {}
            try { signal_camera_stop_native(); } catch (...) {}
        } catch (...) {
            g_signal_async_readback_pending.store(false, std::memory_order_release);
            try { signal_capture::report_error("Signal AsyncGPUReadback completion failed"); } catch (...) {}
            try { signal_camera_stop_native(); } catch (...) {}
        }
    }

    static bool signal_create_async_readback_action() {
        if (g_signal_async_readback_action && g_signal_async_readback_action_handle) return true;
        g_signal_async_readback_action = nullptr;
        g_signal_async_readback_action_handle = 0;
        auto request_class = BNM::Class("UnityEngine.Rendering", "AsyncGPUReadbackRequest");
        if (!request_class.IsValid()) return false;
        auto action_class = BNM::Class("System", "Action`1").GetGeneric({request_class.GetCompileTimeClass()});
        if (!action_class.IsValid()) return false;
        g_signal_async_readback_action = BNM::PRIVATE_DELEGATES::CreateDelegateFromCallable<void, signal_async_gpu_readback_request>(action_class, [](signal_async_gpu_readback_request request) {
            signal_async_readback_complete(request);
        });
        if (!g_signal_async_readback_action) return false;
        g_signal_async_readback_action_handle = new_handle((Il2CppObject*)g_signal_async_readback_action);
        return g_signal_async_readback_action_handle != 0;
    }

    static void signal_async_capture_tick() {
        if (!g_signal_capture_camera || !g_signal_capture_texture || !g_signal_selected_camera) return;
        if (!signal_capture::enabled()) {
            if (signal_capture::encoder_state() == 3) signal_camera_stop_native();
            return;
        }
        if (!signal_capture::encoder_ready()) return;
        if (!g_signal_capture_camera->IsValid() || !g_signal_capture_texture->IsValid() || !g_signal_selected_camera->IsValid()) {
            signal_capture::report_error("The selected Unity Camera or private RenderTexture became invalid");
            signal_camera_stop_native();
            return;
        }
        if (g_signal_srp_capture_mode) {
            if (!signal_register_srp_end_camera_rendering()) {
                signal_capture::report_error("Could not register RenderPipelineManager.endCameraRendering for the active Scriptable Render Pipeline");
                signal_camera_stop_native();
                return;
            }
            if (g_signal_async_readback_pending.load(std::memory_order_acquire)) {
                g_signal_capture_camera->SetEnabled(false);
                return;
            }
            const auto now = std::chrono::steady_clock::now();
            const auto interval = std::chrono::microseconds(1000000 / std::max(1, g_signal_capture_fps));
            const bool capture_due = g_signal_last_async_capture.time_since_epoch().count() == 0 || now - g_signal_last_async_capture >= interval;
            if (!capture_due) {
                g_signal_capture_camera->SetEnabled(false);
                return;
            }
            signal_copy_camera_settings(g_signal_capture_camera, g_signal_selected_camera);
            g_signal_capture_camera->SetTargetTexture(g_signal_capture_texture);
            g_signal_capture_camera->SetEnabled(true);
            return;
        }
        if (g_signal_async_readback_pending.load(std::memory_order_acquire)) return;
        const auto now = std::chrono::steady_clock::now();
        const auto interval = std::chrono::microseconds(1000000 / std::max(1, g_signal_capture_fps));
        if (g_signal_last_async_capture.time_since_epoch().count() != 0 && now - g_signal_last_async_capture < interval) return;
        signal_copy_camera_settings(g_signal_capture_camera, g_signal_selected_camera);
        g_signal_capture_camera->SetTargetTexture(g_signal_capture_texture);
        static auto render = BNM::Class("UnityEngine", "Camera").GetMethod("Render", 0).cast<void>();
        if (!render.IsValid()) {
            signal_capture::report_error("Unity Camera.Render was not found for the Built-in Render Pipeline");
            signal_camera_stop_native();
            return;
        }
        g_signal_last_async_capture = now;
        g_signal_capture_camera->SetEnabled(false);
        render[(void*)g_signal_capture_camera]();
        signal_issue_async_readback((void*)g_signal_capture_texture, g_signal_capture_width, g_signal_capture_height);
    }

    static void signal_gles_camera_sync_tick() {
        if (!signal_capture::enabled() || g_signal_capture_graphics_api != 11 || !g_signal_capture_camera || !g_signal_capture_texture || !g_signal_selected_camera) {
            if (g_signal_capture_graphics_api == 11 && signal_capture::encoder_state() == 3) signal_camera_stop_native();
            return;
        }
        if (!signal_capture::encoder_ready()) return;
        if (!g_signal_capture_camera->IsValid() || !g_signal_capture_texture->IsValid() || !g_signal_selected_camera->IsValid()) {
            signal_capture::report_error("The selected Unity Camera or private RenderTexture became invalid");
            signal_camera_stop_native();
            return;
        }
        signal_copy_camera_settings(g_signal_capture_camera, g_signal_selected_camera);
        g_signal_capture_camera->SetTargetTexture(g_signal_capture_texture);
        g_signal_capture_camera->SetEnabled(true);
    }

    static void signal_before_render_tick() noexcept {
        try {
            if (g_signal_capture_graphics_api == 11) signal_gles_camera_sync_tick();
            else signal_async_capture_tick();
        } catch (const std::exception& error) {
            try { signal_capture::report_error(std::string("Signal before-render callback failed: ") + (error.what() ? error.what() : "unknown error")); } catch (...) {}
            try { signal_camera_stop_native(); } catch (...) {}
        } catch (...) {
            try { signal_capture::report_error("Signal before-render callback failed"); } catch (...) {}
            try { signal_camera_stop_native(); } catch (...) {}
        }
    }

    static bool signal_register_before_render() {
        if (g_signal_before_render_registered) return true;
        if (!g_signal_before_render_action) {
            g_signal_before_render_action = BNM::UnityEngine::CreateUnityAction([]() {
                signal_before_render_tick();
            });
            if (!g_signal_before_render_action) return false;
            g_signal_before_render_action_handle = new_handle((Il2CppObject*)g_signal_before_render_action);
            if (!g_signal_before_render_action_handle) return false;
        }
        static auto add = BNM::Class("UnityEngine", "Application").GetMethod("add_onBeforeRender", 1).cast<void>();
        if (!add.IsValid()) return false;
        add((void*)g_signal_before_render_action);
        g_signal_before_render_registered = true;
        return true;
    }

    static void signal_refresh_input_callback_state() {
        uint32_t mask = 0;
        if (g_signal_keyboard_callback_ref != LUA_NOREF && g_signal_keyboard_callback_ref != LUA_REFNIL) mask |= signal_input_keyboard_mask;
        if (g_signal_mouse_move_callback_ref != LUA_NOREF && g_signal_mouse_move_callback_ref != LUA_REFNIL) mask |= signal_input_mouse_move_mask;
        if (g_signal_mouse_down_callback_ref != LUA_NOREF && g_signal_mouse_down_callback_ref != LUA_REFNIL) mask |= signal_input_mouse_down_mask;
        if (g_signal_mouse_up_callback_ref != LUA_NOREF && g_signal_mouse_up_callback_ref != LUA_REFNIL) mask |= signal_input_mouse_up_mask;
        if (g_signal_mouse_wheel_callback_ref != LUA_NOREF && g_signal_mouse_wheel_callback_ref != LUA_REFNIL) mask |= signal_input_mouse_wheel_mask;
        g_signal_input_callback_mask.store(mask, std::memory_order_release);
    }

    static int signal_set_input_callback(lua_State* L, int& callback_ref, const char* callback_name) {
        if (!lua_isnoneornil(L, 1)) luaL_checktype(L, 1, LUA_TFUNCTION);
        if (!mt_install()) {
            std::string error = mt_last_error();
            return luaL_error(L, "signal.%s requires the Unity main-thread hook: %s", callback_name, error.c_str());
        }
        g_rt.prefer_main.store(true, std::memory_order_release);
        try {
            rt_ensure_worker();
        } catch (...) {
            return luaL_error(L, "signal.%s could not start the Lua callback pump", callback_name);
        }
        int replacement = LUA_NOREF;
        if (!lua_isnoneornil(L, 1)) {
            lua_pushvalue(L, 1);
            replacement = luaL_ref(L, LUA_REGISTRYINDEX);
        }
        if (callback_ref != LUA_NOREF && callback_ref != LUA_REFNIL) luaL_unref(L, LUA_REGISTRYINDEX, callback_ref);
        callback_ref = replacement;
        signal_refresh_input_callback_state();
        if (g_signal_input_callback_mask.load(std::memory_order_acquire) == 0) {
            std::lock_guard<std::mutex> lock(g_signal_input_mutex);
            g_signal_input_queue.clear();
        }
        return 0;
    }

    static int l_signal_keyboard(lua_State* L) {
        return signal_set_input_callback(L, g_signal_keyboard_callback_ref, "keyboard");
    }

    static int l_signal_mouse_move(lua_State* L) {
        return signal_set_input_callback(L, g_signal_mouse_move_callback_ref, "mouse_move");
    }

    static int l_signal_mouse_down(lua_State* L) {
        return signal_set_input_callback(L, g_signal_mouse_down_callback_ref, "mouse_down");
    }

    static int l_signal_mouse_up(lua_State* L) {
        return signal_set_input_callback(L, g_signal_mouse_up_callback_ref, "mouse_up");
    }

    static int l_signal_mouse_wheel(lua_State* L) {
        return signal_set_input_callback(L, g_signal_mouse_wheel_callback_ref, "mouse_wheel");
    }

    static void signal_push_input_event(lua_State* L, const signal_input_event& event) {
        lua_createtable(L, 0, 11);
        lua_pushlstring(L, event.type.data(), event.type.size());
        lua_setfield(L, -2, "type");
        lua_pushlstring(L, event.key.data(), event.key.size());
        lua_setfield(L, -2, "key");
        lua_pushlstring(L, event.code.data(), event.code.size());
        lua_setfield(L, -2, "code");
        lua_pushinteger(L, event.button);
        lua_setfield(L, -2, "button");
        lua_pushnumber(L, event.x);
        lua_setfield(L, -2, "x");
        lua_pushnumber(L, event.y);
        lua_setfield(L, -2, "y");
        lua_pushnumber(L, event.dx);
        lua_setfield(L, -2, "dx");
        lua_pushnumber(L, event.dy);
        lua_setfield(L, -2, "dy");
        lua_pushnumber(L, (lua_Number)event.sequence);
        lua_setfield(L, -2, "sequence");
        lua_pushnumber(L, event.timestamp);
        lua_setfield(L, -2, "timestamp");
    }

    static void signal_invoke_input_callback(lua_State* L, int callback_ref, const signal_input_event& event) {
        if (callback_ref == LUA_NOREF || callback_ref == LUA_REFNIL) return;
        int base = lua_gettop(L);
        double previous_deadline = g_rt.deadline;
        rt_push_error_handler(L);
        lua_rawgeti(L, LUA_REGISTRYINDEX, callback_ref);
        int argument_count = 0;
        if (event.type == "key_down" || event.type == "key_up") {
            lua_pushlstring(L, event.key.data(), event.key.size());
            lua_pushstring(L, event.type == "key_down" ? "down" : "up");
            signal_push_input_event(L, event);
            argument_count = 3;
        } else if (event.type == "mouse_move") {
            lua_pushnumber(L, event.dx);
            lua_pushnumber(L, event.dy);
            signal_push_input_event(L, event);
            argument_count = 3;
        } else if (event.type == "mouse_down" || event.type == "mouse_up") {
            lua_pushinteger(L, event.button);
            signal_push_input_event(L, event);
            argument_count = 2;
        } else if (event.type == "mouse_wheel") {
            lua_pushnumber(L, event.dx);
            lua_pushnumber(L, event.dy);
            signal_push_input_event(L, event);
            argument_count = 3;
        }
        g_rt.deadline = rt_now() + callback_timeout_seconds;
        if (rt_pcall(L, argument_count, 0, base + 1) != 0) {
            const char* prefix = event.type == "key_down" || event.type == "key_up" ? "SignalKeyboardError: " : "SignalInputError: ";
            rt_report_error(L, prefix);
        }
        g_rt.deadline = previous_deadline;
        lua_settop(L, base);
    }

    static void signal_pump_input(lua_State* L) {
        if (!L || L != g_rt.state || g_signal_input_callback_mask.load(std::memory_order_acquire) == 0) return;
        std::deque<signal_input_event> events;
        {
            std::lock_guard<std::mutex> lock(g_signal_input_mutex);
            while (!g_signal_input_queue.empty() && events.size() < 256) {
                events.push_back(std::move(g_signal_input_queue.front()));
                g_signal_input_queue.pop_front();
            }
        }
        for (const auto& event : events) {
            int callback_ref = LUA_NOREF;
            if (event.type == "key_down" || event.type == "key_up") callback_ref = g_signal_keyboard_callback_ref;
            else if (event.type == "mouse_move") callback_ref = g_signal_mouse_move_callback_ref;
            else if (event.type == "mouse_down") callback_ref = g_signal_mouse_down_callback_ref;
            else if (event.type == "mouse_up") callback_ref = g_signal_mouse_up_callback_ref;
            else if (event.type == "mouse_wheel") callback_ref = g_signal_mouse_wheel_callback_ref;
            signal_invoke_input_callback(L, callback_ref, event);
        }
    }

    static void signal_clear_input_callbacks(lua_State* L) {
        if (L) {
            int* refs[] = {
                &g_signal_keyboard_callback_ref,
                &g_signal_mouse_move_callback_ref,
                &g_signal_mouse_down_callback_ref,
                &g_signal_mouse_up_callback_ref,
                &g_signal_mouse_wheel_callback_ref
            };
            for (int* ref : refs) {
                if (*ref != LUA_NOREF && *ref != LUA_REFNIL) luaL_unref(L, LUA_REGISTRYINDEX, *ref);
                *ref = LUA_NOREF;
            }
        }
        g_signal_input_callback_mask.store(0, std::memory_order_release);
        std::lock_guard<std::mutex> lock(g_signal_input_mutex);
        g_signal_input_queue.clear();
    }

    static int l_signal_push_frame(lua_State* L) {
        size_t size = 0;
        const char* bytes = luaL_checklstring(L, 1, &size);
        std::string content_type = lua_isstring(L, 2) ? lua_tostring(L, 2) : "image/jpeg";
        if (size == 0 || size > signal_frames::limit)
            return luaL_error(L, "signal.push_frame: frame must be between 1 byte and 8 MiB");
        if (content_type != "image/jpeg" && content_type != "image/png")
            return luaL_error(L, "signal.push_frame: only image/jpeg and image/png are supported");
        lua_pushnumber(L, (lua_Number)signal_frames::push(bytes, size, content_type));
        return 1;
    }

    static bool signal_require_main_thread(lua_State* L, const char* function_name) {
        if (mt_on_main_thread()) return true;
        luaL_error(L, "%s must be called on the Unity main thread; wrap it in main_thread(function() ... end)", function_name ? function_name : "Signal camera API");
        return false;
    }

    static int l_signal_cameras(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.cameras")) return 0;
        bool include_inactive = lua_gettop(L) < 1 || !lua_isboolean(L, 1) || lua_toboolean(L, 1);
        auto cameras = signal_get_cameras(include_inactive, false);
        lua_createtable(L, (int)cameras.size(), 0);
        int index = 1;
        for (const auto& camera : cameras) {
            if (!camera.camera || !camera.camera->IsValid()) continue;
            signal_push_camera(L, camera);
            lua_rawseti(L, -2, index++);
        }
        return 1;
    }

    static int l_signal_camera_diagnostics(lua_State* L) {
        signal_camera_scan_diagnostics diagnostics;
        {
            std::lock_guard<std::mutex> lock(g_signal_camera_diagnostics_mutex);
            diagnostics = g_signal_camera_diagnostics;
        }
        lua_createtable(L, 0, 14);
        lua_pushboolean(L, diagnostics.camera_class_valid);
        lua_setfield(L, -2, "camera_class_valid");
        lua_pushinteger(L, diagnostics.main_camera_id);
        lua_setfield(L, -2, "main_camera_id");
        lua_pushinteger(L, diagnostics.all_cameras_count);
        lua_setfield(L, -2, "all_cameras_count");
        lua_pushboolean(L, diagnostics.all_cameras_array_valid);
        lua_setfield(L, -2, "all_cameras_array_valid");
        lua_pushinteger(L, diagnostics.all_cameras_array_count);
        lua_setfield(L, -2, "all_cameras_array_count");
        lua_pushboolean(L, diagnostics.find_objects_array_valid);
        lua_setfield(L, -2, "find_objects_array_valid");
        lua_pushinteger(L, diagnostics.find_objects_array_count);
        lua_setfield(L, -2, "find_objects_array_count");
        lua_pushboolean(L, diagnostics.resources_array_valid);
        lua_setfield(L, -2, "resources_array_valid");
        lua_pushinteger(L, diagnostics.resources_array_count);
        lua_setfield(L, -2, "resources_array_count");
        lua_pushinteger(L, diagnostics.accepted);
        lua_setfield(L, -2, "accepted");
        lua_pushinteger(L, diagnostics.rejected_invalid);
        lua_setfield(L, -2, "rejected_invalid");
        lua_pushinteger(L, diagnostics.rejected_game_object);
        lua_setfield(L, -2, "rejected_game_object");
        lua_pushinteger(L, diagnostics.rejected_scene);
        lua_setfield(L, -2, "rejected_scene");
        lua_pushinteger(L, diagnostics.rejected_instance_id);
        lua_setfield(L, -2, "rejected_instance_id");
        return 1;
    }

    static int l_signal_refresh_cameras(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.refresh_cameras")) return 0;
        bool include_inactive = lua_gettop(L) < 1 || !lua_isboolean(L, 1) || lua_toboolean(L, 1);
        auto cameras = signal_get_cameras(include_inactive, true);
        lua_createtable(L, (int)cameras.size(), 0);
        int index = 1;
        for (const auto& camera : cameras) {
            if (!camera.camera || !camera.camera->IsValid()) continue;
            signal_push_camera(L, camera);
            lua_rawseti(L, -2, index++);
        }
        return 1;
    }

    static int l_signal_select_camera(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.select_camera")) return 0;
        if (lua_gettop(L) < 1) return luaL_error(L, "signal.select_camera expects a camera instance id or UnityEngine.Camera object");
        signal_camera_entry selected;
        if (auto* reference = (lua_ref*)test_udata(L, 1, mt_ref)) {
            if (!ref_is_valid(reference) || !reference->inst) return luaL_error(L, "signal.select_camera received an invalid Unity object");
            if (!signal_is_camera_reference(reference)) return luaL_error(L, "signal.select_camera expects a UnityEngine.Camera or Camera subclass object");
            auto* camera = reinterpret_cast<BNM::UnityEngine::Camera*>(reference->inst);
            if (!signal_make_camera_entry(camera, selected)) return luaL_error(L, "the supplied Unity Camera is no longer valid");
        } else if (lua_isnumber(L, 1)) {
            int id = (int)lua_tonumber(L, 1);
            auto cameras = signal_get_cameras(true, false);
            auto found = std::find_if(cameras.begin(), cameras.end(), [&](const signal_camera_entry& camera) { return camera.id == id && camera.camera && camera.camera->IsValid(); });
            if (found == cameras.end()) {
                cameras = signal_get_cameras(true, true);
                found = std::find_if(cameras.begin(), cameras.end(), [&](const signal_camera_entry& camera) { return camera.id == id && camera.camera && camera.camera->IsValid(); });
            }
            if (found == cameras.end()) return luaL_error(L, "camera id %d was not found in a loaded Unity scene; pass the Camera object directly to avoid enumeration", id);
            selected = *found;
        } else {
            return luaL_error(L, "signal.select_camera expects a camera instance id or UnityEngine.Camera object");
        }
        if (g_signal_capture_object) signal_camera_stop_native();
        if (g_signal_selected_camera_handle) free_handle(g_signal_selected_camera_handle);
        g_signal_selected_camera = selected.camera;
        g_signal_selected_camera_handle = new_handle((Il2CppObject*)selected.camera);
        g_signal_selected_camera_id = selected.id;
        signal_push_camera(L, selected);
        return 1;
    }

    static int l_signal_selected_camera(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.selected_camera")) return 0;
        signal_camera_entry selected;
        if (!signal_make_camera_entry(g_signal_selected_camera, selected)) {
            g_signal_selected_camera = nullptr;
            g_signal_selected_camera_id = 0;
            if (g_signal_selected_camera_handle) free_handle(g_signal_selected_camera_handle);
            g_signal_selected_camera_handle = 0;
            lua_pushnil(L);
            return 1;
        }
        g_signal_selected_camera_id = selected.id;
        signal_push_camera(L, selected);
        return 1;
    }

    static int l_signal_set_codec(lua_State* L) {
        static const char* const names[] = {"h264", "h265", nullptr};
        signal_capture::set_hevc(luaL_checkoption(L, 1, "h264", names) == 1);
        return 0;
    }

    static bool signal_is_render_texture_reference(const lua_ref* reference) {
        if (!reference || !reference->klass || !class_metadata_readable(reference->klass)) return false;
        auto render_texture_class = BNM::Class("UnityEngine", "RenderTexture");
        if (!render_texture_class.IsValid() || !render_texture_class.GetClass()) return false;
        for (BNM::Class current(reference->klass); current.IsValid() && current.GetClass(); current = current.GetParent()) {
            if (current.GetClass() == render_texture_class.GetClass()) return true;
        }
        return false;
    }

    static bool signal_supports_async_gpu_readback() {
        static auto supports_async_readback = BNM::Class("UnityEngine", "SystemInfo").GetMethod("get_supportsAsyncGPUReadback", 0).cast<bool>();
        static auto texture_class = BNM::Class("UnityEngine", "Texture");
        static auto texture_format_class = BNM::Class("UnityEngine", "TextureFormat");
        static auto request_class = BNM::Class("UnityEngine.Rendering", "AsyncGPUReadbackRequest");
        if (!supports_async_readback.IsValid() || !texture_class.IsValid() || !texture_format_class.IsValid() || !request_class.IsValid()) return false;
        static auto action_class = BNM::Class("System", "Action`1").GetGeneric({request_class.GetCompileTimeClass()});
        if (!action_class.IsValid()) return false;
        static auto request_readback = BNM::Class("UnityEngine.Rendering", "AsyncGPUReadback").GetMethod("Request", {
                texture_class.GetCompileTimeClass(),
                BNM::Defaults::Get<int>(),
                texture_format_class.GetCompileTimeClass(),
                action_class.GetCompileTimeClass()
        }).cast<signal_async_gpu_readback_request>();
        if (!request_readback.IsValid()) return false;
        try {
            return supports_async_readback();
        } catch (...) {
            return false;
        }
    }

    static int l_signal_start_render_texture_encoder(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.start_render_texture_encoder")) return 0;
        auto* reference = (lua_ref*)test_udata(L, 1, mt_ref);
        if (!reference || !ref_is_valid(reference) || !reference->inst || !signal_is_render_texture_reference(reference))
            return luaL_error(L, "signal.start_render_texture_encoder expects a valid UnityEngine.RenderTexture object");
        int width = lua_gettop(L) >= 2 && lua_isnumber(L, 2) ? (int)lua_tointeger(L, 2) : 960;
        int height = lua_gettop(L) >= 3 && lua_isnumber(L, 3) ? (int)lua_tointeger(L, 3) : 540;
        int fps = lua_gettop(L) >= 4 && lua_isnumber(L, 4) ? (int)lua_tointeger(L, 4) : 30;
        int bitrate = lua_gettop(L) >= 5 && lua_isnumber(L, 5) ? (int)lua_tointeger(L, 5) : 4000000;
        width = std::max(320, std::min(1920, width)) & ~1;
        height = std::max(180, std::min(1080, height)) & ~1;
        fps = std::max(5, std::min(60, fps));
        bitrate = std::max(1000000, std::min(30000000, bitrate));
        auto* render_texture = reinterpret_cast<BNM::UnityEngine::RenderTexture*>(reference->inst);
        if (!render_texture->IsValid()) return luaL_error(L, "the supplied RenderTexture is no longer valid");
        if (g_signal_async_readback_pending.load(std::memory_order_acquire))
            return luaL_error(L, "the previous Unity GPU readback is still completing; retry after one frame");
        const int graphics_api = BNM::UnityEngine::SystemInfo::GetGraphicsDeviceType();
        const bool use_async_readback = graphics_api != 11 && signal_supports_async_gpu_readback();
        std::string error;
        if (graphics_api == 11) {
            void* native_texture = nullptr;
            try {
                native_texture = render_texture->GetNativeTexturePtr();
            } catch (...) {
                return luaL_error(L, "Unity RenderTexture.GetNativeTexturePtr failed");
            }
            uintptr_t native_handle = reinterpret_cast<uintptr_t>(native_texture);
            if (native_handle == 0 || native_handle > 0xFFFFFFFFu)
                return luaL_error(L, "Unity did not return a valid OpenGL ES texture name for the RenderTexture");
            if (!signal_capture::start_texture(static_cast<uint32_t>(native_handle), width, height, width, height, fps, bitrate, error))
                return luaL_error(L, "Signal H.265 texture encoder start failed: %s", error.c_str());
            lua_pushstring(L, "texture");
            return 1;
        }
        if (!signal_capture::start_buffer(width, height, fps, bitrate, error))
            return luaL_error(L, "Signal H.265 buffer encoder start failed: %s", error.c_str());
        if (use_async_readback) {
            auto texture_handle = new_handle((Il2CppObject*)render_texture);
            if (!texture_handle) {
                signal_capture::stop();
                return luaL_error(L, "could not retain the RenderTexture for asynchronous Signal readback");
            }
            g_signal_manual_readback_texture = render_texture;
            g_signal_manual_readback_texture_handle = texture_handle;
            g_signal_manual_async_readback = true;
            g_signal_capture_width = width;
            g_signal_capture_height = height;
        }
        lua_pushstring(L, use_async_readback ? "async_buffer" : "buffer");
        return 1;
    }

    static int l_signal_request_render_texture_readback(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.request_render_texture_readback")) return 0;
        auto* reference = (lua_ref*)test_udata(L, 1, mt_ref);
        if (!reference || !ref_is_valid(reference) || !reference->inst || !signal_is_render_texture_reference(reference))
            return luaL_error(L, "signal.request_render_texture_readback expects a valid UnityEngine.RenderTexture object");
        auto* render_texture = reinterpret_cast<BNM::UnityEngine::RenderTexture*>(reference->inst);
        if (!g_signal_manual_async_readback || render_texture != g_signal_manual_readback_texture)
            return luaL_error(L, "the RenderTexture must be the source passed to signal.start_render_texture_encoder in async_buffer mode");
        if (!render_texture->IsValid()) return luaL_error(L, "the asynchronous Signal RenderTexture is no longer valid");
        if (!signal_capture::enabled() || !signal_capture::encoder_ready() || !signal_capture::buffer_input_mode()) {
            lua_pushboolean(L, 0);
            return 1;
        }
        if (g_signal_async_readback_pending.load(std::memory_order_acquire)) {
            lua_pushboolean(L, 0);
            return 1;
        }
        if (!signal_issue_async_readback((void*)render_texture, g_signal_capture_width, g_signal_capture_height))
            return luaL_error(L, "could not queue asynchronous Signal RenderTexture readback");
        lua_pushboolean(L, 1);
        return 1;
    }

    static int l_signal_push_rgba(lua_State* L) {
        size_t size = 0;
        const char* bytes = luaL_checklstring(L, 1, &size);
        int width = (int)luaL_checkinteger(L, 2);
        int height = (int)luaL_checkinteger(L, 3);
        if (width < 2 || height < 2 || width > 1920 || height > 1080 || (width & 1) || (height & 1))
            return luaL_error(L, "signal.push_rgba expects even dimensions between 2x2 and 1920x1080");
        const size_t expected = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
        if (size != expected)
            return luaL_error(L, "signal.push_rgba expected %zu RGBA bytes, received %zu", expected, size);
        const bool submitted = signal_capture::submit_rgba(reinterpret_cast<const uint8_t*>(bytes), size, width, height, true);
        lua_pushboolean(L, submitted);
        return 1;
    }

    static int l_signal_start_camera(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.start_camera")) return 0;
        if (!g_signal_selected_camera || !g_signal_selected_camera->IsValid()) return luaL_error(L, "no camera selected; call signal.select_camera(camera_object) or signal.select_camera(camera.id) first");
        int requested_width = lua_gettop(L) >= 1 && lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : 960;
        int requested_height = lua_gettop(L) >= 2 && lua_isnumber(L, 2) ? (int)lua_tonumber(L, 2) : 540;
        int fps = lua_gettop(L) >= 3 && lua_isnumber(L, 3) ? (int)lua_tonumber(L, 3) : 30;
        int bitrate = lua_gettop(L) >= 4 && lua_isnumber(L, 4) ? (int)lua_tonumber(L, 4) : 4000000;
        requested_width = std::max(320, std::min(1920, requested_width)) & ~1;
        requested_height = std::max(180, std::min(1080, requested_height)) & ~1;
        fps = std::max(5, std::min(60, fps));
        bitrate = std::max(1000000, std::min(30000000, bitrate));
        auto* source_camera = g_signal_selected_camera;
        auto* source_object = source_camera->GetGameObject();
        if (!source_object || !source_object->IsValid()) return luaL_error(L, "the selected camera GameObject is no longer valid");
        auto* source_transform = source_camera->GetTransform();
        if (!source_transform || !source_transform->IsValid()) return luaL_error(L, "the selected camera has no valid Transform");
        if (g_signal_capture_object) signal_camera_stop_native();
        if (g_signal_async_readback_pending.load(std::memory_order_acquire)) return luaL_error(L, "the previous Unity GPU readback is still completing; retry after one frame");

        const int graphics_api = BNM::UnityEngine::SystemInfo::GetGraphicsDeviceType();
        const bool use_async = graphics_api != 11 && signal_supports_async_gpu_readback();
        const bool sync_readback = graphics_api != 11 && !use_async;
        if (sync_readback) {
            auto texture_class = BNM::Class("UnityEngine", "Texture2D");
            if (!texture_class.IsValid() || (!texture_class.GetMethod(".ctor", 4).IsValid() && !texture_class.GetMethod(".ctor", 2).IsValid()))
                return luaL_error(L, "Unity Texture2D constructors are unavailable; sync ReadPixels capture cannot start");
        }

        std::vector<std::pair<int, int>> resolutions;
        const float scales[] = {1.0f, 0.75f, 0.5f, 0.3333333f, 0.1666667f};
        for (float scale : scales) {
            int candidate_width = std::max(320, (int)(requested_width * scale) & ~1);
            int candidate_height = std::max(180, (int)(requested_height * scale) & ~1);
            std::pair<int, int> candidate{candidate_width, candidate_height};
            if (std::find(resolutions.begin(), resolutions.end(), candidate) == resolutions.end()) resolutions.push_back(candidate);
        }
        resolutions.emplace_back(320, 180);

        auto* capture_object = BNM::UnityEngine::GameObject::Create("BNMExplorer Signal Camera");
        if (!capture_object || !capture_object->IsValid()) return luaL_error(L, "could not create the Signal capture GameObject");
        capture_object->SetActive(false);
        capture_object->SetHideFlags(BNM::UnityEngine::HideFlags::HideAndDontSave);
        auto* capture_component = capture_object->AddComponent("Camera", "UnityEngine");
        auto* capture_camera = static_cast<BNM::UnityEngine::Camera*>(capture_component);
        if (!capture_camera || !capture_camera->IsValid()) {
            BNM::UnityEngine::Object::Destroy(capture_object);
            return luaL_error(L, "could not add UnityEngine.Camera to the Signal capture GameObject");
        }
        auto* capture_transform = capture_object->GetTransform();
        if (!capture_transform || !capture_transform->IsValid()) {
            BNM::UnityEngine::Object::Destroy(capture_object);
            return luaL_error(L, "could not create a valid Transform for the Signal capture camera");
        }
        capture_transform->SetParent(source_transform, false);
        capture_transform->SetLocalPosition(BNM::Structures::Unity::Vector3(0.0f, 0.0f, 0.0f));
        capture_transform->SetLocalRotation(BNM::Structures::Unity::Quaternion());
        signal_copy_camera_settings(capture_camera, source_camera);

        BNM::UnityEngine::RenderTexture* capture_texture = nullptr;
        BNM::UnityEngine::Texture2D* readback_texture = nullptr;
        int width = requested_width;
        int height = requested_height;
        std::string allocation_error;
        for (const auto& candidate : resolutions) {
            width = candidate.first;
            height = candidate.second;
            BNM::UnityEngine::RenderTexture* candidate_render_texture = nullptr;
            BNM::UnityEngine::Texture2D* candidate_readback_texture = nullptr;
            try {
                candidate_render_texture = BNM::UnityEngine::RenderTexture::Create(width, height, 24);
                if (!candidate_render_texture || !candidate_render_texture->IsValid() || !candidate_render_texture->Create()) {
                    allocation_error = "RenderTexture allocation failed";
                    if (candidate_render_texture && candidate_render_texture->IsValid()) {
                        try { candidate_render_texture->Release(); } catch (...) {}
                        BNM::UnityEngine::Object::Destroy(candidate_render_texture);
                    }
                    continue;
                }
                candidate_render_texture->SetHideFlags(BNM::UnityEngine::HideFlags::HideAndDontSave);
                if (sync_readback) {
                    candidate_readback_texture = BNM::UnityEngine::Texture2D::Create(width, height, 4, false);
                    if (!candidate_readback_texture || !candidate_readback_texture->IsValid()) {
                        allocation_error = "ReadPixels Texture2D allocation failed";
                        if (candidate_readback_texture && candidate_readback_texture->IsValid()) BNM::UnityEngine::Object::Destroy(candidate_readback_texture);
                        candidate_render_texture->Release();
                        BNM::UnityEngine::Object::Destroy(candidate_render_texture);
                        continue;
                    }
                    candidate_readback_texture->SetHideFlags(BNM::UnityEngine::HideFlags::HideAndDontSave);
                }
                capture_texture = candidate_render_texture;
                readback_texture = candidate_readback_texture;
                break;
            } catch (const std::exception& error) {
                allocation_error = error.what() ? error.what() : "Unity texture allocation threw an exception";
            } catch (...) {
                allocation_error = "Unity texture allocation failed";
            }
            if (candidate_readback_texture && candidate_readback_texture->IsValid()) BNM::UnityEngine::Object::Destroy(candidate_readback_texture);
            if (candidate_render_texture && candidate_render_texture->IsValid()) {
                candidate_render_texture->Release();
                BNM::UnityEngine::Object::Destroy(candidate_render_texture);
            }
        }
        if (!capture_texture || !capture_texture->IsValid()) {
            BNM::UnityEngine::Object::Destroy(capture_object);
            if (sync_readback)
                return luaL_error(L, "could not allocate Signal RenderTexture/ReadPixels Texture2D down to 320x180: %s", allocation_error.c_str());
            return luaL_error(L, "could not allocate Signal RenderTexture down to 320x180: %s", allocation_error.c_str());
        }
        if (width != requested_width || height != requested_height)
            __android_log_print(ANDROID_LOG_WARN, "BNMExplorer", "Signal capture resolution reduced from %dx%d to %dx%d after allocation failure", requested_width, requested_height, width, height);

        capture_camera->SetTargetTexture(capture_texture);
        capture_camera->SetEnabled(false);
        capture_object->SetActive(true);
        g_signal_capture_object = capture_object;
        g_signal_capture_camera = capture_camera;
        g_signal_capture_texture = capture_texture;
        g_signal_capture_object_handle = new_handle((Il2CppObject*)capture_object);
        g_signal_capture_camera_handle = new_handle((Il2CppObject*)capture_camera);
        g_signal_capture_texture_handle = new_handle((Il2CppObject*)capture_texture);
        g_signal_readback_texture = readback_texture;
        g_signal_readback_texture_handle = readback_texture ? new_handle((Il2CppObject*)readback_texture) : 0;
        g_signal_sync_readback = sync_readback;
        g_signal_capture_width = width;
        g_signal_capture_height = height;
        g_signal_capture_fps = fps;
        g_signal_view_yaw = 0.0f;
        g_signal_view_pitch = 0.0f;
        g_signal_view_world_enabled = false;
        g_signal_view_world_detached = false;
        g_signal_view_world_x = 0.0f;
        g_signal_view_world_y = 0.0f;
        g_signal_view_world_z = 0.0f;
        signal_apply_view_rotation();
        g_signal_last_async_capture = {};
        g_signal_capture_graphics_api = graphics_api;
        std::string error;
        if (graphics_api == 11) {
            capture_camera->SetEnabled(true);
            void* native_texture = capture_texture->GetNativeTexturePtr();
            uintptr_t native_handle = reinterpret_cast<uintptr_t>(native_texture);
            if (native_handle == 0 || native_handle > 0xFFFFFFFFu) {
                signal_camera_stop_native();
                return luaL_error(L, "Unity did not return a valid GLES texture name for the Signal RenderTexture");
            }
            if (!signal_capture::start_texture(static_cast<uint32_t>(native_handle), width, height, width, height, fps, bitrate, error)) {
                signal_camera_stop_native();
                return luaL_error(L, "Signal GLES encoder start failed: %s", error.c_str());
            }
            if (!signal_register_before_render()) {
                signal_camera_stop_native();
                return luaL_error(L, "Could not register Unity Application.onBeforeRender for the GLES camera sync loop");
            }
        } else {
            if (!signal_capture::start_buffer(width, height, fps, bitrate, error)) {
                signal_camera_stop_native();
                return luaL_error(L, "Signal buffer encoder start failed: %s", error.c_str());
            }
            static auto get_current_pipeline = BNM::Class("UnityEngine.Rendering", "GraphicsSettings").GetMethod("get_currentRenderPipeline", 0).cast<void*>();
            if (!get_current_pipeline.IsValid()) {
                signal_camera_stop_native();
                return luaL_error(L, "Unity GraphicsSettings.currentRenderPipeline is unavailable; cannot select the camera render path");
            }
            g_signal_srp_capture_mode = get_current_pipeline() != nullptr;
            if (!signal_register_before_render()) {
                signal_camera_stop_native();
                return luaL_error(L, "Could not register Unity Application.onBeforeRender for the AsyncGPUReadback capture loop");
            }
            if (g_signal_srp_capture_mode && !signal_register_srp_end_camera_rendering()) {
                signal_camera_stop_native();
                return luaL_error(L, "Could not register RenderPipelineManager.endCameraRendering for the active Scriptable Render Pipeline");
            }
            if (g_signal_srp_capture_mode) capture_camera->SetEnabled(true);
        }
        lua_pushboolean(L, 1);
        return 1;
    }

    static int l_signal_set_view_rotation(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.set_view_rotation")) return 0;
        float yaw = (float)luaL_checknumber(L, 1);
        float pitch = (float)luaL_checknumber(L, 2);
        if (!std::isfinite(yaw) || !std::isfinite(pitch)) return luaL_error(L, "signal.set_view_rotation expects finite yaw and pitch values");
        if (!signal_capture::enabled() || !g_signal_capture_object || !g_signal_capture_object->IsValid()) return luaL_error(L, "signal.set_view_rotation requires an active native capture camera");
        g_signal_view_world_enabled = false;
        g_signal_view_yaw = std::remainder(yaw, 360.0f);
        g_signal_view_pitch = std::clamp(pitch, -89.0f, 89.0f);
        signal_apply_view_rotation();
        lua_pushboolean(L, 1);
        return 1;
    }

    static int l_signal_set_view_transform(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.set_view_transform")) return 0;
        float x = (float)luaL_checknumber(L, 1);
        float y = (float)luaL_checknumber(L, 2);
        float z = (float)luaL_checknumber(L, 3);
        float yaw = (float)luaL_checknumber(L, 4);
        float pitch = (float)luaL_checknumber(L, 5);
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(yaw) || !std::isfinite(pitch))
            return luaL_error(L, "signal.set_view_transform expects finite position, yaw, and pitch values");
        if (!signal_capture::enabled() || !g_signal_capture_object || !g_signal_capture_object->IsValid())
            return luaL_error(L, "signal.set_view_transform requires an active native capture camera");
        auto* transform = g_signal_capture_object->GetTransform();
        if (!transform || !transform->IsValid()) return luaL_error(L, "the native capture camera has no valid Transform");
        if (!g_signal_view_world_detached) {
            transform->SetParent(nullptr, true);
            g_signal_view_world_detached = true;
        }
        g_signal_view_world_x = x;
        g_signal_view_world_y = y;
        g_signal_view_world_z = z;
        g_signal_view_yaw = std::remainder(yaw, 360.0f);
        g_signal_view_pitch = std::clamp(pitch, -89.0f, 89.0f);
        g_signal_view_world_enabled = true;
        signal_apply_view_rotation();
        lua_pushboolean(L, 1);
        return 1;
    }

    static int l_signal_reset_view(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.reset_view")) return 0;
        signal_reset_view_rotation();
        lua_pushboolean(L, 1);
        return 1;
    }

    static int l_signal_stop_camera(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.stop_camera")) return 0;
        signal_camera_stop_native();
        lua_pushboolean(L, 1);
        return 1;
    }

    static int l_signal_camera_status(lua_State* L) {
        if (!signal_require_main_thread(L, "signal.camera_status")) return 0;
        lua_createtable(L, 0, 22);
        lua_pushboolean(L, signal_capture::enabled());
        lua_setfield(L, -2, "running");
        lua_pushinteger(L, g_signal_selected_camera_id);
        lua_setfield(L, -2, "selected_camera_id");
        lua_pushinteger(L, g_signal_capture_width);
        lua_setfield(L, -2, "width");
        lua_pushinteger(L, g_signal_capture_height);
        lua_setfield(L, -2, "height");
        lua_pushinteger(L, g_signal_capture_fps);
        lua_setfield(L, -2, "fps");
        lua_pushboolean(L, g_signal_capture_camera && g_signal_capture_camera->IsValid());
        lua_setfield(L, -2, "capture_camera_valid");
        lua_pushboolean(L, g_signal_capture_texture && g_signal_capture_texture->IsValid());
        lua_setfield(L, -2, "render_texture_valid");
        auto* selected_game_object = g_signal_selected_camera && g_signal_selected_camera->IsValid() ? g_signal_selected_camera->GetGameObject() : nullptr;
        lua_pushboolean(L, selected_game_object && selected_game_object->IsValid());
        lua_setfield(L, -2, "source_camera_valid");
        int graphics_api = BNM::UnityEngine::SystemInfo::GetGraphicsDeviceType();
        lua_pushinteger(L, graphics_api);
        lua_setfield(L, -2, "graphics_api");
        lua_pushinteger(L, g_signal_capture_graphics_api);
        lua_setfield(L, -2, "capture_graphics_api");
        lua_pushstring(L, g_signal_capture_graphics_api == 11 ? "gles3_surface" : g_signal_sync_readback ? (g_signal_srp_capture_mode ? "sync_read_pixels_srp" : "sync_read_pixels_builtin") : (g_signal_capture_graphics_api == 21 ? (g_signal_srp_capture_mode ? "vulkan_async_gpu_readback_srp" : "vulkan_async_gpu_readback_builtin") : (g_signal_capture_graphics_api == 0 ? "none" : (g_signal_srp_capture_mode ? "async_gpu_readback_srp" : "async_gpu_readback_builtin"))));
        lua_setfield(L, -2, "capture_backend");
        lua_pushboolean(L, g_signal_async_readback_pending.load(std::memory_order_acquire));
        lua_setfield(L, -2, "readback_pending");
        lua_pushboolean(L, signal_capture::enabled());
        lua_setfield(L, -2, "capture_enabled");
        lua_pushboolean(L, signal_capture::encoder_ready());
        lua_setfield(L, -2, "encoder_ready");
        lua_pushinteger(L, signal_capture::encoder_state());
        lua_setfield(L, -2, "encoder_state");
        std::string codec = signal_capture::codec_name();
        lua_pushlstring(L, codec.data(), codec.size());
        lua_setfield(L, -2, "codec");
        lua_pushstring(L, signal_capture::buffer_input_mode() ? "yuv420_byte_buffer" : "surface");
        lua_setfield(L, -2, "encoder_input_mode");
        lua_pushinteger(L, (lua_Integer)signal_capture::submitted_input_frames());
        lua_setfield(L, -2, "submitted_input_frames");
        lua_pushinteger(L, (lua_Integer)signal_capture::dropped_input_frames());
        lua_setfield(L, -2, "dropped_input_frames");
        lua_pushinteger(L, (lua_Integer)signal_capture::captured_frames());
        lua_setfield(L, -2, "captured_frames");
        lua_pushboolean(L, signal_capture::hook_installed());
        lua_setfield(L, -2, "hook_installed");
        std::string error = signal_capture::last_error();
        lua_pushlstring(L, error.data(), error.size());
        lua_setfield(L, -2, "error");
        return 1;
    }

    static void register_lua_signal(lua_State* L) {
        lua_newtable(L);
        lua_pushcfunction(L, l_signal_keyboard);
        lua_setfield(L, -2, "keyboard");
        lua_pushcfunction(L, l_signal_mouse_move);
        lua_setfield(L, -2, "mouse_move");
        lua_pushcfunction(L, l_signal_mouse_down);
        lua_setfield(L, -2, "mouse_down");
        lua_pushcfunction(L, l_signal_mouse_up);
        lua_setfield(L, -2, "mouse_up");
        lua_pushcfunction(L, l_signal_mouse_wheel);
        lua_setfield(L, -2, "mouse_wheel");
        lua_pushcfunction(L, l_signal_set_view_rotation);
        lua_setfield(L, -2, "set_view_rotation");
        lua_pushcfunction(L, l_signal_set_view_transform);
        lua_setfield(L, -2, "set_view_transform");
        lua_pushcfunction(L, l_signal_reset_view);
        lua_setfield(L, -2, "reset_view");
        lua_pushcfunction(L, l_signal_push_frame);
        lua_setfield(L, -2, "push_frame");
        lua_pushcfunction(L, l_signal_start_render_texture_encoder);
        lua_setfield(L, -2, "start_render_texture_encoder");
        lua_pushcfunction(L, l_signal_request_render_texture_readback);
        lua_setfield(L, -2, "request_render_texture_readback");
        lua_pushcfunction(L, l_signal_push_rgba);
        lua_setfield(L, -2, "push_rgba");
        lua_pushcfunction(L, l_signal_cameras);
        lua_setfield(L, -2, "cameras");
        lua_pushcfunction(L, l_signal_refresh_cameras);
        lua_setfield(L, -2, "refresh_cameras");
        lua_pushcfunction(L, l_signal_camera_diagnostics);
        lua_setfield(L, -2, "camera_diagnostics");
        lua_pushcfunction(L, l_signal_select_camera);
        lua_setfield(L, -2, "select_camera");
        lua_pushcfunction(L, l_signal_selected_camera);
        lua_setfield(L, -2, "selected_camera");
        lua_pushcfunction(L, l_signal_set_codec);
        lua_setfield(L, -2, "set_codec");
        lua_pushcfunction(L, l_signal_start_camera);
        lua_setfield(L, -2, "start_camera");
        lua_pushcfunction(L, l_signal_stop_camera);
        lua_setfield(L, -2, "stop_camera");
        lua_pushcfunction(L, l_signal_camera_status);
        lua_setfield(L, -2, "camera_status");
        lua_setglobal(L, "signal");
    }

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif