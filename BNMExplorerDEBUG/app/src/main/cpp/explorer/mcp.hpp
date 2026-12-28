/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                      ./mcp.hpp
           Dispatch MCP tools over JSON-RPC
*/

#pragma once
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include "json.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

using mcp_json = nlohmann::json;

struct mcp_result {
    bool is_error = false;
    std::string text;
};

struct mcp_prop {
    const char* name;
    const char* type;
    const char* desc;
    bool required;
};

struct mcp_tool {
    std::string name;
    std::string description;
    mcp_json schema;
    bool read_only;
    bool destructive;
    std::function<mcp_result(const mcp_json&)> run;
};

struct mcp_http_reply {
    bool ok = false;
    int status = 0;
    std::string body;
    std::string error;
};

static constexpr size_t mcp_default_max_chars = 60000;

static std::string mcp_dump(const mcp_json& value) {
    return value.dump(-1, ' ', false, mcp_json::error_handler_t::replace);
}

static std::string mcp_arg_string(const mcp_json& args, const char* key, const std::string& fallback = "") {
    if (!args.is_object()) return fallback;
    auto it = args.find(key);
    if (it == args.end() || it->is_null()) return fallback;
    if (it->is_string()) return it->get<std::string>();
    if (it->is_boolean()) return it->get<bool>() ? "true" : "false";
    return it->dump();
}

static bool mcp_arg_bool(const mcp_json& args, const char* key, bool fallback) {
    if (!args.is_object()) return fallback;
    auto it = args.find(key);
    if (it == args.end() || it->is_null()) return fallback;
    if (it->is_boolean()) return it->get<bool>();
    if (it->is_number()) return it->get<double>() != 0.0;
    if (it->is_string()) {
        std::string s = it->get<std::string>();
        return s == "true" || s == "1" || s == "yes" || s == "on";
    }
    return fallback;
}

static long long mcp_arg_int(const mcp_json& args, const char* key, long long fallback) {
    if (!args.is_object()) return fallback;
    auto it = args.find(key);
    if (it == args.end() || it->is_null()) return fallback;
    if (it->is_number()) return (long long)it->get<double>();
    if (it->is_string()) {
        const std::string s = it->get<std::string>();
        char* end = nullptr;
        long long v = strtoll(s.c_str(), &end, 10);
        return end == s.c_str() ? fallback : v;
    }
    return fallback;
}

static bool mcp_has(const mcp_json& args, const char* key) {
    if (!args.is_object()) return false;
    auto it = args.find(key);
    return it != args.end() && !it->is_null();
}

static bool mcp_missing(const mcp_json& args, std::initializer_list<const char*> keys, mcp_result& out) {
    std::string missing;
    for (const char* key : keys) {
        if (!mcp_has(args, key) || (args[key].is_string() && args[key].get<std::string>().empty())) {
            if (!missing.empty()) missing += ", ";
            missing += key;
        }
    }
    if (missing.empty()) return false;
    out = {true, "missing required argument(s): " + missing};
    return true;
}

static std::string mcp_page(const std::string& text, const mcp_json& args) {
    size_t offset = (size_t)std::max<long long>(0, mcp_arg_int(args, "offset", 0));
    size_t limit = (size_t)std::max<long long>(0, mcp_arg_int(args, "max_chars", (long long)mcp_default_max_chars));
    if (offset >= text.size()) return offset == 0 ? text : "[offset " + std::to_string(offset) + " is past the end, total " + std::to_string(text.size()) + " chars]";
    while (offset > 0 && offset < text.size() && (static_cast<unsigned char>(text[offset]) & 0xC0) == 0x80) offset--;
    if (limit == 0 || text.size() - offset <= limit) {
        return offset == 0 ? text : text.substr(offset);
    }
    size_t cut = offset + limit;
    while (cut < text.size() && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) ++cut;
    std::string out = text.substr(offset, cut - offset);
    out += "\n...[truncated: showing chars " + std::to_string(offset) + "-" + std::to_string(cut) + " of " + std::to_string(text.size()) +
           "; call again with offset=" + std::to_string(cut) + " for the next part, or raise max_chars]";
    return out;
}

static mcp_http_reply mcp_http_get(const std::string& path, const httplib::Params& params, int timeout_s) {
    mcp_http_reply out;
    httplib::Client client("127.0.0.1", g_port);
    client.set_connection_timeout(3, 0);
    client.set_read_timeout(timeout_s, 0);
    client.set_write_timeout(10, 0);
    httplib::Result r = client.Get(path, params, httplib::Headers{});
    if (!r) {
        out.error = "loopback request failed (code " + std::to_string((int)r.error()) + ")";
        return out;
    }
    out.ok = true;
    out.status = r->status;
    out.body = r->body;
    return out;
}

static mcp_http_reply mcp_http_post(const std::string& path, const std::string& body, int timeout_s) {
    mcp_http_reply out;
    httplib::Client client("127.0.0.1", g_port);
    client.set_connection_timeout(3, 0);
    client.set_read_timeout(timeout_s, 0);
    client.set_write_timeout(10, 0);
    httplib::Result r = client.Post(path, body, "application/json");
    if (!r) {
        out.error = "loopback request failed (code " + std::to_string((int)r.error()) + ")";
        return out;
    }
    out.ok = true;
    out.status = r->status;
    out.body = r->body;
    return out;
}

static mcp_result mcp_from_reply(const mcp_http_reply& r, const mcp_json& args) {
    if (!r.ok) return {true, r.error};
    bool failed = r.status < 200 || r.status >= 300;
    if (!r.body.empty() && r.body.front() == '{') {
        auto body = mcp_json::parse(r.body, nullptr, false);
        if (body.is_object()) failed |= body.value("stale", false) || (body.contains("ok") && body["ok"] == false)
            || (body.contains("error") && body["error"].is_string() && !body["error"].get<std::string>().empty());
    }
    return {failed, mcp_page(r.body, args)};
}

static mcp_result mcp_get(const std::string& path, const httplib::Params& params, const mcp_json& args, int timeout_s = 60) {
    return mcp_from_reply(mcp_http_get(path, params, timeout_s), args);
}

static mcp_result mcp_post(const std::string& path, const mcp_json& body, const mcp_json& args, int timeout_s = 60) {
    return mcp_from_reply(mcp_http_post(path, mcp_dump(body), timeout_s), args);
}

