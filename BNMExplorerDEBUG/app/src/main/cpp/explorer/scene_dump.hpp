/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./scene_dump.hpp
             Stream scene field snapshots
*/

#pragma once

struct scene_dump_state {
    std::mutex mtx;
    bool running = false, done = false;
    std::atomic<bool> cancel{false};
    int total = 0, processed = 0;
    size_t bytes = 0;
    std::string error;
    std::shared_ptr<FILE> file;
};

static scene_dump_state g_dump;

static std::string dump_clean_line(std::string text) {
    for (char& c : text) if ((unsigned char)c < 32 || c == '#') c = ' ';
    return text;
}

template<class T>
static std::string dump_scalar(const void* address) {
    T value{};
    return safe_copy_bytes(address, &value, sizeof(value)) ? std::to_string(value) : "skipped unreadable";
}

static std::string dump_field_value(Il2CppObject* object, const FieldInfo& field, size_t size) {
    Il2CppType type{};
    if (!safe_copy_bytes(field.type, &type, sizeof(type))) return "skipped type unavailable";
    if (type.attrs & 0x10) return "skipped static";
    if (field.offset < (int)sizeof(Il2CppObject) || (size_t)field.offset >= size) return "skipped invalid offset";
    auto* address = (uint8_t*)object + field.offset;
    size_t left = size - field.offset;
    switch (type.type) {
        case IL2CPP_TYPE_BOOLEAN: {
            uint8_t value{};
            if (!safe_copy_bytes(address, &value, 1)) return "skipped unreadable";
            return value ? "true" : "false";
        }
        case IL2CPP_TYPE_I1: return dump_scalar<int8_t>(address);
        case IL2CPP_TYPE_U1: return dump_scalar<uint8_t>(address);
        case IL2CPP_TYPE_I2: if (left >= 2) return dump_scalar<int16_t>(address); break;
        case IL2CPP_TYPE_U2: if (left >= 2) return dump_scalar<uint16_t>(address); break;
        case IL2CPP_TYPE_I4: if (left >= 4) return dump_scalar<int32_t>(address); break;
        case IL2CPP_TYPE_U4: if (left >= 4) return dump_scalar<uint32_t>(address); break;
        case IL2CPP_TYPE_I8: if (left >= 8) return dump_scalar<int64_t>(address); break;
        case IL2CPP_TYPE_U8: if (left >= 8) return dump_scalar<uint64_t>(address); break;
        case IL2CPP_TYPE_R4: if (left >= 4) return dump_scalar<float>(address); break;
        case IL2CPP_TYPE_R8: if (left >= 8) return dump_scalar<double>(address); break;
        case IL2CPP_TYPE_STRING: {
            BNM::Structures::Mono::String* value = nullptr;
            if (left < sizeof(value) || !safe_copy_bytes(address, &value, sizeof(value))) break;
            if (!value) return "null";
            std::string text;
            return safe_managed_string_to_utf8(value, text, 192) ? dump_clean_line(text) : "skipped unreadable string";
        }
        case IL2CPP_TYPE_PTR: case IL2CPP_TYPE_FNPTR: case IL2CPP_TYPE_I: case IL2CPP_TYPE_U: return "skipped pointer";
        case IL2CPP_TYPE_SZARRAY: case IL2CPP_TYPE_ARRAY: return "skipped array";
        default: return "skipped reference or complex value";
    }
    return "skipped invalid range";
}

struct dump_frame {
    scene_branch branch;
    int next = 0;
};

struct dump_job {
    journal_scope operation{"dump"};
    std::shared_ptr<FILE> file;
    int scene = 0, processed = 0, total = 0;
    size_t bytes = 0;
    std::vector<dump_frame> stack;
    std::unordered_set<uintptr_t> seen;

    void line(int depth, const std::string& label, const std::string& value) {
        std::string text = std::string(depth * 2, ' ') + dump_clean_line(label) + " # " + value + "\n";
        if (bytes + text.size() > 16000000) throw std::runtime_error("dump stopped at 16 MB");
        if (fwrite(text.data(), 1, text.size(), file.get()) != text.size()) throw std::runtime_error("dump write failed, check free space");
        bytes += text.size();
    }

