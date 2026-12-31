/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                  ./scene_branch.hpp
            Page roots and direct children
*/

#pragma once

static bool scene_live_game_object(Il2CppObject* go) {
    Il2CppObject snapshot{};
    return safe_copy_bytes(go, &snapshot, sizeof(snapshot)) && class_metadata_readable(snapshot.klass)
        && il2cpp_class_has_base(snapshot.klass, "UnityEngine", "GameObject") && unity_object_alive(go);
}

static Il2CppObject* scene_invoke(MethodBase method, void* instance, void** args, bool* completed) {
    if (completed) *completed = false;
    auto invoke = BNM::Internal::il2cppMethods.il2cpp_runtime_invoke;
    if (!invoke || !method.IsValid() || !method_has_pointer(method)) return nullptr;
    auto* info = method.GetInfo();
    if (!info || !info->invoker_method || info->parameters_count != (args ? 1 : 0) || bool(info->flags & 0x10) != (instance == nullptr)) return nullptr;
    Il2CppException* error = nullptr;
    auto* value = static_cast<Il2CppObject*>(invoke(info, instance, args, &error));
    if (completed) *completed = !error;
    if (error || !value) return nullptr;
    Il2CppObject header{};
    if (!safe_copy_bytes(value, &header, sizeof(header)) || !class_metadata_readable(header.klass)) return nullptr;
    return value;
}

static Il2CppObject* scene_invoke(MethodBase method, void* instance, void** args) {
    return scene_invoke(method, instance, args, nullptr);
}

static void* scene_payload(Il2CppObject* box) {
    return box ? reinterpret_cast<uint8_t*>(box) + sizeof(Il2CppObject) : nullptr;
}

static bool scene_register_inspected_game_object(Il2CppObject* go) {
    if (!scene_live_game_object(go)) return false;
    const auto address = reinterpret_cast<uintptr_t>(go);
    if (scene_registry_contains(address)) return true;
    auto get_scene = Class("UnityEngine", "GameObject").GetMethod("get_scene", 0);
    auto loaded = Class("UnityEngine.SceneManagement", "Scene").GetMethod("get_isLoaded", 0);
    auto* box = scene_invoke(get_scene, go, nullptr);
    if (!box) return false;
    auto* state = scene_invoke(loaded, scene_payload(box), nullptr);
    uint8_t ready = 0;
    if (!state || !safe_copy_bytes(reinterpret_cast<uint8_t*>(state) + sizeof(Il2CppObject), &ready, sizeof(ready)) || !ready) return false;
    std::lock_guard lock(g_scene_registry_mutex);
    if (g_scene_registry.size() >= 250000 && !g_scene_registry.count(address)) return false;
    g_scene_registry.insert(address);
    g_scene_registry_ready = true;
    return true;
}

static bool scene_scalar(MethodBase method, void** args, int& value) {
    auto* box = scene_invoke(method, nullptr, args);
    return box && safe_copy_bytes(reinterpret_cast<uint8_t*>(box) + sizeof(Il2CppObject), &value, sizeof(value));
}

static int scene_loaded_count() {
    static auto method = Class("UnityEngine.SceneManagement", "SceneManager").GetMethod("get_sceneCount", 0);
    int count = 0;
    return scene_scalar(method, nullptr, count) && count >= 0 && count <= 65536 ? count : -1;
}

static int scene_child_count(Il2CppObject* transform) {
    if (!unity_object_alive(transform)) return -1;
    static auto length = Class("UnityEngine", "Transform").GetMethod("get_childCount", 0);
    auto* box = scene_invoke(length, transform, nullptr);
    int count = 0;
    if (!box || !safe_copy_bytes(reinterpret_cast<uint8_t*>(box) + sizeof(Il2CppObject), &count, sizeof(count))) return -1;
    return count >= 0 && count <= 250000 ? count : -1;
}

static Il2CppObject* scene_transform(Il2CppObject* go) {
    static auto transform = Class("UnityEngine", "GameObject").GetMethod("get_transform", 0);
    return scene_invoke(transform, go, nullptr);
}

struct scene_branch {
    std::shared_ptr<lua_scene_gc_handle_guard> owner;
    int count = 0;
    bool roots = false;
    MethodBase list_item{};

    bool bind(Il2CppObject* object) {
        owner = std::make_shared<lua_scene_gc_handle_guard>();
        owner->handle = new_handle(object);
        return owner->handle && BNM::Internal::il2cppMethods.il2cpp_gchandle_get_target;
    }

