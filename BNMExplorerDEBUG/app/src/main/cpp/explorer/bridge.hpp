/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                    ./bridge.hpp
         Serve the editor extension routes
*/

#pragma once
#include "reflect.hpp"
#include "luabnm.hpp"
#include "workspace_api.hpp"
#include "json.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

static nlohmann::json bridge_catalog(const std::string& kind, const std::string& text, const std::string& assembly, size_t limit, size_t cursor) {
    using nlohmann::json;
    il2cpp_thread_scope thread_scope;
    if (!BNM::CurrentIl2CppThread()) return {{"error", "IL2CPP is not ready"}};
    const auto needle = reflect_lower(text);
    const auto wanted = reflect_lower(assembly_file_name(assembly));
    std::vector<std::pair<std::string, BNM::Image>> images;
    for (auto& image : BNM::Image::GetImages()) {
        auto* info = image.GetInfo();
        if (!info || !is_readable_bytes(info, sizeof(Il2CppImage))) continue;
        auto name = reflect_safe_string(info->name);
        if (name.empty() || (!wanted.empty() && reflect_lower(name) != wanted)) continue;
        images.emplace_back(name, image);
    }
    std::stable_partition(images.begin(), images.end(), [](const auto& entry) {
        return entry.first == "Assembly-CSharp.dll" || entry.first == "Assembly-CSharp";
    });
    json items = json::array();
    const auto page = [&](size_t next) {
        return json{{"items", std::move(items)}, {"next_cursor", std::to_string(next)}, {"has_more", next != 0}};
    };
    if (kind == "assembly") {
        for (size_t i = cursor; i < images.size(); ++i) {
            if (items.size() >= limit) return page(i);
            if (reflect_contains(images[i].first, needle)) items.push_back({{"label", images[i].first}, {"detail", "assembly"}});
        }
        return page(0);
    }
    static std::mutex catalog_mutex;
    static std::unordered_map<const void*, std::vector<std::string>> catalog;
    std::lock_guard<std::mutex> guard(catalog_mutex);
    size_t index = 0;
    for (auto& [assembly_name, image] : images) {
        if (items.size() >= limit || (index >= cursor && index - cursor >= 4096)) return page(index);
        auto [record, fresh] = catalog.try_emplace(image.GetInfo());
        auto& names = record->second;
        if (fresh) {
            for (auto& cls : image.GetClasses(true)) {
                auto* klass = cls.IsValid() ? cls.GetClass() : nullptr;
                if (!class_metadata_readable(klass)) continue;
                auto name = reflect_safe_string(klass->name);
                if (name.empty() || name.front() == '<') continue;
                auto ns = reflect_ns(klass);
                names.push_back(ns.empty() ? name : ns + "." + name);
            }
        }
        if (index + names.size() <= cursor) {
            index += names.size();
            continue;
        }
        for (const auto& name : names) {
            if (items.size() >= limit || (index >= cursor && index - cursor >= 4096)) return page(index);
            if (index++ < cursor || !reflect_contains(name, needle)) continue;
            items.push_back({{"label", name}, {"class", name}, {"assembly", assembly_name}, {"detail", assembly_name}});
        }
    }
    return page(0);
}

static nlohmann::json bridge_complete(const std::string& kind, const std::string& text, const std::string& assembly, size_t limit, size_t cursor) {
    using nlohmann::json;
    if (kind == "assembly" || kind == "class") return bridge_catalog(kind, text, assembly, limit, cursor);
    json items = json::array();
    reflect_query query;
    query.text = text;
    query.assembly = assembly.empty() ? "" : assembly_file_name(assembly);
    query.limit = limit;
    query.scan_limit = 4096;
    query.budget_ms = 40;
    query.cursor = cursor;
    if (kind == "method") query.kinds = reflect_method;
    else if (kind == "field") query.kinds = reflect_field | reflect_property;
    else return {{"items", items}};
    const auto result = reflect_search(query);
    for (const auto& hit : result.hits) {
        const std::string full = hit.ns.empty() ? hit.cls : hit.ns + "." + hit.cls;
        items.push_back({{"label", hit.name}, {"detail", full + (hit.params.empty() ? "" : "(" + hit.params + ")") + " : " + hit.type},
            {"class", full}, {"assembly", hit.asm_name}, {"static", hit.is_static}});
    }
    return {{"items", std::move(items)}, {"has_more", result.has_more}, {"next_cursor", std::to_string(result.next_cursor)}};
}