    std::shared_ptr<lua_scene_gc_handle_guard> pending;
    int pending_depth = 0;
    size_t component_index = 0, component_count = 0;
    int field_index = -1;

    void queue_components(Il2CppObject* go, int depth) {
        const char* reason = nullptr;
        size_t count = 0;
        auto* array = local_components(go,component_system_type(),count,reason);
        if (!array) { line(depth,"components",std::string("skipped ") + reason); return; }
        auto guard = std::make_shared<lua_scene_gc_handle_guard>();
        guard->handle = new_handle(array);
        if (!guard->handle || !BNM::Internal::il2cppMethods.il2cpp_gchandle_get_target) {
            line(depth,"components","skipped GC handle unavailable");
            return;
        }
        if (count > 64) line(depth, "components", "skipped after 64");
        pending = std::move(guard);
        component_count = std::min<size_t>(count,64);
        component_index = 0;
        field_index = -1;
        pending_depth = depth;
    }

    void write_components(std::chrono::steady_clock::time_point deadline) {
        auto* array = BNM::Internal::il2cppMethods.il2cpp_gchandle_get_target(pending->handle);
        if (!array) { line(pending_depth,"components","skipped stale array"); pending.reset(); return; }
        for (; component_index < component_count; ++component_index, field_index = -1) {
            Il2CppObject *obj = nullptr, snapshot{};
            Il2CppClass klass{};
            char name[192]{};
            if (!safe_copy_bytes((uint8_t*)array + offsetof(Il2CppArraySize, vector) + component_index*sizeof(obj), &obj, sizeof(obj))
                || !safe_copy_bytes(obj, &snapshot, sizeof(snapshot)) || !safe_copy_bytes(snapshot.klass, &klass, sizeof(klass))
                || !safe_copy_cstring(klass.name, name, sizeof(name))) { line(pending_depth, "component", "skipped unreadable"); continue; }
            if (field_index < 0) {
                line(pending_depth, name, "component");
                if (klass.field_count > 64) line(pending_depth + 1, "fields", "skipped after 64");
                field_index = 0;
            }
            for (; field_index < klass.field_count && field_index < 64; ++field_index) {
                FieldInfo field{};
                if (!klass.fields || !safe_copy_bytes(klass.fields + field_index, &field, sizeof(field)) || !safe_copy_cstring(field.name, name, sizeof(name)))
                    line(pending_depth + 1, "field", "skipped unreadable");
                else line(pending_depth + 1, name, dump_field_value(obj, field, klass.instance_size));
                if (std::chrono::steady_clock::now() >= deadline) { ++field_index; return; }
            }
            if (std::chrono::steady_clock::now() >= deadline) { ++component_index; field_index = -1; return; }
        }
        pending.reset();
    }

    bool finish(std::string error) {
        if (file && fflush(file.get())) error = "dump flush failed, check free space";
        std::lock_guard lock(g_dump.mtx);
        g_dump.file = file;
        g_dump.error = error;
        g_dump.running = false;
        g_dump.done = true;
        g_dump.processed = processed;
        g_dump.total = total;
        g_dump.bytes = bytes;
        return true;
    }