    bool open_roots(int index, bool trace = false) {
        roots = true;
        static auto get_scene = Class("UnityEngine.SceneManagement", "SceneManager").GetMethod("GetSceneAt", 1);
        static auto loaded = Class("UnityEngine.SceneManagement", "Scene").GetMethod("get_isLoaded", 0);
        static auto get_roots = Class("UnityEngine.SceneManagement", "Scene").GetMethod("GetRootGameObjects", 0);
        void* args[] = {&index};
        auto* boxed_scene = scene_invoke(get_scene, nullptr, args);
        if (!boxed_scene) return false;
        auto* scene = scene_payload(boxed_scene);
        auto* state = scene_invoke(loaded, scene, nullptr);
        uint8_t ready = 0;
        if (!state || !safe_copy_bytes(reinterpret_cast<uint8_t*>(state) + sizeof(Il2CppObject), &ready, 1) || !ready) return false;
        if (trace) LOGI("Web: requesting roots");
        auto* array = scene_invoke(get_roots, scene, nullptr);
        if (!array) {
            static auto fill = Class("UnityEngine.SceneManagement", "Scene").GetMethod("GetRootGameObjects", 1);
            auto allocate = BNM::Internal::il2cppMethods.il2cpp_object_new;
            if (!allocate || !fill.IsValid() || !method_has_pointer(fill)) return false;
            auto* argument = bnm_method_parameter_type(fill.GetInfo(), 0);
            if (!argument) return false;
            Class list_type(argument);
            auto* klass = list_type.GetClass();
            if (!class_metadata_readable(klass)) return false;
            auto ctor = list_type.GetMethod(".ctor", 0);
            auto size = list_type.GetMethod("get_Count", 0);
            list_item = list_type.GetMethod("get_Item", 1);
            if (!ctor.IsValid() || !size.IsValid() || !list_item.IsValid() || !method_has_pointer(list_item)) return false;
            auto* list = allocate(klass);
            if (!list || !bind(list)) return false;
            bool completed = false;
            scene_invoke(ctor, list, nullptr, &completed);
            if (!completed) return false;
            void* targets[] = {list};
            scene_invoke(fill, scene, targets, &completed);
            if (!completed) return false;
            auto* total = scene_invoke(size, list, nullptr);
            return total && safe_copy_bytes(reinterpret_cast<uint8_t*>(total) + sizeof(Il2CppObject), &count, sizeof(count))
                && count >= 0 && count <= 250000;
        }
        il2cpp_array_size_t length = 0;
        if (!safe_copy_bytes((uint8_t*)array + offsetof(Il2CppArray, max_length), &length, sizeof(length))
            || length > 250000 || !bind(array)) return false;
        count = (int)length;
        return true;
    }

    bool open_children(Il2CppObject* go) {
        roots = false;
        if (!scene_live_game_object(go)) return false;
        auto* t = scene_transform(go);
        count = scene_child_count(t);
        return count >= 0 && bind(t);
    }

    Il2CppObject* at(int index) const {
        if (!owner || index < 0 || index >= count) return nullptr;
        auto* source = BNM::Internal::il2cppMethods.il2cpp_gchandle_get_target(owner->handle);
        if (!source) return nullptr;
        Il2CppObject* go = nullptr;
        if (roots && list_item.IsValid()) {
            void* args[] = {&index};
            go = scene_invoke(list_item, source, args);
        } else if (roots) {
            auto* slot = (uint8_t*)source + offsetof(Il2CppArraySize, vector) + index * sizeof(void*);
            if (!safe_copy_bytes(slot, &go, sizeof(go))) return nullptr;
        } else {
            static auto child = Class("UnityEngine", "Transform").GetMethod("GetChild", 1);
            static auto object = Class("UnityEngine", "Component").GetMethod("get_gameObject", 0);
            if (index >= scene_child_count(source)) return nullptr;
            void* args[] = {&index};
            auto* t = scene_invoke(child, source, args);
            if (unity_object_alive(t)) go = scene_invoke(object, t, nullptr);
        }
        return scene_live_game_object(go) ? go : nullptr;
    }
};

static std::string scene_label(Il2CppObject* go) {
    static Method<BNM::Structures::Mono::String*> name(Class("UnityEngine", "Object").GetMethod("get_name", 0));
    std::string value;
    auto* text = reinterpret_cast<BNM::Structures::Mono::String*>(scene_invoke(name, go, nullptr));
    if (text && safe_managed_string_to_utf8(text, value, 192)) return value;
    return "unnamed";
}