static std::string mcp_unwrap(const std::string& body, const char* key) {
    mcp_json j = mcp_json::parse(body, nullptr, false);
    if (j.is_object()) {
        auto it = j.find(key);
        if (it != j.end() && it->is_string()) return it->get<std::string>();
    }
    return body;
}

static std::string mcp_lower(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

static std::string mcp_strip_dll(std::string s) {
    s = mcp_lower(s);
    while (!s.empty() && (s.back() == '\r' || s.back() == ' ')) s.pop_back();
    if (s.size() > 4 && s.compare(s.size() - 4, 4, ".dll") == 0) s.resize(s.size() - 4);
    return s;
}

static mcp_result mcp_dump_assemblies(const mcp_json& args) {
    httplib::Params params;
    if (mcp_has(args, "assembly")) params.emplace("include",mcp_arg_string(args,"assembly"));
    if (mcp_arg_bool(args, "advanced", false)) params.emplace("advanced", "1");
    mcp_http_reply r = mcp_http_get("/api/dump", params, 180);
    if (!r.ok) return {true, r.error};
    if (r.status >= 400) return {true, r.body};
    return {false, mcp_page(r.body, args)};
}

static mcp_result mcp_dump_scene(const mcp_json& args) {
    int wait_s = (int)std::max<long long>(1, std::min<long long>(110, mcp_arg_int(args, "wait_seconds", 45)));
    if (!mcp_arg_bool(args, "reuse_last", false) && !mcp_arg_int(args,"offset",0)) {
        mcp_http_reply s = mcp_http_post("/api/scene/dump/start", "{}", 10);
        if (!s.ok) return {true, s.error};
        if (s.status >= 400 && s.status != 409) return {true, s.body};
    }
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(wait_s);
    mcp_json status;
    bool done = false;
    while (std::chrono::steady_clock::now() < deadline) {
        mcp_http_reply st = mcp_http_get("/api/scene/dump/status", {}, 10);
        if (!st.ok) return {true, st.error};
        status = mcp_json::parse(st.body, nullptr, false);
        if (status.is_object()) {
            bool running = status.value("running", false);
            done = status.value("done", false);
            std::string error = status.value("error", std::string());
            if (done && !error.empty()) return {true,"Partial scene dump: " + error + ". Download available rows in the Scene panel."};
            if (done) break;
            if (!running && !error.empty()) return {true, "scene dump failed: " + error};
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    if (!done) {
        return {false, "scene dump still running: " + (status.is_object() ? mcp_dump(status) : std::string("no status")) +
                       "\ncall dump_scene again with reuse_last=true to keep waiting and fetch the result"};
    }
    std::shared_ptr<FILE> file;
    size_t length;
    {
        std::lock_guard lock(g_dump.mtx);
        file = g_dump.file;
        length = g_dump.bytes;
    }
    if (!file) return {true,"No completed dump. Start dump_scene."};
    size_t offset = (size_t)mcp_arg_int(args,"offset",0);
    if (offset > length) return {true,"Offset beyond dump size. Start at zero."};
    size_t limit = std::clamp<size_t>(mcp_arg_int(args,"max_chars",60000),4,262144);
    std::string page(std::min(length - offset, limit + 1),0);
    if (pread(fileno(file.get()),page.data(),page.size(),offset) != (ssize_t)page.size()) return {true,"Dump read failed. Start a new dump."};
    if (page.size() > limit) {
        while (limit && ((unsigned char)page[limit] & 0xC0) == 0x80) --limit;
        page.resize(limit);
        page += "\nContinue with reuse_last=true and offset=" + std::to_string(offset + limit);
    }
    return {false,page};
}

static mcp_result mcp_lua_output(const mcp_http_reply& r, const mcp_json& args) {
    if (!r.ok) return {true, r.error};
    std::string out = mcp_unwrap(r.body, "output");
    bool err = out.rfind("SyntaxError", 0) == 0 || out.rfind("RuntimeError", 0) == 0 || out.rfind("Error:", 0) == 0 || r.status >= 400;
    return {err, mcp_page(out.empty() ? "(no output)" : out, args)};
}

static std::string mcp_vec3(const mcp_json& value) {
    double v[3] = {0, 0, 0};
    if (value.is_array()) {
        for (size_t i = 0; i < 3 && i < value.size(); ++i) if (value[i].is_number()) v[i] = value[i].get<double>();
    } else if (value.is_string()) {
        std::string s = value.get<std::string>();
        float x = 0, y = 0, z = 0;
        if (sscanf(s.c_str(), "[%f,%f,%f]", &x, &y, &z) == 3 || sscanf(s.c_str(), "%f,%f,%f", &x, &y, &z) == 3) {
            v[0] = x; v[1] = y; v[2] = z;
        }
    }
    char buf[128];
    snprintf(buf, sizeof(buf), "[%.9g,%.9g,%.9g]", v[0], v[1], v[2]);
    return buf;
}

static mcp_json mcp_schema(std::initializer_list<mcp_prop> props, bool paged) {
    mcp_json schema = {{"type", "object"}, {"additionalProperties",false}, {"properties", mcp_json::object()}};
    mcp_json required = mcp_json::array();
    for (const auto& p : props) {
        schema["properties"][p.name] = {{"type", p.type}, {"description", p.desc}};
        if (p.required) required.push_back(p.name);
    }
    if (paged) {
        schema["properties"]["max_chars"] = {{"type", "integer"}, {"description", "UTF-8 byte budget (default 60000, 0 = unlimited)"}};
        schema["properties"]["offset"] = {{"type", "integer"}, {"description", "UTF-8 byte offset for continuation"}};
    }
    if (!required.empty()) schema["required"] = required;
    return schema;
}

using mcp_fn = std::function<mcp_result(const mcp_json&)>;

static void mcp_add(std::vector<mcp_tool>& tools, const char* name, const char* desc, std::initializer_list<mcp_prop> props,
                    bool read_only, bool destructive, bool paged, mcp_fn fn) {
    tools.push_back(mcp_tool{name, desc, mcp_schema(props, paged), read_only, destructive, std::move(fn)});
}

static const std::vector<mcp_tool>& mcp_tools() {
    static const auto registry = [] {
    std::vector<mcp_tool> tools;

    for (auto action : {"read", "disasm", "resolve"}) {
        const auto name = std::string("native.") + action;
        mcp_add(tools, name.c_str(), "Inspect a known managed entry in libil2cpp.so. Read only.",
            {{"query", "string", "Class.Method or address", true}}, true, false, true,
            [action](const mcp_json& a) {
                return mcp_get("/api/native", {{"q",mcp_arg_string(a,"query")},{"action",action}}, a);
            });
    }
    mcp_add(tools, "list_assemblies",
        "List all loaded IL2CPP assemblies (Assembly-CSharp, UnityEngine.*, etc). Start here when exploring a game.",
        {}, true, false, true,
        [](const mcp_json& a) { return mcp_get("/api/assemblies", {}, a); });

    mcp_add(tools, "list_classes",
        "List classes of one assembly (namespace, name, flags).",
        {{"assembly", "string", "Assembly name, e.g. Assembly-CSharp", true}}, true, false, true,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"assembly"}, bad)) return bad;
            return mcp_get("/api/classes", {{"a", mcp_arg_string(a, "assembly")}}, a);
        });

    mcp_add(tools, "get_class",
        "Full description of a class: parent, fields (name, type, static, offset), properties, methods with signatures and addresses. Use it to analyze game logic and find what to read, write or call.",
        {{"assembly", "string", "Assembly name, e.g. Assembly-CSharp", true},
         {"namespace", "string", "Namespace, empty string for global namespace", false},
         {"class", "string", "Class name", true}}, true, false, true,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"assembly", "class"}, bad)) return bad;
            return mcp_get("/api/class", {{"a", mcp_arg_string(a, "assembly")}, {"ns", mcp_arg_string(a, "namespace")}, {"n", mcp_arg_string(a, "class")}}, a);
        });

    mcp_add(tools, "search_symbols",
        "Search classes, methods, fields and properties by name across all assemblies. An empty r page can occur during indexing. Pass next_cursor unchanged as cursor until null.",
        {{"query", "string", "Substring, empty lists matching kinds", false},
         {"cursor","string","Opaque next_cursor from the last page",false},
         {"scan_budget","integer","Classes per page, 1 to 4096",false},
         {"budget_ms","integer","Soft deadline per page, 1 to 100 ms",false},
         {"path", "string", "Scope: assembly/namespace/class, partial names allowed", false},
         {"kinds", "string", "Optional comma list of: class,method,field,property", false},
         {"limit", "integer", "Max hits, 1-2000 (default 400)", false}}, true, false, true,
        [](const mcp_json& a) {
            mcp_result bad;

            httplib::Params p = {{"q", mcp_arg_string(a, "query")}, {"path", mcp_arg_string(a, "path")}, {"kinds", mcp_arg_string(a, "kinds")}};
            if (mcp_has(a, "limit")) p.emplace("limit", std::to_string(mcp_arg_int(a, "limit", 400)));
            for (auto key : {"cursor","scan_budget","budget_ms"}) if (mcp_has(a,key)) p.emplace(key,mcp_arg_string(a,key));
            return mcp_get("/api/search", p, a);
        });

    mcp_add(tools, "dump_assemblies_cs",
        "Dump game assemblies as C#-like source: classes, fields, properties, method signatures and native method pseudocode. Advanced mode also reads current static and reachable singleton/player object fields plus cached live component snapshots; it is slower and requires the Unity main thread.",
        {{"assembly", "string", "Optional assembly name, e.g. Assembly-CSharp or Assembly-CSharp.dll", false},
         {"advanced", "boolean", "Include runtime field snapshots and method pseudocode (default false)", false}}, true, false, true,
        [](const mcp_json& a) { return mcp_dump_assemblies(a); });

    mcp_add(tools, "find_instances",
        "Find live instances of a type anywhere in memory by type name; returns object addresses you can pass to inspect_object.",
        {{"type", "string", "Type or class name", true}}, true, false, true,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"type"}, bad)) return bad;
            return mcp_get("/api/find_instances", {{"type", mcp_arg_string(a, "type")}}, a);
        });

    mcp_add(tools, "list_instances",
        "List live instances of an exact class (MonoBehaviours/ScriptableObjects) with addresses.",
        {{"assembly", "string", "Assembly name", true}, {"namespace", "string", "Namespace (may be empty)", false}, {"class", "string", "Class name", true}}, true, false, true,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"assembly", "class"}, bad)) return bad;
            return mcp_get("/api/instances", {{"a", mcp_arg_string(a, "assembly")}, {"ns", mcp_arg_string(a, "namespace")}, {"n", mcp_arg_string(a, "class")}}, a);
        });

    mcp_add(tools, "inspect_object",
        "Read an object summary, bounded field values and property metadata. Check truncated before interpreting missing members.",
        {{"addr", "string", "Hex address of the object, e.g. 0x7a1234abcd", true}}, true, false, true,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr"}, bad)) return bad;
            return mcp_get("/api/object/info", {{"addr", mcp_arg_string(a, "addr")},{"fields","1"}}, a);
        });

    mcp_add(tools, "read_collection",
        "Read the elements of a List, array or Dictionary object by address.",
        {{"addr", "string", "Hex address of the collection object", true}}, true, false, true,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr"}, bad)) return bad;
            return mcp_get("/api/collection", {{"addr", mcp_arg_string(a, "addr")}}, a);
        });

    mcp_add(tools, "scene_hierarchy",
        "Live scene hierarchy: all GameObjects with addresses, parents, active state.",
        {}, true, false, true,
        [](const mcp_json& a) { return mcp_get("/api/scene", {}, a, 30); });

    mcp_add(tools, "scene_branch", "Page root objects or direct children. Pass both values in next to continue.",
        {{"parent","string","Hex parent address, 0 for roots",false},{"scene","integer","Scene index",false},{"cursor","integer","Child index",false}},true,false,true,
        [](const mcp_json& a){return mcp_get("/api/scene/branch",{{"parent",mcp_arg_string(a,"parent","0")},{"scene",mcp_arg_string(a,"scene","0")},{"cursor",mcp_arg_string(a,"cursor","0")}},a,8);});
    mcp_add(tools, "dump_cancel", "Cancel the running scene dump.", {},false,false,false,
        [](const mcp_json& a){return mcp_post("/api/scene/dump/cancel",mcp_json::object(),a,5);});

    mcp_add(tools, "inspect_gameobject",
        "Inspect a GameObject: its components (including Transform) and their fields and properties with values and addresses.",
        {{"addr", "string", "Hex address of the GameObject from scene_hierarchy", true}}, true, false, true,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr"}, bad)) return bad;
            return mcp_get("/api/scene/inspect", {{"addr", mcp_arg_string(a, "addr")}}, a, 30);
        });

    mcp_add(tools, "dump_scene",
        "Dump the whole scene as a text tree: GameObjects -> components -> fields (name # value). Runs in the background and is awaited up to wait_seconds.",
        {{"wait_seconds", "integer", "How long to wait for completion (default 45, max 110)", false},
         {"reuse_last", "boolean", "Do not start a new dump; keep waiting for / fetch the last one", false}}, true, false, true,
        [](const mcp_json& a) { return mcp_dump_scene(a); });

    mcp_add(tools, "set_field",
        "Write a field or property value on an object (or a static field). Use the type string exactly as shown by get_class/inspect_object (e.g. System.Single, System.Int32, System.Boolean, UnityEngine.Vector3). The game does not report write failures, so verify with inspect_object afterwards.",
        {{"assembly", "string", "Assembly of the declaring class", true},
         {"namespace", "string", "Namespace of the declaring class (may be empty)", false},
         {"class", "string", "Declaring class name", true},
         {"name", "string", "Field or property name", true},
         {"type", "string", "Field type string", true},
         {"value", "string", "New value as text; vectors as [x,y,z]", true},
         {"addr", "string", "Hex address of the instance (not needed for static)", false},
         {"is_property", "boolean", "True if name is a property", false},
         {"is_static", "boolean", "True for a static field", false}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"assembly", "class", "name", "type", "value"}, bad)) return bad;
            bool is_static = mcp_arg_bool(a, "is_static", false);
            if (!is_static && !mcp_has(a, "addr")) return mcp_result{true, "addr is required for instance fields"};
            mcp_json body = {{"addr", mcp_arg_string(a, "addr")}, {"asm", mcp_arg_string(a, "assembly")}, {"ns", mcp_arg_string(a, "namespace")},
                             {"cls", mcp_arg_string(a, "class")}, {"name", mcp_arg_string(a, "name")}, {"ftype", mcp_arg_string(a, "type")},
                             {"val", mcp_arg_string(a, "value")}, {"isProp", mcp_arg_bool(a, "is_property", false)}, {"isStatic", is_static}};
            mcp_result r = mcp_post("/api/instance/update", body, a);
            if (!r.is_error) r.text += "\n(write request sent; verify the new value with inspect_object)";
            return r;
        });

    mcp_add(tools, "invoke_method",
        "Call a game method. Instance methods need the object address in instance. Arguments are {type, value} pairs; value is text (numbers, true/false, strings, hex addresses for objects). Returns the result value as text.",
        {{"assembly", "string", "Assembly name", true},
         {"namespace", "string", "Namespace (may be empty)", false},
         {"class", "string", "Class name", true},
         {"method", "string", "Method name", true},
         {"is_static", "boolean", "True for static methods", false},
         {"instance", "string", "Hex address of the instance for non-static methods", false},
         {"args", "array", "Arguments: [{type:\"System.Int32\", value:\"5\"}, ...] in parameter order", false}}, false, true, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"assembly", "class", "method"}, bad)) return bad;
            mcp_json list = mcp_json::array();
            if (mcp_has(a, "args") && a["args"].is_array()) {
                for (const auto& item : a["args"]) {
                    mcp_json entry = {{"t", mcp_arg_string(item, "type")}, {"v", mcp_arg_string(item, "value")}};
                    list.push_back(entry);
                }
            }
            mcp_json body = {{"asm", mcp_arg_string(a, "assembly")}, {"ns", mcp_arg_string(a, "namespace")}, {"cls", mcp_arg_string(a, "class")},
                             {"method", mcp_arg_string(a, "method")}, {"static", mcp_arg_bool(a, "is_static", false)},
                             {"instance", mcp_arg_string(a, "instance")}, {"args", list}};
            return mcp_post("/api/invoke", body, a, 60);
        });
    tools.back().schema["properties"]["args"]["items"] = {
        {"type", "object"},
        {"properties", {{"type", {{"type", "string"}}}, {"value", {{"type", "string"}}}}},
        {"required", {"type", "value"}}};

    mcp_add(tools, "set_gameobject",
        "Change a GameObject: set active state and/or rename it.",
        {{"addr", "string", "Hex address of the GameObject", true},
         {"active", "boolean", "New active state", false},
         {"name", "string", "New name", false}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr"}, bad)) return bad;
            std::string out;
            if (mcp_has(a, "active")) {
                mcp_json body = {{"addr", mcp_arg_string(a, "addr")}, {"type", "gameobject"}, {"prop", "active"}, {"val", mcp_arg_bool(a, "active", true) ? "true" : "false"}};
                mcp_result r = mcp_post("/api/scene/update", body, a);
                if (r.is_error) return r;
                out += "active: " + r.text + "\n";
            }
            if (mcp_has(a, "name")) {
                mcp_json body = {{"addr", mcp_arg_string(a, "addr")}, {"type", "gameobject"}, {"prop", "name"}, {"val", mcp_arg_string(a, "name")}};
                mcp_result r = mcp_post("/api/scene/update", body, a);
                if (r.is_error) return r;
                out += "name: " + r.text + "\n";
            }
            return mcp_result{false, out.empty() ? "nothing to change: pass active and/or name" : out};
        });

    mcp_add(tools, "set_transform",
        "Set local position, local euler rotation and/or local scale of a Transform component.",
        {{"addr", "string", "Hex address of the Transform component (from inspect_gameobject)", true},
         {"position", "array", "[x,y,z] local position", false},
         {"rotation", "array", "[x,y,z] local euler angles in degrees", false},
         {"scale", "array", "[x,y,z] local scale", false}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr"}, bad)) return bad;
            std::string out;
            const char* keys[3][2] = {{"position", "p"}, {"rotation", "r"}, {"scale", "s"}};
            for (auto& k : keys) {
                if (!mcp_has(a, k[0])) continue;
                mcp_json body = {{"addr", mcp_arg_string(a, "addr")}, {"type", "transform"}, {"prop", k[1]}, {"val", mcp_vec3(a[k[0]])}};
                mcp_result r = mcp_post("/api/scene/update", body, a);
                if (r.is_error) return r;
                out += std::string(k[0]) + ": " + r.text + "\n";
            }
            return mcp_result{false, out.empty() ? "nothing to change: pass position, rotation and/or scale" : out};
        });
    for (const char* key : {"position", "rotation", "scale"}) {
        tools.back().schema["properties"][key]["minItems"] = 3;
        tools.back().schema["properties"][key]["maxItems"] = 3;
        tools.back().schema["properties"][key]["items"] = {{"type", "number"}};
    }

    mcp_add(tools, "set_component_enabled",
        "Enable or disable a Behaviour/MonoBehaviour component.",
        {{"addr", "string", "Hex address of the component", true}, {"enabled", "boolean", "New enabled state", true}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr", "enabled"}, bad)) return bad;
            mcp_json body = {{"addr", mcp_arg_string(a, "addr")}, {"type", "script"}, {"prop", "enabled"}, {"val", mcp_arg_bool(a, "enabled", true) ? "true" : "false"}};
            return mcp_post("/api/scene/update", body, a);
        });

    mcp_add(tools, "create_gameobject",
        "Create a new empty GameObject in the scene.",
        {{"name", "string", "Name of the new GameObject", true}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"name"}, bad)) return bad;
            return mcp_post("/api/scene/create", {{"name", mcp_arg_string(a, "name")}}, a, 30);
        });

    mcp_add(tools, "destroy_gameobject",
        "Destroy a GameObject by address.",
        {{"addr", "string", "Hex address of the GameObject", true}}, false, true, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr"}, bad)) return bad;
            return mcp_post("/api/scene/destroy", {{"addr", mcp_arg_string(a, "addr")}}, a, 30);
        });

    mcp_add(tools, "add_component",
        "Add a component to a GameObject.",
        {{"addr", "string", "Hex address of the GameObject", true}, {"type", "string", "Component type, e.g. UnityEngine.Rigidbody", true}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr", "type"}, bad)) return bad;
            return mcp_post("/api/scene/addcomponent", {{"addr", mcp_arg_string(a, "addr")}, {"type", mcp_arg_string(a, "type")}}, a, 30);
        });

    mcp_add(tools, "remove_component",
        "Remove a component by address.",
        {{"addr", "string", "Hex address of the component", true}}, false, true, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr"}, bad)) return bad;
            return mcp_post("/api/scene/removecomponent", {{"addr", mcp_arg_string(a, "addr")}}, a, 30);
        });

    mcp_add(tools, "loop_add",
        "Keep writing a value into a field on an interval (value lock, e.g. infinite health). Returns the loop id.",
        {{"addr", "string", "Hex address of the instance", true},
         {"assembly", "string", "Assembly of the declaring class", true},
         {"namespace", "string", "Namespace (may be empty)", false},
         {"class", "string", "Declaring class", true},
         {"name", "string", "Field or property name", true},
         {"type", "string", "Field type string", true},
         {"value", "string", "Value to keep writing", true},
         {"interval_ms", "integer", "Write interval in milliseconds (default 100)", false},
         {"is_property", "boolean", "True if name is a property", false}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"addr", "assembly", "class", "name", "type", "value"}, bad)) return bad;
            mcp_json body = {{"addr", mcp_arg_string(a, "addr")}, {"asm", mcp_arg_string(a, "assembly")}, {"ns", mcp_arg_string(a, "namespace")},
                             {"cls", mcp_arg_string(a, "class")}, {"name", mcp_arg_string(a, "name")}, {"ftype", mcp_arg_string(a, "type")},
                             {"val", mcp_arg_string(a, "value")}, {"interval", std::to_string(mcp_arg_int(a, "interval_ms", 100))},
                             {"isProp", mcp_arg_bool(a, "is_property", false)}};
            return mcp_post("/api/loop/add", body, a, 30);
        });

    mcp_add(tools, "loop_list", "List active value-lock loops.", {}, true, false, true,
        [](const mcp_json& a) { return mcp_get("/api/loop/list", {}, a); });

    mcp_add(tools, "loop_remove",
        "Remove one value-lock loop by id, or all loops when id is omitted.",
        {{"id", "string", "Loop id from loop_add/loop_list", false}}, false, false, false,
        [](const mcp_json& a) {
            if (!mcp_has(a, "id")) return mcp_post("/api/loop/removeall", mcp_json::object(), a, 30);
            return mcp_post("/api/loop/remove", {{"id", mcp_arg_string(a, "id")}}, a, 30);
        });

    mcp_add(tools, "get_time_scale", "Read UnityEngine.Time.timeScale.", {}, true, false, false,
        [](const mcp_json& a) { return mcp_get("/api/timescale", {}, a, 30); });

    mcp_add(tools, "set_time_scale",
        "Set UnityEngine.Time.timeScale. 0 pauses game time (physics, animations, Time.deltaTime based logic); 1 is normal.",
        {{"value", "number", "New time scale", true}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"value"}, bad)) return bad;
            return mcp_post("/api/timescale", {{"value", mcp_arg_string(a, "value")}}, a, 30);
        });

    mcp_add(tools, "lua_api_docs",
        "Return a LuaBNM topic inline. Omit topic for the index.",
        {{"topic","string","Topic id such as arrays, memory or hooks",false}}, true, false, true,
        [](const mcp_json& a) {
            auto* text = ::lua_topic(mcp_arg_string(a,"topic"));
            if (!text) return mcp_result{true,"Unknown topic. Call lua_api_docs without a topic to list ids."};
            return mcp_result{false,mcp_page(text,a)};
        });

    mcp_add(tools, "calls_reasons", "List recent refusals and capture loss totals.", {{"query","string","Method or reason code",false}},
        true,false,true, [](const mcp_json& a) { return mcp_get("/api/calls/reasons",{{"q",mcp_arg_string(a,"query")}},a); });
    for (auto tool : {"mod_list","mod_profiler","mod_hooks","mod_reload","mod_unload"}) {
        const std::string name = tool;
        const bool change = name == "mod_reload" || name == "mod_unload";
        mcp_add(tools,tool,"LuaBNM mod runtime. Requires a running Unity dispatcher.",
            {{"id","string","Manifest id",change}},false,change,true,[name,change](const mcp_json& a) {
                std::string code;
                if (change) {
                    const auto id=mcp_arg_string(a,"id");
                    if (id.empty() || id.size()>96 || id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")!=std::string::npos)
                        return mcp_result{true,"Invalid mod id"};
                    code="print(luabnm."+name.substr(4)+"('"+id+"')~=false)";
                } else code=std::string("print(json.encode(")+(name=="mod_hooks"?"hook_list()":name=="mod_list"?"luabnm.list()":"luabnm.profiler.report()")+"))";
                return mcp_lua_output(mcp_http_post("/api/lua/exec",mcp_dump({{"code",code}}),60),a);
            });
    }
    mcp_add(tools, "lua_exec",
        "Execute Lua code (LuaBNM, Lua 5.1) inside the game and return its output and returned values. Persistent state: globals survive between calls until lua_reset. Chunk timeout is 5 seconds; long work should use the scheduler (see lua_api_docs). Output of background tasks is read with lua_poll.",
        {{"code", "string", "Lua source code", true}}, false, true, true,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"code"}, bad)) return bad;
            return mcp_lua_output(mcp_http_post("/api/lua/exec", mcp_dump({{"code", mcp_arg_string(a, "code")}}), 60), a);
        });

    mcp_add(tools, "lua_poll",
        "Read output printed asynchronously by background Lua tasks, hooks and callbacks since the last poll.",
        {}, true, false, true,
        [](const mcp_json& a) {
            mcp_http_reply r = mcp_http_get("/api/lua/poll", {}, 15);
            if (!r.ok) return mcp_result{true, r.error};
            std::string out = mcp_unwrap(r.body, "output");
            return mcp_result{false, mcp_page(out.empty() ? "(no new output)" : out, a)};
        });

    mcp_add(tools, "lua_stop",
        "Stop all running Lua tasks started by the last run and disable hook callbacks (state is kept).",
        {}, false, false, false,
        [](const mcp_json& a) { return mcp_post("/api/lua/stop", mcp_json::object(), a, 15); });

    mcp_add(tools, "lua_reset",
        "Close the whole Lua state (all globals, tasks and hooks callbacks). The next lua_exec starts fresh.",
        {}, false, true, false,
        [](const mcp_json& a) { return mcp_post("/api/lua/reset", mcp_json::object(), a, 15); });

    mcp_add(tools, "workspace_tree", "List files in the Lua workspace on the device.", {}, true, false, true,
        [](const mcp_json& a) { return mcp_get("/api/ws/tree", {}, a, 15); });

    mcp_add(tools, "workspace_read",
        "Read a workspace file.",
        {{"path", "string", "File path inside the workspace, e.g. main.lua", true}}, true, false, true,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"path"}, bad)) return bad;
            mcp_http_reply r = mcp_http_get("/api/ws/file", {{"path", mcp_arg_string(a, "path")}}, 15);
            if (!r.ok) return mcp_result{true, r.error};
            return mcp_result{r.status >= 400, mcp_page(mcp_unwrap(r.body, "content"), a)};
        });

    mcp_add(tools, "workspace_write",
        "Create or overwrite a workspace file.",
        {{"path", "string", "File path, letters/numbers/. _ - and folders", true}, {"content", "string", "File content", true}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"path"}, bad)) return bad;
            if (!mcp_has(a, "content")) return mcp_result{true, "missing required argument(s): content"};
            return mcp_post("/api/ws/file", {{"path", mcp_arg_string(a, "path")}, {"content", mcp_arg_string(a, "content")}}, a, 15);
        });

    mcp_add(tools, "workspace_run",
        "Run a workspace Lua file (default main.lua). Stops tasks of the previous run first.",
        {{"path", "string", "File to run (default main.lua)", false}, {"main_thread", "boolean", "Run on the Unity main thread (default true)", false}}, false, true, true,
        [](const mcp_json& a) {
            mcp_json body = {{"main", mcp_arg_bool(a, "main_thread", true)}};
            if (mcp_has(a, "path")) body["path"] = mcp_arg_string(a, "path");
            return mcp_lua_output(mcp_http_post("/api/ws/run", mcp_dump(body), 60), a);
        });

    mcp_add(tools, "freeze_status", "Status of the Freeze guard (blocks Destroy and scene loads) and its blocked-call tracker.", {}, true, false, true,
        [](const mcp_json& a) {
            mcp_result s = mcp_get("/api/freeze", {}, a, 15);
            if (s.is_error) return s;
            mcp_result t = mcp_get("/api/freeze/tracker", {}, a, 15);
            return mcp_result{t.is_error, s.text + "\n" + t.text};
        });

    mcp_add(tools, "freeze_set",
        "Turn the Freeze guard on or off. While on, the game cannot destroy objects or change scenes (it does NOT pause game time; use set_time_scale 0 for that).",
        {{"on", "boolean", "True to enable the guard", true}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"on"}, bad)) return bad;
            return mcp_post("/api/freeze", {{"on", mcp_arg_bool(a, "on", false)}}, a, 30);
        });

    mcp_add(tools, "manager_status", "Startup Manager status: freeze-at-launch, Auto Lua file and timeout, whether the game is currently held.", {}, true, false, false,
        [](const mcp_json& a) { return mcp_get("/api/manager", {}, a, 15); });

    mcp_add(tools, "manager_set",
        "Configure the Startup Manager (takes effect on next launch): hold the game at startup so hooks can be installed first, run an Auto Lua file at startup.",
        {{"hold", "boolean", "Freeze the game at next launch", false},
         {"auto_lua", "boolean", "Run the Auto Lua file at launch", false},
         {"auto_lua_path", "string", "Workspace file for Auto Lua", false},
         {"hold_timeout", "integer", "Auto resume after N seconds, 0 = wait forever", false}}, false, false, false,
        [](const mcp_json& a) {
            mcp_json body = mcp_json::object();
            if (mcp_has(a, "hold")) body["hold"] = mcp_arg_bool(a, "hold", false);
            if (mcp_has(a, "auto_lua")) body["auto_lua"] = mcp_arg_bool(a, "auto_lua", false);
            if (mcp_has(a, "auto_lua_path")) body["auto_lua_path"] = mcp_arg_string(a, "auto_lua_path");
            if (mcp_has(a, "hold_timeout")) body["hold_timeout"] = (int)mcp_arg_int(a, "hold_timeout", 0);
            return mcp_post("/api/manager", body, a, 15);
        });

    mcp_add(tools, "manager_resume", "Release the game if it is currently held at startup by the Manager.", {}, false, false, false,
        [](const mcp_json& a) { return mcp_post("/api/manager/resume", mcp_json::object(), a, 15); });

    mcp_add(tools, "calls_watch_class",
        "Hook every method of a class (or a whole assembly) and record each call with arguments and callers. Read results with calls_log.",
        {{"assembly", "string", "Assembly name", false}, {"namespace", "string", "Namespace (may be empty)", false}, {"class", "string", "Class name (empty = whole assembly)", false}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (!mcp_has(a, "assembly") && !mcp_has(a, "class")) return mcp_result{true, "specify assembly and/or class"};
            return mcp_post("/api/calls/watch", {{"asm", mcp_arg_string(a, "assembly")}, {"ns", mcp_arg_string(a, "namespace")}, {"cls", mcp_arg_string(a, "class")}}, a, 60);
        });

    mcp_add(tools, "calls_watch_method",
        "Hook a single method by name (all overloads) or by native address and record each call.",
        {{"assembly", "string", "Assembly name", true}, {"namespace", "string", "Namespace (may be empty)", false}, {"class", "string", "Class name", true},
         {"method", "string", "Method name", false}, {"addr", "string", "Hex native address of the method (alternative to method)", false}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"assembly", "class"}, bad)) return bad;
            if (!mcp_has(a, "method") && !mcp_has(a, "addr")) return mcp_result{true, "specify method or addr"};
            return mcp_post("/api/calls/watch_method", {{"asm", mcp_arg_string(a, "assembly")}, {"ns", mcp_arg_string(a, "namespace")}, {"cls", mcp_arg_string(a, "class")},
                                                        {"method", mcp_arg_string(a, "method")}, {"addr", mcp_arg_string(a, "addr")}}, a, 60);
        });

    mcp_add(tools, "calls_log",
        "Read recorded method calls (history with args, callers). Pass since=<last seq> to read only new entries.",
        {{"since", "integer", "Only entries with seq greater than this (default 0)", false}}, true, false, true,
        [](const mcp_json& a) { return mcp_get("/api/calls/log", {{"since", std::to_string(mcp_arg_int(a, "since", 0))}}, a, 30); });

    mcp_add(tools, "calls_status", "Status of the call watcher.", {}, true, false, true,
        [](const mcp_json& a) { return mcp_get("/api/calls/status", {}, a, 15); });

    mcp_add(tools, "calls_methods", "List hooked methods with their ids and call counts.", {}, true, false, true,
        [](const mcp_json& a) { return mcp_get("/api/calls/methods", {}, a, 15); });

    mcp_add(tools, "calls_unwatch",
        "Remove a watch target (id from calls_status), or the current scene watch when target is 0/omitted.",
        {{"target", "integer", "Target id", false}}, false, false, false,
        [](const mcp_json& a) { return mcp_post("/api/calls/unwatch", {{"target", (int)mcp_arg_int(a, "target", 0)}}, a, 30); });

    mcp_add(tools, "calls_unwatch_method",
        "Remove a single method hook by method id (from calls_methods).",
        {{"method_id", "integer", "Method id", true}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"method_id"}, bad)) return bad;
            return mcp_post("/api/calls/unwatch_method", {{"m", (int)mcp_arg_int(a, "method_id", -1)}}, a, 30);
        });

    mcp_add(tools, "calls_pause",
        "Pause or resume recording of calls (hooks stay installed).",
        {{"paused", "boolean", "True to pause recording", true}}, false, false, false,
        [](const mcp_json& a) {
            mcp_result bad;
            if (mcp_missing(a, {"paused"}, bad)) return bad;
            return mcp_post("/api/calls/pause", {{"paused", mcp_arg_bool(a, "paused", false)}}, a, 15);
        });

    mcp_add(tools, "calls_clear", "Clear the recorded call history.", {}, false, false, false,
        [](const mcp_json& a) { return mcp_post("/api/calls/clear", mcp_json::object(), a, 15); });

    mcp_add(tools, "game_logs", "Read the BNMExplorer/game log buffer.", {}, true, false, true,
        [](const mcp_json& a) { return mcp_get("/api/logs", {}, a, 15); });

    mcp_add(tools, "game_logs_clear", "Clear the log buffer.", {}, false, false, false,
        [](const mcp_json& a) { return mcp_post("/api/logs/clear", mcp_json::object(), a, 15); });

    return tools;
    }();
    return registry;
}