    bool step() {
        try {
            auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds(1500);
            do {
                if (g_dump.cancel.load()) return finish("cancelled");
                if (pending) { write_components(deadline); continue; }
                if (stack.empty()) {
                    int loaded = scene_loaded_count();
                    if (loaded < 0) return finish("scene count unavailable");
                    if (scene >= loaded)
                        return finish(scene ? "" : "no loaded scenes, try after startup");
                    dump_frame frame;
                    if (!frame.branch.open_roots(scene++)) { line(0, "scene", "skipped roots unavailable"); continue; }
                    total += frame.branch.count;
                    stack.push_back(std::move(frame));
                    continue;
                }
                auto& frame = stack.back();
                if (frame.next >= frame.branch.count) { stack.pop_back(); continue; }
                int depth = (int)stack.size() - 1;
                auto* go = frame.branch.at(frame.next++);
                if (++processed > 100000) return finish("object limit reached");
                if (!go || !seen.insert((uintptr_t)go).second) { line(depth, "object", "skipped stale or cycle"); continue; }
                line(depth, scene_label(go), "GameObject");
                queue_components(go, depth + 1);
                dump_frame next;
                if (depth >= 32) line(depth + 1, "children", "skipped depth limit");
                else if (!next.branch.open_children(go)) line(depth + 1, "children", "skipped unavailable");
                else if (next.branch.count) {
                    total += next.branch.count;
                    stack.push_back(std::move(next));
                }
            } while (std::chrono::steady_clock::now() < deadline);
            std::lock_guard lock(g_dump.mtx);
            g_dump.processed = processed;
            g_dump.total = total;
            g_dump.bytes = bytes;
            return false;
        } catch (const std::exception& e) { return finish(e.what()); }
        catch (...) { return finish("dump interrupted by native exception"); }
    }
};

static void register_dump_routes(httplib::Server& svr) {
    svr.Post("/api/scene/dump/start", +[](const httplib::Request&, httplib::Response& res) {
        {
            std::lock_guard lock(g_dump.mtx);
            if (g_dump.running) { res.status = 409; res.set_content(R"({"error":"Dump already running. Check status."})", "application/json"); return; }
            g_dump.running = true;
            g_dump.cancel.store(false);
            g_dump.done = false;
            g_dump.total = g_dump.processed = 0;
            g_dump.bytes = 0;
            g_dump.file.reset();
            g_dump.error.clear();
        }
        auto job = std::make_shared<dump_job>();
        std::string path = g_ws_base + "/scene-XXXXXX";
        int fd = job->operation.ok ? mkstemp(path.data()) : -1;
        if (fd >= 0) {
            unlink(path.c_str());
            FILE* file = fdopen(fd, "w+b");
            if (file) job->file.reset(file, fclose);
            else close(fd);
        }
        if (!job->file || !mt_post([job]{ return job->step(); }, false)) {
            std::string message = job->file ? "Main thread unavailable. Retry after startup." : "Check recovery and writable storage.";
            job->finish(message);
            res.status = 503;
            res.set_content(nlohmann::json{{"error",message}}.dump(), "application/json");
            return;
        }
        res.set_content(R"({"ok":true})", "application/json");
    });
    svr.Post("/api/scene/dump/cancel", +[](const httplib::Request&, httplib::Response& res) {
        g_dump.cancel.store(true);
        res.set_content(R"({"ok":true})", "application/json");
    });
    svr.Get("/api/scene/dump/status", +[](const httplib::Request&, httplib::Response& res) {
        std::lock_guard lock(g_dump.mtx);
        nlohmann::json status = {{"running",g_dump.running},{"done",g_dump.done},{"total",g_dump.total},
            {"processed",g_dump.processed},{"error",g_dump.error},{"size",g_dump.bytes}};
        res.set_content(status.dump(), "application/json");
    });
    svr.Get("/api/scene/dump/result", +[](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard lock(g_dump.mtx);
        auto file = g_dump.file;
        if (!file) { res.status = 409; res.set_content("Wait for a completed dump.", "text/plain"); return; }
        if (req.get_param_value("download") == "1") res.set_header("Content-Disposition", "attachment; filename=scene_dump.txt");
        size_t length = req.has_param("preview") ? std::min<size_t>(600001,g_dump.bytes) : g_dump.bytes;
        if (!length) { res.set_content("", "text/plain"); return; }
        res.set_content_provider(length, "text/plain; charset=utf-8", [file](size_t offset, size_t size, httplib::DataSink& sink) {
            char buffer[16384];
            auto n = pread(fileno(file.get()), buffer, std::min(sizeof(buffer), size), offset);
            return n > 0 && sink.write(buffer, (size_t)n);
        });
    });
}