static nlohmann::json bridge_members(const std::string& name, const std::string& assembly) {
    using nlohmann::json;
    json items = json::array();
    il2cpp_thread_scope thread_scope;
    if (!BNM::CurrentIl2CppThread() || name.empty()) return items;
    Il2CppClass* klass = find_class_cached(name, assembly);
    if (!class_metadata_readable(klass)) return items;
    Class cls(klass);
    std::unordered_set<std::string> seen;
    auto add = [&](const std::string& member, const char* kind, const std::string& type, bool is_static, const std::string& params) {
        if (member.empty() || member[0] == '<' || member[0] == '.' || items.size() >= 1500 || !seen.insert(std::string(kind) + member + params).second) return;
        items.push_back({{"name", member}, {"kind", kind}, {"type", type}, {"static", is_static}, {"params", params}});
    };
    for (auto& field : cls.GetFields(true)) {
        auto* info = field.GetInfo();
        if (!field.IsValid() || !field_metadata_readable(info)) continue;
        add(reflect_safe_string(info->name), "field", type_metadata_readable(info->type) ? type_full_name(info->type) : "", type_metadata_readable(info->type) && (info->type->attrs & 0x10), "");
    }
    for (auto& property : cls.GetProperties(true)) {
        auto* info = property._data;
        if (!property.IsValid() || !reflect_property_readable(info)) continue;
        const bool readable = method_metadata_readable(info->get) && type_metadata_readable(info->get->return_type);
        add(reflect_safe_string(info->name), "property", readable ? type_full_name(info->get->return_type) : "", readable && (info->get->flags & 0x10), "");
    }
    for (auto& method : cls.GetMethods(true)) {
        auto* info = method.GetInfo();
        if (!method.IsValid() || !method_metadata_readable(info)) continue;
        std::string params;
        for (int i = 0; i < static_cast<int>(info->parameters_count) && i < 16; ++i)
            params += (i ? ", " : "") + reflect_type_name(bnm_method_parameter_type(info, static_cast<uint32_t>(i))) + " " + reflect_param_name(info, i);
        add(reflect_safe_string(info->name), "method", type_metadata_readable(info->return_type) ? type_full_name(info->return_type) : "", (info->flags & 0x10) != 0, params);
    }
    return items;
}

static void register_bridge_routes(httplib::Server& svr) {
    using namespace explorer_storage;
    svr.Get("/api/bridge/info", +[](const httplib::Request&, httplib::Response& res) {
        ws_reply(res, {{"ok", true}, {"luabnm", luabnm_build_version}, {"extensions", nlohmann::json::array({".lua", ".luab"})},
            {"base", g_ws_base}});
    });
    svr.Get("/api/bridge/complete", +[](const httplib::Request& req, httplib::Response& res) {
        const auto limit = static_cast<size_t>(std::clamp(atoi(req.get_param_value("limit").c_str()), 1, 200));
        const auto cursor = strtoull(req.get_param_value("cursor").c_str(), nullptr, 10);
        ws_reply(res, bridge_complete(req.get_param_value("kind"), req.get_param_value("q"), req.get_param_value("a"), limit, cursor));
    });
    svr.Get("/api/bridge/members", +[](const httplib::Request& req, httplib::Response& res) {
        ws_reply(res, {{"items", bridge_members(req.get_param_value("class"), req.get_param_value("a"))}});
    });
    svr.Post("/api/bridge/run", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body) || !body.contains("code") || !body["code"].is_string()) return ws_reply_error(res, "code must be a string");
        const auto code = body["code"].get<std::string>();
        if (code.empty() || code.size() > 4 * 1024 * 1024) return ws_reply_error(res, "code must be 1 byte to 4 MiB");
        const bool main_thread = !body.contains("main") || !body["main"].is_boolean() || body["main"].get<bool>();
        std::string name = ws_json_string(body, "name");
        name = "=" + (name.empty() ? std::string("bridge") : name.substr(0, 120));
        ws_reply(res, {{"ok", true}, {"output", execute_lua_chunk(code, name, false, main_thread)}});
    });
    svr.Post("/api/bridge/push", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body) || !body.contains("content") || !body["content"].is_string()) return ws_reply_error(res, "content must be a string");
        const auto path = ws_sanitize_path(ws_json_string(body, "path"), false);
        if (path.empty()) return ws_reply_error(res, "invalid path");
        if (!ws_write_file(path, body["content"].get<std::string>())) return ws_reply_error(res, "failed to write file");
        ws_reply(res, {{"ok", true}, {"path", path}});
    });
    svr.Post("/api/bridge/remove", +[](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        if (!ws_parse_body(req, body)) return ws_reply_error(res, "invalid request");
        const auto path = ws_sanitize_path(ws_json_string(body, "path"), false);
        if (path.empty()) return ws_reply_error(res, "invalid path");
        ws_reply(res, {{"ok", ws_delete(path)}, {"path", path}});
    });
    svr.Get("/api/bridge/poll", +[](const httplib::Request&, httplib::Response& res) {
        ws_reply(res, {{"output", poll_lua_bnm_output()}});
    });
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
