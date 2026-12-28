/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                     ./search.hpp
               Search managed metadata
*/

#pragma once
#include "reflect.hpp"
#include "json.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

static int search_parse_kinds(const std::string& text) {
    if (text.empty()) return reflect_all;
    int kinds = 0;
    if (text.find("class") != std::string::npos) kinds |= reflect_class;
    if (text.find("method") != std::string::npos) kinds |= reflect_method;
    if (text.find("field") != std::string::npos) kinds |= reflect_field;
    if (text.find("property") != std::string::npos) kinds |= reflect_property;
    return kinds ? kinds : reflect_all;
}

static nlohmann::json search_hit_json(const reflect_hit& hit) {
    nlohmann::json item;
    item["k"] = hit.kind;
    item["a"] = hit.asm_name;
    item["ns"] = hit.ns;
    item["c"] = hit.cls;
    item["n"] = hit.name;
    item["t"] = hit.type;
    if (!hit.params.empty()) item["p"] = hit.params;
    if (hit.is_static) item["s"] = true;
    if (hit.address) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%llX", (unsigned long long)hit.address);
        item["addr"] = buf;
    }
    return item;
}

static void register_search_routes(httplib::Server& svr) {
    try { std::thread(warm_symbol_index).detach(); } catch (...) {}
    svr.Get("/api/search", +[](const httplib::Request& req, httplib::Response& res) {
        reflect_query query;
        query.text = req.get_param_value("q");
        query.path = req.get_param_value("path");
        query.kinds = search_parse_kinds(req.get_param_value("kinds"));
        int limit = req.has_param("limit") ? atoi(req.get_param_value("limit").c_str()) : 400;
        query.limit = (size_t)std::max(1, std::min(2000, limit));
        query.scan_limit = req.has_param("scan_budget") ? std::clamp(atoi(req.get_param_value("scan_budget").c_str()), 1, 4096) : 4096;
        query.budget_ms = req.has_param("budget_ms") ? std::clamp(atoi(req.get_param_value("budget_ms").c_str()), 1, 100) : 25;
        if (req.has_param("cursor")) {
            auto text = req.get_param_value("cursor");
            char* end = nullptr;
            errno = 0;
            query.cursor = strtoull(text.c_str(), &end, 10);
            if (errno || text.empty() || text[0] == '-' || end != text.c_str() + text.size()) {
                res.status = 400;
                res.set_content(R"({"error":"Pass next_cursor from the previous page."})","application/json");
                return;
            }
        }
        reflect_result result = reflect_search(query);
        nlohmann::json out;
        out["r"] = nlohmann::json::array();
        for (const auto& hit : result.hits) out["r"].push_back(search_hit_json(hit));
        out["truncated"] = result.truncated || result.has_more;
        out["next_cursor"] = result.has_more ? nlohmann::json(std::to_string(result.next_cursor)) : nlohmann::json(nullptr);
        out["indexed"] = result.indexed;
        out["indexing"] = result.indexing;
        out["scanned"] = result.scanned;
        res.set_header("Cache-Control", "no-store");
        res.set_content(out.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), "application/json");
    });
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