static std::string scene_hex(uintptr_t address) {
    char text[24];
    snprintf(text, sizeof(text), "%llx", (unsigned long long)address);
    return text;
}

static std::string scene_page(uintptr_t parent, int cursor, int scene_index) {

    auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds(1500);
    int scenes = parent ? 1 : scene_loaded_count();
    nlohmann::json result = {{"nodes",nlohmann::json::array()},{"next",nullptr}};
    if (!parent && !cursor) LOGI("Web: scene count %d", scenes);
    if (!parent && scenes <= 0) return R"({"error":"No loaded scenes. Retry after startup or use Full."})";
    if (scene_index >= scenes) return result.dump();
    scene_branch branch;
    if (parent) {
        if (!scene_registry_contains(parent) || !branch.open_children((Il2CppObject*)parent))
            return R"({"error":"Parent is stale. Reload the hierarchy."})";
    } else if (!branch.open_roots(scene_index, cursor == 0)) return R"({"error":"Root enumeration unavailable. Use Full.","fallback":"full"})";
    if (!parent && !cursor) LOGI("Web: root array ready count=%d", branch.count);
    static Method<bool> active(Class("UnityEngine", "GameObject").GetMethod("get_activeSelf", 0));
    int end = std::min(branch.count, cursor + 128);
    uintptr_t page_addresses[128];
    size_t used=0;
    while (cursor < end) {
        auto* go = branch.at(cursor++);
        if (go) {
            int count = scene_child_count(scene_transform(go));
            bool expands = count > 0;
            uint8_t enabled = 0;
            auto* state = scene_invoke(active, go, nullptr);
            if (state) safe_copy_bytes(reinterpret_cast<uint8_t*>(state) + sizeof(Il2CppObject), &enabled, 1);
            auto address = (uintptr_t)go;
            result["nodes"].push_back({{"addr",scene_hex(address)},{"parent",scene_hex(parent)},{"name",scene_label(go)},
                {"active",enabled != 0},{"expand",expands},{"count",expands ? count : 0},{"scene",scene_index}});
            page_addresses[used++]=address;
        }
        if (std::chrono::steady_clock::now() >= deadline) break;
    }
    if (used) {
        std::lock_guard lock(g_scene_registry_mutex);
        for(size_t i=0;i<used;++i) {
            if (g_scene_registry.size() >= 250000 && !g_scene_registry.count(page_addresses[i]))
                return R"({"error":"Scene registry full. Reload using Full."})";
            g_scene_registry.insert(page_addresses[i]);
        }
        g_scene_registry_ready=true;
    }
    if (cursor < branch.count) result["next"] = {{"cursor",cursor},{"scene",scene_index}};
    else if (++scene_index < scenes) result["next"] = {{"cursor",0},{"scene",scene_index}};
    return result.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

static void register_branch_routes(httplib::Server& server) {
    server.Get("/api/scene/branch", +[](const httplib::Request& req, httplib::Response& res) {
        auto number = [&](const char* key, int base, uint64_t max) {
            auto text = req.get_param_value(key);
            if (text.empty()) return 0ULL;
            char* end = nullptr;
            errno = 0;
            auto value = strtoull(text.c_str(), &end, base);
            if (errno || end != text.c_str() + text.size() || value > max || text.front() == '-') throw std::invalid_argument(key);
            return value;
        };
        std::string out;
        try {
            uintptr_t parent = number("parent", 16, UINTPTR_MAX);
            int cursor = (int)number("cursor",10,250000);
            int scene = (int)number("scene",10,65536);
            if (!parent && !cursor) LOGI("Web: scene dispatcher requested");
            if (!mt_install() || !mt_call_string([=]{
                if (!parent && !cursor) LOGI("Web: entering scene enumeration");
                auto page = scene_page(parent,cursor,scene);
                if (!parent && !cursor) LOGI("Web: scene enumeration returned");
                return page;
            },out,4000)) {
                res.status = 503;
                out = R"({"error":"Unity thread unavailable. Check recovery and retry while rendering."})";
            }
        } catch (...) { res.status = 400; out = R"({"error":"Use a hex parent and nonnegative scene and cursor."})"; }
        res.set_header("Cache-Control", "no-store");
        res.set_content(out,"application/json");
    });
}