static mcp_json mcp_rpc_error(const mcp_json& id, int code, const std::string& message) {
    return {{"jsonrpc", "2.0"}, {"id", id}, {"error", {{"code", code}, {"message", message}}}};
}

static mcp_json mcp_rpc_result(const mcp_json& id, const mcp_json& result) {
    return {{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
}

static std::string mcp_negotiate_version(const mcp_json& params) {
    static const char* supported[] = {"2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"};
    std::string wanted = mcp_arg_string(params, "protocolVersion");
    for (const char* v : supported) if (wanted == v) return wanted;
    return "2025-06-18";
}

static mcp_json mcp_list_tools() {
    mcp_json list = mcp_json::array();
    for (const auto& t : mcp_tools()) {
        mcp_json item = {{"name", t.name}, {"description", t.description}, {"inputSchema", t.schema},
                         {"annotations", {{"readOnlyHint", t.read_only}, {"destructiveHint", t.destructive}, {"openWorldHint", false}}}};
        list.push_back(item);
    }
    return {{"tools", list}};
}

static void mcp_validate(const mcp_json& value, const mcp_json& schema, const std::string& path) {
    auto kind = schema.value("type", "");
    if (kind == "object" && value.is_object()) {
        if (schema.contains("required")) for (auto& key : schema.at("required"))
            if (!value.contains(key.get<std::string>())) throw std::invalid_argument(path+" needs "+key.get<std::string>());
        for (auto it = value.begin(); it != value.end(); ++it) {
            const auto& props = schema.at("properties");
            if (!props.contains(it.key())) throw std::invalid_argument("Unknown argument "+path+"."+it.key());
            mcp_validate(it.value(), props.at(it.key()), path+"."+it.key());
        }
        return;
    }
    if (kind == "array" && value.is_array()) {
        if (schema.contains("minItems") && value.size() != 3) throw std::invalid_argument(path+" needs three numbers");
        if (schema.contains("items")) for (auto& item : value) mcp_validate(item,schema.at("items"),path+"[]");
        return;
    }
    if (kind == "integer" && value.is_number_integer() && value.get<double>() >= 0 && value.get<double>() <= 9007199254740991.0) return;
    if ((kind == "string" && value.is_string()) || (kind == "number" && value.is_number()) || (kind == "boolean" && value.is_boolean())) return;
    throw std::invalid_argument(path+" expects "+kind);
}

static mcp_json mcp_call_tool(const mcp_json& params, mcp_json& error_out, bool& failed) {
    failed = false;
    std::string name = mcp_arg_string(params, "name");
    mcp_json args = mcp_json::object();
    if (params.is_object() && params.contains("arguments") && params["arguments"].is_object()) args = params["arguments"];
    for (const auto& t : mcp_tools()) {
        if (t.name != name) continue;
        mcp_result r;
        try {
            if (params.contains("arguments") && !params["arguments"].is_object()) throw std::invalid_argument("arguments must be an object");
            mcp_validate(args,t.schema,"arguments");
            r = t.run(args);
        } catch (const std::exception& e) {
            r = {true, std::string("tool failed: ") + e.what()};
        } catch (...) {
            r = {true, "tool failed: unknown error"};
        }
        if (r.text.empty()) r.text = r.is_error ? "error" : "ok";
        if (r.is_error) r.text = name + ": " + r.text + (t.read_only ?
            " Check tools/list and refresh the source data." : " Check tools/list and verify current state before retrying.");
        mcp_json content = mcp_json::array();
        content.push_back({{"type", "text"}, {"text", r.text}});
        return {{"content", content}, {"isError", r.is_error}};
    }
    failed = true;
    error_out = {{"code", -32602}, {"message", "unknown tool: " + name}};
    return mcp_json();
}

static bool mcp_handle_message(const mcp_json& msg, mcp_json& response, std::string& new_session) {
    if (!msg.is_object()) {
        response = mcp_rpc_error(nullptr, -32600, "invalid request");
        return true;
    }
    bool has_id = msg.contains("id") && !msg["id"].is_null();
    mcp_json id = has_id ? msg["id"] : mcp_json(nullptr);
    if (!msg.contains("method") || !msg["method"].is_string()) return false;
    std::string method = msg["method"].get<std::string>();
    mcp_json params = msg.contains("params") ? msg["params"] : mcp_json::object();

    if (!has_id) return false;

    if (method == "initialize") {
        new_session.resize(32);
        static const char hex[] = "0123456789abcdef";
        std::random_device rd;
        for (auto& c : new_session) c = hex[rd() & 15];
        mcp_json result = {
            {"protocolVersion", mcp_negotiate_version(params)},
            {"capabilities", {{"tools", {{"listChanged", false}}}}},
            {"serverInfo", {{"name", "bnmexplorer"}, {"version", "1.0.0"}}},
            {"instructions",
             "BNMExplorer runs inside an IL2CPP Unity game. Typical flow: list_assemblies -> list_classes / search_symbols -> get_class to learn fields and methods; "
             "scene_hierarchy / inspect_gameobject / dump_scene to look at the live scene; find_instances / inspect_object to read values; set_field, invoke_method, set_transform to change things; "
             "lua_exec (LuaBNM) to run code, lua_stop to stop it, lua_api_docs for the Lua API. Object addresses are hex strings. Large results are paged with max_chars/offset."}};
        response = mcp_rpc_result(id, result);
        return true;
    }
    if (method == "ping") { response = mcp_rpc_result(id, mcp_json::object()); return true; }
    if (method == "tools/list") { response = mcp_rpc_result(id, mcp_list_tools()); return true; }
    if (method == "resources/list") { response = mcp_rpc_result(id, {{"resources", mcp_json::array()}}); return true; }
    if (method == "resources/templates/list") { response = mcp_rpc_result(id, {{"resourceTemplates", mcp_json::array()}}); return true; }
    if (method == "prompts/list") { response = mcp_rpc_result(id, {{"prompts", mcp_json::array()}}); return true; }
    if (method == "tools/call") {
        mcp_json error;
        bool failed = false;
        mcp_json result = mcp_call_tool(params, error, failed);
        if (failed) response = {{"jsonrpc", "2.0"}, {"id", id}, {"error", error}};
        else response = mcp_rpc_result(id, result);
        return true;
    }
    response = mcp_rpc_error(id, -32601, "method not found: " + method);
    return true;
}

static void register_mcp_routes(httplib::Server& svr) {
    svr.Post("/mcp", +[](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Cache-Control", "no-store");
        mcp_json body = mcp_json::parse(req.body, nullptr, false);
        if (body.is_discarded()) {
            res.status = 400;
            res.set_content(mcp_dump(mcp_rpc_error(nullptr, -32700, "parse error")), "application/json");
            return;
        }
        std::string session;
        if (body.is_array()) {
            mcp_json out = mcp_json::array();
            for (const auto& item : body) {
                mcp_json one;
                if (mcp_handle_message(item, one, session)) out.push_back(one);
            }
            if (out.empty()) { res.status = 202; return; }
            res.set_content(mcp_dump(out), "application/json");
            return;
        }
        mcp_json one;
        if (!mcp_handle_message(body, one, session)) {
            res.status = 202;
            return;
        }
        if (!session.empty()) res.set_header("Mcp-Session-Id", session);
        res.set_content(mcp_dump(one), "application/json");
    });

    svr.Get("/mcp", +[](const httplib::Request&, httplib::Response& res) {
        res.status = 405;
        res.set_header("Allow", "POST, DELETE");
        res.set_content("{\"error\":\"this MCP endpoint does not offer an SSE stream; use POST\"}", "application/json");
    });

    svr.Delete("/mcp", +[](const httplib::Request&, httplib::Response& res) {
        res.status = 200;
    });
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
