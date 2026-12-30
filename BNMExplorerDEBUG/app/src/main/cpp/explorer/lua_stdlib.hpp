/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                   ./lua_stdlib.hpp
         Bind arrays, files and Lua utilities
*/

#pragma once
#include <cstring>
#include <cctype>
#include <strings.h>
#include <string>
#include <vector>
#include <thread>
#include <memory>
#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <cmath>
#include <sys/mman.h>
#include <android/log.h>
#include "json.hpp"
#include "httplib.h"
#include "workspace.hpp"
#include "fs_access.hpp"
#include "lua_objects.hpp"

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_APP_NAMESPACE_CLOSE
#endif

static const char* l_http_default_ua = "LuaBNM";
static std::atomic<bool> g_http_ssl_verify{false};
static std::mutex g_http_ca_mtx;
static std::string g_http_ca_file;

static void l_std_register(lua_State* L, const char* name, lua_CFunction fn) {
    lua_pushcfunction(L, fn);
    lua_setglobal(L, name);
}

static const Il2CppType* l_class_type(Il2CppClass* klass) {
    auto& m = BNM::Internal::il2cppMethods;
    if (!klass) return nullptr;
    if (m.il2cpp_class_get_type) {
        auto* type = m.il2cpp_class_get_type(klass);
        if (type) return type;
    }
#if UNITY_VER <= 172
    return klass->byval_arg;
#else
    return &klass->byval_arg;
#endif
}

static bool l_http_parse_url(const std::string& url, bool& https, std::string& host, int& port, std::string& path) {
    https = false;
    port = 0;
    path = "/";
    std::string rest = url;
    if (rest.rfind("https://", 0) == 0) {
        https = true;
        rest = rest.substr(8);
    } else if (rest.rfind("http://", 0) == 0) {
        rest = rest.substr(7);
    } else {
        return false;
    }
    size_t slash = rest.find('/');
    std::string authority = slash == std::string::npos ? rest : rest.substr(0, slash);
    path = slash == std::string::npos ? "/" : rest.substr(slash);
    std::string userinfo_less = authority;
    size_t at = authority.rfind('@');
    if (at != std::string::npos) userinfo_less = authority.substr(at + 1);
    const size_t bracket = userinfo_less.find(']');
    const size_t colon = userinfo_less.rfind(':');
    const bool ipv6 = !userinfo_less.empty() && userinfo_less[0] == '[';
    if (ipv6 && bracket == std::string::npos) return false;
    if (colon != std::string::npos && (!ipv6 || colon > bracket)) {
        host = userinfo_less.substr(0, colon);
        const std::string digits = userinfo_less.substr(colon + 1);
        if (digits.empty() || digits.size() > 5 || digits.find_first_not_of("0123456789") != std::string::npos) return false;
        port = atoi(digits.c_str());
    } else {
        host = userinfo_less;
        port = https ? 443 : 80;
    }
    if (ipv6) host = host.substr(1, host.size() - 2);
    if (host.empty() || port <= 0 || port > 65535) return false;
    if (path.empty()) path = "/";
    return true;
}

static constexpr size_t l_http_max_response = 128u * 1024u * 1024u;

struct l_http_options {
    std::string url;
    std::string method = "GET";
    std::string body;
    std::string content_type;
    std::vector<std::pair<std::string, std::string>> headers;
    double timeout = 10.0;
    bool follow = true;
    bool ssl_verify = false;
    std::string ca_file;
};

struct l_http_result {
    bool ok = false;
    long status = 0;
    std::string body;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string error;
    long error_code = 0;
};

static std::string l_http_current_ca_file() {
    std::lock_guard<std::mutex> lk(g_http_ca_mtx);
    return g_http_ca_file;
}

static std::string l_http_resolve_ca(const std::string& path) {
    if (path.empty()) return "";
    if (path[0] == '/') return path;
    std::string clean = ws_sanitize_path(path, false);
    if (!clean.empty()) {
        std::string full = ws_absolute(clean);
        struct stat st;
        if (stat(full.c_str(), &st) == 0 && S_ISREG(st.st_mode)) return full;
    }
    return path;
}

static void l_http_read_options(lua_State* L, int idx, l_http_options& o) {
    o.ssl_verify = g_http_ssl_verify.load();
    o.ca_file = l_http_current_ca_file();
    if (lua_isstring(L, idx)) {
        o.url = lua_tostring(L, idx);
        o.method = "GET";
        return;
    }
    if (!lua_istable(L, idx)) luaL_error(L, "http: url string or options table expected");
    lua_getfield(L, idx, "verify");
    if (!lua_isnil(L, -1)) o.ssl_verify = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    lua_getfield(L, idx, "ca_file");
    if (lua_isstring(L, -1)) o.ca_file = lua_tostring(L, -1);
    lua_pop(L, 1);
    lua_getfield(L, idx, "url");
    if (lua_isstring(L, -1)) o.url = lua_tostring(L, -1);
    lua_pop(L, 1);
    lua_getfield(L, idx, "method");
    o.method = lua_isstring(L, -1) ? lua_tostring(L, -1) : "GET";
    lua_pop(L, 1);
    lua_getfield(L, idx, "body");
    if (lua_isstring(L, -1)) o.body.assign(lua_tostring(L, -1), lua_objlen(L, -1));
    lua_pop(L, 1);
    lua_getfield(L, idx, "content_type");
    if (lua_isstring(L, -1)) o.content_type = lua_tostring(L, -1);
    lua_pop(L, 1);
    lua_getfield(L, idx, "timeout");
    o.timeout = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : 10.0;
    lua_pop(L, 1);
    lua_getfield(L, idx, "follow_redirects");
    o.follow = lua_isboolean(L, -1) ? lua_toboolean(L, -1) != 0 : true;
    lua_pop(L, 1);
    lua_getfield(L, idx, "headers");
    if (lua_istable(L, -1)) {
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            if (lua_isstring(L, -2) && lua_isstring(L, -1))
                o.headers.emplace_back(lua_tostring(L, -2), lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    if (o.method.empty()) o.method = "GET";
    for (auto& c : o.method) c = (char)toupper((unsigned char)c);
    if (o.timeout <= 0) o.timeout = 10.0;
}

static bool l_http_check_options(lua_State* L, l_http_options& o) {
    if (o.url.empty()) {
        luaL_error(L, "http: url is required");
        return false;
    }
    bool https = false;
    std::string host, path;
    int port = 0;
    if (!l_http_parse_url(o.url, https, host, port, path)) {
        luaL_error(L, "http: invalid url '%s'", o.url.c_str());
        return false;
    }
#ifndef BNM_ENABLE_HTTPS
    if (https) {
        luaL_error(L, "http: https requires the HTTPS build (BNM_DEFAULT_HTTPS)");
        return false;
    }
#endif
    bool has_ua = false;
    bool has_ct = false;
    for (auto& h : o.headers) {
        if (strcasecmp(h.first.c_str(), "User-Agent") == 0) has_ua = true;
        if (strcasecmp(h.first.c_str(), "Content-Type") == 0) has_ct = true;
    }
    if (!has_ua) o.headers.emplace_back("User-Agent", l_http_default_ua);
    if (!has_ct && !o.content_type.empty()) o.headers.emplace_back("Content-Type", o.content_type);
    return true;
}

static l_http_result l_http_perform(const l_http_options& o) {
    l_http_result out;
    bool https = false;
    std::string host, path;
    int port = 0;
    l_http_parse_url(o.url, https, host, port, path);
    std::string scheme_host = (https ? "https://" : "http://") + (host.find(':') != std::string::npos ? "[" + host + "]" : host) + ":" + std::to_string(port);
    httplib::Headers headers;
    for (auto& h : o.headers) headers.emplace(h.first, h.second);
    try {
        httplib::Client cli(scheme_host);
        time_t t_sec = (time_t)o.timeout;
        time_t t_usec = (time_t)((o.timeout - (double)t_sec) * 1000000.0);
        cli.set_connection_timeout(t_sec, t_usec);
        cli.set_read_timeout(t_sec, t_usec);
        cli.set_write_timeout(t_sec, t_usec);
        cli.set_follow_location(o.follow);
#ifdef BNM_ENABLE_HTTPS
        cli.enable_server_certificate_verification(o.ssl_verify);
        if (!o.ca_file.empty()) cli.set_ca_cert_path(l_http_resolve_ca(o.ca_file), "");
#endif
        const char* ct = o.content_type.empty() ? "application/octet-stream" : o.content_type.c_str();
        httplib::Response r;
        httplib::Error err = httplib::Error::Success;
        if (o.method == "GET") {
            std::string received;
            bool too_large = false;
            auto result = cli.Get(path, headers, [&](const char* data, size_t length) {
                if (received.size() + length > l_http_max_response) { too_large = true; return false; }
                received.append(data, length);
                return true;
            });
            if (too_large) {
                out.error = "response larger than 128 MiB";
                out.error_code = static_cast<long>(httplib::Error::Canceled);
                return out;
            }
            if (!result) err = result.error();
            else { r = std::move(*result); r.body = std::move(received); }
        } else if (o.method == "POST") {
            auto result = cli.Post(path, headers, o.body, ct);
            if (!result) err = result.error();
            else r = std::move(*result);
        } else if (o.method == "PUT") {
            auto result = cli.Put(path, headers, o.body, ct);
            if (!result) err = result.error();
            else r = std::move(*result);
        } else if (o.method == "DELETE") {
            auto result = cli.Delete(path, headers);
            if (!result) err = result.error();
            else r = std::move(*result);
        } else if (o.method == "HEAD") {
            auto result = cli.Head(path, headers);
            if (!result) err = result.error();
            else r = std::move(*result);
        } else if (o.method == "PATCH") {
            auto result = cli.Patch(path, headers, o.body, ct);
            if (!result) err = result.error();
            else r = std::move(*result);
        } else if (o.method == "OPTIONS") {
            auto result = cli.Options(path);
            if (!result) err = result.error();
            else r = std::move(*result);
        } else {
            out.error = "unsupported method '" + o.method + "'";
            return out;
        }
        if (err != httplib::Error::Success) {
            out.error = httplib::to_string(err);
            out.error_code = (long)err;
            return out;
        }
        out.ok = true;
        out.status = r.status;
        out.body.assign(r.body.data(), r.body.size());
        for (auto& h : r.headers) out.headers.emplace_back(h.first, h.second);
        return out;
    } catch (const std::exception& e) {
        out.error = std::string("client error: ") + e.what();
        return out;
    } catch (...) {
        out.error = "client error";
        return out;
    }
}

static void l_http_push_result(lua_State* L, const l_http_result& r) {
    lua_newtable(L);
    lua_pushboolean(L, r.ok ? 1 : 0);
    lua_setfield(L, -2, "ok");
    if (r.ok) {
        lua_pushnumber(L, (double)r.status);
        lua_setfield(L, -2, "status");
        lua_pushlstring(L, r.body.data(), r.body.size());
        lua_setfield(L, -2, "body");
        lua_newtable(L);
        for (auto& h : r.headers) {
            lua_pushstring(L, h.second.c_str());
            lua_setfield(L, -2, h.first.c_str());
        }
        lua_setfield(L, -2, "headers");
    } else {
        lua_pushstring(L, r.error.c_str());
        lua_setfield(L, -2, "error");
        lua_pushnumber(L, (double)r.error_code);
        lua_setfield(L, -2, "error_code");
    }
}

static void l_http_run_async(std::shared_ptr<l_http_options> opts, int ref, uint64_t generation) noexcept {
    l_http_result result;
    try {
        result = l_http_perform(*opts);
    } catch (const std::exception& e) {
        result.ok = false;
        result.error = e.what() ? e.what() : "native HTTP worker exception";
        result.error_code = -1;
    } catch (...) {
        result.ok = false;
        result.error = "unknown native HTTP worker exception";
        result.error_code = -1;
    }
    bool queued = false;
    try {
        queued = rt_queue_deferred(ref, generation, [result = std::move(result)](lua_State* L2) {
            l_http_push_result(L2, result);
        });
    } catch (...) {
        queued = false;
    }
    if (!queued) {
        rt_release_registry_ref(ref, generation);
        try { rt_append_output("HTTP async result was discarded because the Lua runtime is unavailable"); } catch (...) {}
    }
}

static bool l_http_start_async(lua_State* L, std::shared_ptr<l_http_options> opts, int ref) {
    uint64_t generation = g_rt.state_generation.load(std::memory_order_acquire);
    if (!rt_register_async_ref(ref, generation)) {
        luaL_unref(L, LUA_REGISTRYINDEX, ref);
        return false;
    }
    try {
        std::thread([opts = std::move(opts), ref, generation]() noexcept {
            l_http_run_async(opts, ref, generation);
        }).detach();
        return true;
    } catch (...) {
        rt_release_registry_ref(ref, generation);
        return false;
    }
}

static int l_http_request(lua_State* L) {
    l_http_options o;
    l_http_read_options(L, 1, o);
    l_http_check_options(L, o);
    l_http_push_result(L, l_http_perform(o));
    return 1;
}

static int l_http_request_async(lua_State* L) {
    l_http_options o;
    l_http_read_options(L, 1, o);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    l_http_check_options(L, o);
    auto opts = std::make_shared<l_http_options>(std::move(o));
    lua_pushvalue(L, 2);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    if (!l_http_start_async(L, opts, ref)) return luaL_error(L, "http async runtime is unavailable");
    lua_pushboolean(L, 1);
    return 1;
}

static int l_http_set_ssl_verify(lua_State* L) {
    if (lua_gettop(L) >= 1) g_http_ssl_verify.store(lua_toboolean(L, 1) != 0);
    lua_pushboolean(L, g_http_ssl_verify.load() ? 1 : 0);
    return 1;
}

static int l_http_set_ca_file(lua_State* L) {
    std::lock_guard<std::mutex> lk(g_http_ca_mtx);
    if (lua_gettop(L) >= 1 && lua_isstring(L, 1)) {
        std::string path = l_http_resolve_ca(lua_tostring(L, 1));
        struct stat st;
        if (path.empty() || stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
            return luaL_error(L, "http.set_ca_file: certificate file not found: %s", path.c_str());
        g_http_ca_file = path;
    } else {
        g_http_ca_file.clear();
    }
    lua_pushboolean(L, 1);
    return 1;
}

static int l_http_get(lua_State* L) {
    l_http_options o;
    o.ssl_verify = g_http_ssl_verify.load();
    o.ca_file = l_http_current_ca_file();
    o.url = luaL_checkstring(L, 1);
    if (lua_istable(L, 2)) {
        lua_pushvalue(L, 2);
        l_http_options tmp;
        l_http_read_options(L, lua_gettop(L), tmp);
        lua_pop(L, 1);
        o.headers = std::move(tmp.headers);
    }
    if (lua_isnumber(L, 3)) o.timeout = lua_tonumber(L, 3);
    o.method = "GET";
    l_http_check_options(L, o);
    l_http_push_result(L, l_http_perform(o));
    return 1;
}

static int l_http_get_async(lua_State* L) {
    l_http_options o;
    o.ssl_verify = g_http_ssl_verify.load();
    o.ca_file = l_http_current_ca_file();
    o.url = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    o.method = "GET";
    l_http_check_options(L, o);
    auto opts = std::make_shared<l_http_options>(std::move(o));
    lua_pushvalue(L, 2);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    if (!l_http_start_async(L, opts, ref)) return luaL_error(L, "http async runtime is unavailable");
    lua_pushboolean(L, 1);
    return 1;
}

static int l_http_post(lua_State* L) {
    l_http_options o;
    o.ssl_verify = g_http_ssl_verify.load();
    o.ca_file = l_http_current_ca_file();
    o.url = luaL_checkstring(L, 1);
    if (lua_isstring(L, 2)) {
        size_t n = 0;
        const char* b = lua_tolstring(L, 2, &n);
        o.body.assign(b, n);
        o.content_type = "application/json";
    }
    if (lua_istable(L, 3)) {
        lua_pushvalue(L, 3);
        l_http_options tmp;
        l_http_read_options(L, lua_gettop(L), tmp);
        lua_pop(L, 1);
        o.headers = std::move(tmp.headers);
    }
    if (lua_isstring(L, 4)) o.content_type = lua_tostring(L, 4);
    o.method = "POST";
    l_http_check_options(L, o);
    l_http_push_result(L, l_http_perform(o));
    return 1;
}

static int l_http_post_async(lua_State* L) {
    l_http_options o;
    o.ssl_verify = g_http_ssl_verify.load();
    o.ca_file = l_http_current_ca_file();
    o.url = luaL_checkstring(L, 1);
    if (lua_isstring(L, 2)) {
        size_t n = 0;
        const char* b = lua_tolstring(L, 2, &n);
        o.body.assign(b, n);
        o.content_type = "application/json";
    }
    luaL_checktype(L, 3, LUA_TFUNCTION);
    o.method = "POST";
    l_http_check_options(L, o);
    auto opts = std::make_shared<l_http_options>(std::move(o));
    lua_pushvalue(L, 3);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    if (!l_http_start_async(L, opts, ref)) return luaL_error(L, "http async runtime is unavailable");
    lua_pushboolean(L, 1);
    return 1;
}

static void l_json_to_lua(lua_State* L, const nlohmann::json& j, int depth) {
    luaL_checkstack(L,4,"JSON nesting");
    if (depth > 64) {
        lua_pushnil(L);
        return;
    }
    switch (j.type()) {
        case nlohmann::json::value_t::null:
        case nlohmann::json::value_t::discarded:
            lua_pushnil(L);
            break;
        case nlohmann::json::value_t::boolean:
            lua_pushboolean(L, j.get<bool>() ? 1 : 0);
            break;
        case nlohmann::json::value_t::number_integer:
            lua_pushnumber(L, (lua_Number)j.get<lua_Integer>());
            break;
        case nlohmann::json::value_t::number_unsigned:
            lua_pushnumber(L, (lua_Number)j.get<uint64_t>());
            break;
        case nlohmann::json::value_t::number_float:
            lua_pushnumber(L, j.get<double>());
            break;
        case nlohmann::json::value_t::string:
            lua_pushlstring(L, j.get_ref<const std::string&>().data(), j.get_ref<const std::string&>().size());
            break;
        case nlohmann::json::value_t::array: {
            lua_newtable(L);
            int i = 0;
            for (const auto& item : j) {
                l_json_to_lua(L, item, depth + 1);
                lua_rawseti(L, -2, ++i);
            }
            break;
        }
        case nlohmann::json::value_t::object: {
            lua_newtable(L);
            for (auto it = j.begin(); it != j.end(); ++it) {
                lua_pushlstring(L, it.key().data(),it.key().size());
                l_json_to_lua(L, it.value(), depth + 1);
                lua_rawset(L, -3);
            }
            break;
        }
        default:
            lua_pushnil(L);
            break;
    }
}

static bool l_lua_to_json(lua_State* L, int idx, nlohmann::json& out, int depth);

static bool l_lua_table_is_array(lua_State* L, int idx) {
    size_t size=lua_objlen(L,idx), count=0;
    lua_pushnil(L);
    while(lua_next(L,idx)) {
        double key=lua_tonumber(L,-2);
        if(lua_type(L,-2)!=LUA_TNUMBER || !(key>=1 && key<=size && std::floor(key)==key)) {
            lua_pop(L,2);
            return false;
        }
        ++count;
        lua_pop(L,1);
    }
    return count>0 && count==size;
}

static bool l_lua_to_json(lua_State* L, int idx, nlohmann::json& out, int depth) {
    if (depth > 64 || !lua_checkstack(L,4)) return false;
    idx = idx < 0 && idx > LUA_REGISTRYINDEX ? lua_gettop(L) + idx + 1 : idx;
    switch (lua_type(L, idx)) {
        case LUA_TNIL:
            out = nullptr;
            return true;
        case LUA_TBOOLEAN:
            out = lua_toboolean(L, idx) != 0;
            return true;
        case LUA_TNUMBER:
            out = lua_tonumber(L, idx);
            return true;
        case LUA_TSTRING:
            out = std::string(lua_tostring(L, idx),lua_objlen(L,idx));
            return true;
        case LUA_TTABLE: {
            if (l_lua_table_is_array(L, idx)) {
                out = nlohmann::json::array();
                size_t n = (size_t)lua_objlen(L, idx);
                for (size_t i = 1; i <= n; i++) {
                    lua_rawgeti(L, idx, (lua_Integer)i);
                    nlohmann::json item;
                    if (!l_lua_to_json(L, -1, item, depth + 1)) {
                        lua_pop(L, 1);
                        return false;
                    }
                    lua_pop(L, 1);
                    out.push_back(std::move(item));
                }
                return true;
            }
            out = nlohmann::json::object();
            lua_pushnil(L);
            while (lua_next(L, idx)) {
                if (lua_type(L, -2) == LUA_TSTRING) {
                    nlohmann::json item;
                    bool ok = l_lua_to_json(L, -1, item, depth + 1);
                    if (ok) out[std::string(lua_tostring(L,-2),lua_objlen(L,-2))] = std::move(item);
                    if (!ok) {
                        lua_pop(L, 2);
                        return false;
                    }
                } else {
                    lua_pop(L,2);
                    return false;
                }
                lua_pop(L, 1);
            }
            return true;
        }
        default:
            return false;
    }
}

static int l_json_encode(lua_State* L) {
    nlohmann::json out;
    if (!l_lua_to_json(L, 1, out, 0)) return luaL_error(L, "json.encode: unsupported value");
    lua_pushstring(L, out.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace).c_str());
    return 1;
}

static int l_json_decode(lua_State* L) {
    size_t size=0;
    const char* text = luaL_checklstring(L, 1,&size);
    nlohmann::json parsed = nlohmann::json::parse(text,text+size, nullptr, false);
    if (parsed.is_discarded()) {
        lua_pushnil(L);
        lua_pushstring(L, "invalid json");
        return 2;
    }
    l_json_to_lua(L, parsed, 0);
    return 1;
}

static int l_json_index(lua_State* L) {
    const char* key = luaL_checkstring(L, 2);
    if (!strcmp(key, "encode") || !strcmp(key, "stringify")) {
        lua_pushcfunction(L, l_json_encode);
        return 1;
    }
    if (!strcmp(key, "decode") || !strcmp(key, "parse")) {
        lua_pushcfunction(L, l_json_decode);
        return 1;
    }
    return luaL_error(L, "json has no member '%s'", key);
}

static const char* fs_path_arg(lua_State* L, int index) {
    size_t size = 0;
    const char* path = luaL_checklstring(L,index,&size);
    if (std::memchr(path,0,size)) luaL_error(L,"fs: zero byte in path");
    return path;
}

static int l_fs_rename(lua_State* L) {
    auto from = fs_path_arg(L,1);
    auto to = fs_path_arg(L,2);
    if (!ws_rename(ws_sanitize_path(from,false),ws_sanitize_path(to,false))) {
        lua_pushnil(L);
        lua_pushstring(L,"fs.rename: check source and use a new workspace destination");
        return 2;
    }
    lua_pushboolean(L,1);
    return 1;
}

static int l_fs_list(lua_State* L) {
    const char* dir = lua_gettop(L) >= 1 && lua_isstring(L, 1) ? fs_path_arg(L, 1) : "";
    std::string prefix;
    if (*dir) {
        prefix = ws_sanitize_path(dir, false);
        if (prefix.empty()) return luaL_error(L, "fs.list: invalid directory");
        prefix += "/";
    }
    lua_newtable(L);
    int row = 0;
    for (const auto& e : ws_list()) {
        if (!prefix.empty() && e.path.rfind(prefix, 0) != 0) continue;
        std::string rel = e.path.substr(prefix.size());
        if (rel.find('/') != std::string::npos) continue;
        lua_newtable(L);
        lua_pushstring(L, e.path.c_str());
        lua_setfield(L, -2, "path");
        lua_pushstring(L, rel.c_str());
        lua_setfield(L, -2, "name");
        lua_pushboolean(L, e.is_dir ? 1 : 0);
        lua_setfield(L, -2, "dir");
        lua_pushboolean(L, e.path.size() > 4 && e.path.compare(e.path.size() - 4, 4, ".lua") == 0 ? 1 : 0);
        lua_setfield(L, -2, "lua");
        lua_pushnumber(L, (double)e.size);
        lua_setfield(L, -2, "size");
        lua_rawseti(L, -2, ++row);
    }
    return 1;
}

static int l_fs_read(lua_State* L) {
    const char* path = fs_path_arg(L, 1);
    std::string clean = ws_sanitize_path(path, false);
    if (clean.empty()) return luaL_error(L, "fs.read: invalid path");
    std::string data;
    if (!ws_read_file(clean, data)) {
        lua_pushnil(L);
        ws_parent parent(clean);
        struct stat st{};
        if (parent.fd >= 0 && !fstatat(parent.fd,parent.leaf.c_str(),&st,AT_SYMLINK_NOFOLLOW)) {
            if (!S_ISREG(st.st_mode)) lua_pushstring(L,"fs.read: expected a regular workspace file");
            else if (st.st_size > (long)ws_max_file_size) lua_pushstring(L,"fs.read: whole file exceeds 64 MiB, use a streaming reader");
            else lua_pushstring(L,"fs.read: cannot read workspace file");
        } else lua_pushfstring(L, "file not found: %s", clean.c_str());
        return 2;
    }
    lua_pushlstring(L, data.data(), data.size());
    return 1;
}

static int l_fs_write(lua_State* L) {
    const char* path = fs_path_arg(L, 1);
    size_t size = 0;
    const char* data = luaL_checklstring(L, 2, &size);
    std::string clean = ws_sanitize_path(path, false);
    if (clean.empty()) return luaL_error(L, "fs.write: invalid path");

    if (!ws_write_file(clean, std::string(data, size))) return luaL_error(L, "fs.write: failed to write");
    lua_pushboolean(L, 1);
    return 1;
}

static int l_asset_bundle_load_from_file(lua_State* L) {
    if (!mt_on_main_thread()) return luaL_error(L, "LoadFromFile requires the Unity main thread");
    const char* input = fs_path_arg(L, 1);
    if (!*input || *input == '/' || *input == '\\') return luaL_error(L, "Use a workspace-relative bundle path");
    const double crc_value = luaL_optnumber(L, 2, 0);
    const double offset_value = luaL_optnumber(L, 3, 0);
    if (!(crc_value >= 0 && crc_value <= UINT32_MAX && std::floor(crc_value) == crc_value))
        return luaL_error(L, "CRC must be an unsigned 32-bit integer");
    if (!(offset_value >= 0 && offset_value <= 9007199254740991.0 && std::floor(offset_value) == offset_value))
        return luaL_error(L, "Offset must be an exact non-negative integer");
    uint32_t crc = static_cast<uint32_t>(crc_value);
    uint64_t offset = static_cast<uint64_t>(offset_value);
    char path[PATH_MAX]{};
    {
        const auto full = ws_absolute(ws_sanitize_path(input, false));
        if (!full.empty() && full.size() < sizeof(path)) std::memcpy(path, full.c_str(), full.size());
    }
    struct stat status{};
    if (!path[0] || stat(path, &status) || !S_ISREG(status.st_mode))
        return luaL_error(L, "Bundle must be an existing workspace file without symlinks");
    if (status.st_size <= 0 || offset >= static_cast<uint64_t>(status.st_size))
        return luaL_error(L, "Bundle is empty or offset is outside the file");
    auto* klass = find_class_cached("UnityEngine.AssetBundle", "");
    if (!klass) return luaL_error(L, "UnityEngine.AssetBundle is unavailable in this player");
    for (int count = 3; count >= 1; --count) {
        if ((count < 3 && offset) || (count < 2 && crc)) continue;
        for (auto* method : find_candidates(klass, "LoadFromFile", count)) {
            if (!(method->flags & 0x10) || method->is_generic || !method->methodPointer ||
                type_full_name(bnm_method_parameter_type(method, 0)) != "System.String" ||
                (count >= 2 && type_full_name(bnm_method_parameter_type(method, 1)) != "System.UInt32") ||
                (count >= 3 && type_full_name(bnm_method_parameter_type(method, 2)) != "System.UInt64")) continue;
            void* args[] = {CreateMonoString(path), &crc, &offset};
            if (!args[0]) return luaL_error(L, "Could not allocate the bundle path");
            char error[384]{};
            auto* result = static_cast<Il2CppObject*>(invoke_raw(method, nullptr, args, error, sizeof(error)));
            if (error[0]) return luaL_error(L, "LoadFromFile: %s", error);
            if (result) push_object(L, result);
            else lua_pushnil(L);
            return 1;
        }
    }
    return luaL_error(L, "No compatible AssetBundle.LoadFromFile overload in this player");
}

static int l_fs_absolute(lua_State* L) {
    auto path = ws_absolute(ws_sanitize_path(fs_path_arg(L, 1), false));
    if (path.empty()) return luaL_error(L, "fs.absolute: use an existing workspace path without symlinks");
    lua_pushstring(L, path.c_str());
    return 1;
}

static int l_fs_exists(lua_State* L) {
    const char* path = fs_path_arg(L, 1);
    std::string clean = ws_sanitize_path(path, false);
    bool ok = false;
    if (!clean.empty()) {
        std::string full = ws_absolute(clean);
        struct stat st;
        ok = stat(full.c_str(), &st) == 0;
    }
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

static int l_fs_size(lua_State* L) {
    const char* path = fs_path_arg(L, 1);
    std::string clean = ws_sanitize_path(path, false);
    long size = -1;
    if (!clean.empty()) {
        std::string full = ws_absolute(clean);
        struct stat st;
        if (stat(full.c_str(), &st) == 0 && S_ISREG(st.st_mode)) size = (long)st.st_size;
    }
    if (size < 0) return luaL_error(L, "fs.size: file not found");
    lua_pushnumber(L, (double)size);
    return 1;
}

static int l_fs_delete(lua_State* L) {
    const char* path = fs_path_arg(L, 1);
    std::string clean = ws_sanitize_path(path, false);
    if (clean.empty() || !ws_delete(clean)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    lua_pushboolean(L, 1);
    return 1;
}

static int l_fs_mkdir(lua_State* L) {
    const char* path = fs_path_arg(L, 1);
    std::string clean = ws_sanitize_path(path, false);
    if (clean.empty() || !ws_make_folder(clean)) return luaL_error(L, "fs.mkdir: invalid folder name");
    lua_pushboolean(L, 1);
    return 1;
}

static int64_t l_bit_operand(lua_State* state, int index) {
    double value = luaL_checknumber(state, index);
    if (!std::isfinite(value) || value < -0x1p63 || value >= 0x1p63) {
        luaL_argerror(state, index, "integer is outside the signed 64-bit range");
        return 0;
    }
    return (int64_t)value;
}

static int l_bit_shift_count(lua_State* state) {
    double value = luaL_checknumber(state, 2);
    if (!std::isfinite(value) || value < 0 || std::floor(value) != value) {
        luaL_argerror(state, 2, "non-negative integer shift expected");
        return 0;
    }
    return value >= 64 ? 64 : (int)value;
}

static int l_bit_band(lua_State* L) {
    uint64_t acc = ~0ULL;
    for (int i = 1; i <= lua_gettop(L); i++) acc &= (uint64_t)l_bit_operand(L, i);
    lua_pushnumber(L, (lua_Number)(int64_t)acc);
    return 1;
}

static int l_bit_bor(lua_State* L) {
    uint64_t acc = 0;
    for (int i = 1; i <= lua_gettop(L); i++) acc |= (uint64_t)l_bit_operand(L, i);
    lua_pushnumber(L, (lua_Number)(int64_t)acc);
    return 1;
}

static int l_bit_bxor(lua_State* L) {
    uint64_t acc = 0;
    for (int i = 1; i <= lua_gettop(L); i++) acc ^= (uint64_t)l_bit_operand(L, i);
    lua_pushnumber(L, (lua_Number)(int64_t)acc);
    return 1;
}

static int l_bit_lshift(lua_State* L) {
    uint64_t v = (uint64_t)l_bit_operand(L, 1);
    int n = l_bit_shift_count(L);
    lua_pushnumber(L, (lua_Number)(int64_t)(n >= 64 ? 0 : v << n));
    return 1;
}

static int l_bit_rshift(lua_State* L) {
    uint64_t v = (uint64_t)l_bit_operand(L, 1);
    int n = l_bit_shift_count(L);
    lua_pushnumber(L, (lua_Number)(int64_t)(n >= 64 ? 0 : v >> n));
    return 1;
}

static int l_bit_arshift(lua_State* L) {
    int64_t v = l_bit_operand(L, 1);
    int n = l_bit_shift_count(L);
    lua_pushnumber(L, (lua_Number)(n >= 64 ? (v < 0 ? -1 : 0) : v >> n));
    return 1;
}

static int l_bit_bnot(lua_State* L) {
    uint64_t v = (uint64_t)l_bit_operand(L, 1);
    lua_pushnumber(L, (lua_Number)(int64_t)~v);
    return 1;
}

static void l_b64_encode(lua_State* L, const uint8_t* data, size_t size) {
    static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((size + 2) / 3 * 4);
    for (size_t i = 0; i < size; i += 3) {
        uint32_t chunk = (uint32_t)data[i] << 16;
        if (i + 1 < size) chunk |= (uint32_t)data[i + 1] << 8;
        if (i + 2 < size) chunk |= data[i + 2];
        out += table[(chunk >> 18) & 63];
        out += table[(chunk >> 12) & 63];
        out += i + 1 < size ? table[(chunk >> 6) & 63] : '=';
        out += i + 2 < size ? table[chunk & 63] : '=';
    }
    lua_pushlstring(L, out.data(), out.size());
}

static int l_b64_encode_fn(lua_State* L) {
    size_t size = 0;
    const char* data = luaL_checklstring(L, 1, &size);
    l_b64_encode(L, (const uint8_t*)data, size);
    return 1;
}

static int l_b64_decode_fn(lua_State* L) {
    size_t size = 0;
    const char* data = luaL_checklstring(L, 1, &size);
    auto value_of = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };
    std::string out;
    out.reserve(size / 4 * 3 + 3);
    uint32_t chunk = 0;
    int bits = 0;
    for (size_t i = 0; i < size; i++) {
        char c = data[i];
        if (c == '=') break;
        int v = value_of(c);
        if (v < 0) continue;
        chunk = (chunk << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out += (char)((chunk >> bits) & 0xFF);
        }
    }
    lua_pushlstring(L, out.data(), out.size());
    return 1;
}

static size_t l_mem_count_arg(lua_State* L, int idx, const char* who, size_t limit) {
    const lua_Number value = luaL_checknumber(L, idx);
    if (!(value >= 0) || std::floor(value) != value || value > static_cast<lua_Number>(limit))
        luaL_error(L, "%s: expected an integer from 0 to %d", who, static_cast<int>(limit));
    return static_cast<size_t>(value);
}

static int l_mem_read_int(lua_State* L, int size, bool floating, bool is_signed) {
    uintptr_t addr = lua_check_address(L, 1);
    if (!address_plausible(addr)) {
        lua_pushnil(L);
        return 1;
    }
    if (floating && size == 4) {
        float value = 0.0f;
        if (!safe_copy_bytes(reinterpret_cast<const void*>(addr), &value, sizeof(value))) {
            lua_pushnil(L);
            return 1;
        }
        lua_pushnumber(L, value);
        return 1;
    }
    if (floating && size == 8) {
        double value = 0.0;
        if (!safe_copy_bytes(reinterpret_cast<const void*>(addr), &value, sizeof(value))) {
            lua_pushnil(L);
            return 1;
        }
        lua_pushnumber(L, value);
        return 1;
    }
    uint64_t v = 0;
    if (!safe_copy_bytes(reinterpret_cast<const void*>(addr), &v, static_cast<size_t>(size))) {
        lua_pushnil(L);
        return 1;
    }
    if (is_signed && size < 8) {
        uint64_t sign = 1ULL << (size * 8 - 1);
        if (v & sign) v |= ~((sign << 1) - 1);
    }
    if (size == 8 && is_signed) lua_push_int64_exact(L, static_cast<int64_t>(v));
    else if (size == 8) lua_push_uint64_exact(L, v);
    else lua_pushnumber(L, static_cast<lua_Number>(static_cast<int64_t>(v)));
    return 1;
}

static int l_mem_read8(lua_State* L) { return l_mem_read_int(L, 1, false, true); }
static int l_mem_read16(lua_State* L) { return l_mem_read_int(L, 2, false, true); }
static int l_mem_read32(lua_State* L) { return l_mem_read_int(L, 4, false, true); }
static int l_mem_read64(lua_State* L) { return l_mem_read_int(L, 8, false, true); }
static int l_mem_read_float(lua_State* L) { return l_mem_read_int(L, 4, true, false); }
static int l_mem_read_double(lua_State* L) { return l_mem_read_int(L, 8, true, false); }

static int l_mem_read_bytes(lua_State* L) {
    uintptr_t addr = lua_check_address(L, 1);
    const size_t len = l_mem_count_arg(L, 2, "memory.read_bytes: length", 65536);
    if (!address_plausible(addr) || addr > UINTPTR_MAX - len) {
        lua_pushnil(L);
        return 1;
    }
    std::string data(len, '\0');
    size_t offset = 0;
    while (offset < data.size()) {
        size_t chunk = std::min<size_t>(4096, data.size() - offset);
        if (!safe_copy_bytes(reinterpret_cast<const void*>(addr + offset), data.data() + offset, chunk)) {
            lua_pushnil(L);
            return 1;
        }
        offset += chunk;
    }
    lua_pushlstring(L, data.data(), data.size());
    return 1;
}

static int l_mem_read_string(lua_State* L) {
    uintptr_t addr = lua_check_address(L, 1);
    const size_t limit = lua_isnoneornil(L, 2) ? 256 : std::min<size_t>(l_mem_count_arg(L, 2, "memory.read_string: max", 1u << 30), 65536);
    if (!address_plausible(addr) || addr > UINTPTR_MAX - limit) {
        lua_pushnil(L);
        return 1;
    }
    std::string out;
    char buffer[4096];
    size_t offset = 0;
    while (offset < limit) {
        const size_t to_page_end = 4096 - ((addr + offset) & 4095);
        size_t chunk = std::min({sizeof(buffer), limit - offset, to_page_end});
        if (!safe_copy_bytes(reinterpret_cast<const void*>(addr + offset), buffer, chunk)) break;
        const void* terminator = memchr(buffer, '\0', chunk);
        size_t count = terminator ? static_cast<const char*>(terminator) - buffer : chunk;
        out.append(buffer, count);
        offset += count;
        if (terminator) break;
        offset += chunk - count;
    }
    lua_pushlstring(L, out.data(), out.size());
    return 1;
}

static void l_mem_write_raw(lua_State* L, uintptr_t addr, const void* data, size_t size) {
    if (!address_plausible(addr) || size > 65536 || addr > UINTPTR_MAX - size ||
        !safe_write_bytes(reinterpret_cast<void*>(addr), data, size))
        luaL_error(L, "memory.write: destination range is invalid or not writable");
}

static bool l_mem_parse_u64(lua_State* L, int index, uint64_t& value) {
    if (lua_type(L, index) != LUA_TSTRING) return false;
    const char* text = lua_tostring(L, index);
    if (!text || !*text) return false;
    errno = 0;
    char* end = nullptr;
    if (*text == '-') {
        long long parsed = strtoll(text, &end, 10);
        if (errno == ERANGE || end == text || !end || *end != '\0') return false;
        value = static_cast<uint64_t>(static_cast<int64_t>(parsed));
        return true;
    }
    int base = text[0] == '0' && (text[1] == 'x' || text[1] == 'X') ? 16 : 10;
    unsigned long long parsed = strtoull(text, &end, base);
    if (errno == ERANGE || end == text || !end || *end != '\0') return false;
    value = static_cast<uint64_t>(parsed);
    return true;
}

static int l_mem_write_int(lua_State* L, int size, bool floating) {
    uintptr_t addr = lua_check_address(L, 1);
    if (floating) {
        double n = luaL_checknumber(L, 2);
        if (size == 4) {
            float f = (float)n;
            l_mem_write_raw(L, addr, &f, 4);
        } else {
            l_mem_write_raw(L, addr, &n, 8);
        }
        return 0;
    }
    if (size == 8) {
        uint64_t value = 0;
        if (auto* address = as_pointer(L, 2)) value = *address;
        else if (lua_type(L, 2) == LUA_TSTRING) {
            if (!l_mem_parse_u64(L, 2, value)) return luaL_error(L, "memory.write64: expected a valid signed decimal or unsigned decimal/hex string");
        } else {
            double number = luaL_checknumber(L, 2);
            if (!std::isfinite(number) || number < -9223372036854775808.0 || number >= 18446744073709551616.0)
                return luaL_error(L, "memory.write64: number is outside the 64-bit range; use a string for exact values");
            value = number < 0.0 ? static_cast<uint64_t>(static_cast<int64_t>(number)) : static_cast<uint64_t>(number);
        }
        l_mem_write_raw(L, addr, &value, sizeof(value));
        return 0;
    }
    const lua_Number number = luaL_checknumber(L, 2);
    const lua_Number low = -std::ldexp(1.0, size * 8 - 1), high = std::ldexp(1.0, size * 8);
    if (!(number >= low && number < high) || std::floor(number) != number)
    {
        char text[160];
        snprintf(text, sizeof(text), "memory.write%d: value must be an integer from %.0f to %.0f", size * 8, low, high - 1);
        return luaL_error(L, "%s", text);
    }
    const int64_t n = static_cast<int64_t>(number);
    l_mem_write_raw(L, addr, &n, (size_t)size);
    return 0;
}

static int l_mem_write8(lua_State* L) { return l_mem_write_int(L, 1, false); }
static int l_mem_write16(lua_State* L) { return l_mem_write_int(L, 2, false); }
static int l_mem_write32(lua_State* L) { return l_mem_write_int(L, 4, false); }
static int l_mem_write64(lua_State* L) { return l_mem_write_int(L, 8, false); }
static int l_mem_write_float(lua_State* L) { return l_mem_write_int(L, 4, true); }
static int l_mem_write_double(lua_State* L) { return l_mem_write_int(L, 8, true); }

static int l_mem_write_bytes(lua_State* L) {
    uintptr_t addr = lua_check_address(L, 1);
    size_t size = 0;
    const char* data = luaL_checklstring(L, 2, &size);
    if (size > 65536) return luaL_error(L, "memory.write_bytes: data too large");
    l_mem_write_raw(L, addr, data, size);
    lua_pushboolean(L, 1);
    return 1;
}

static int l_mem_write_floats(lua_State* L) {
    uintptr_t addr = lua_check_address(L, 1);
    std::vector<float> values;
    if (lua_istable(L, 2)) {
        size_t count = lua_objlen(L, 2);
        if (count > 16384) return luaL_error(L, "memory.write_floats: maximum size is 65536 bytes");
        values.resize(count);
        for (size_t i = 0; i < count; ++i) {
            lua_rawgeti(L, 2, static_cast<int>(i + 1));
            if (lua_type(L, -1) != LUA_TNUMBER) return luaL_error(L, "memory.write_floats: expected a number at index %d", static_cast<int>(i + 1));
            values[i] = static_cast<float>(lua_tonumber(L, -1));
            lua_pop(L, 1);
        }
    } else if (lua_isstring(L, 2)) {
        size_t size = 0;
        const char* data = lua_tolstring(L, 2, &size);
        if (size > 65536) return luaL_error(L, "memory.write_floats: data too large");
        if (size % 4 != 0) return luaL_error(L, "memory.write_floats: binary string length must be a multiple of 4");
        values.resize(size / 4);
        memcpy(values.data(), data, size);
    } else {
        return luaL_error(L, "memory.write_floats: table or binary string expected");
    }
    if (values.empty()) {
        lua_pushnumber(L, 0);
        return 1;
    }
    size_t byte_count = values.size() * sizeof(float);
    if (byte_count > 65536 || !address_plausible(addr) || addr > UINTPTR_MAX - byte_count ||
        !safe_write_bytes(reinterpret_cast<void*>(addr), values.data(), byte_count))
        return luaL_error(L, "memory.write_floats: destination range is invalid or not writable");
    lua_pushnumber(L, (double)values.size());
    return 1;
}

static int l_mem_read_floats(lua_State* L) {
    uintptr_t addr = lua_check_address(L, 1);
    const size_t count = l_mem_count_arg(L, 2, "memory.read_floats: count", 1000000);
    size_t byte_count = count * sizeof(float);
    std::vector<float> values(count);
    if (count > 0) {
        if (!address_plausible(addr) || addr > UINTPTR_MAX - byte_count) {
            lua_pushnil(L);
            return 1;
        }
        size_t offset = 0;
        while (offset < byte_count) {
            size_t chunk = std::min<size_t>(4096, byte_count - offset);
            if (!safe_copy_bytes(reinterpret_cast<const void*>(addr + offset), reinterpret_cast<uint8_t*>(values.data()) + offset, chunk)) {
                lua_pushnil(L);
                return 1;
            }
            offset += chunk;
        }
    }
    lua_newtable(L);
    for (size_t i = 0; i < count; ++i) {
        lua_pushnumber(L, values[i]);
        lua_rawseti(L, -2, static_cast<int>(i + 1));
    }
    return 1;
}

static bool l_mem_query_mapping(uintptr_t range_start, uintptr_t range_end, int& protection) {
    FILE* maps = fopen("/proc/self/maps", "r");
    if (!maps) return false;
    char line[512];
    bool found = false;
    while (fgets(line, sizeof(line), maps)) {
        unsigned long long map_start = 0;
        unsigned long long map_end = 0;
        char permissions[5] = {};
        if (sscanf(line, "%llx-%llx %4s", &map_start, &map_end, permissions) != 3) continue;
        if (range_start < static_cast<uintptr_t>(map_start) || range_end > static_cast<uintptr_t>(map_end)) continue;
        protection = 0;
        if (permissions[0] == 'r') protection |= PROT_READ;
        if (permissions[1] == 'w') protection |= PROT_WRITE;
        if (permissions[2] == 'x') protection |= PROT_EXEC;
        found = (protection & PROT_READ) != 0;
        break;
    }
    fclose(maps);
    return found;
}

static const char* l_mem_write_code(uintptr_t addr, const uint8_t* data, size_t size, bool need_exec) {
    if (!size || size > 4096 || !address_plausible(addr) || addr > UINTPTR_MAX - size) return "invalid address range";
    const uintptr_t page_mask = static_cast<uintptr_t>(getpagesize()) - 1;
    const uintptr_t page_start = addr & ~page_mask;
    const uintptr_t range_end = addr + size;
    if (range_end > UINTPTR_MAX - page_mask) return "address range overflow";
    const uintptr_t page_end = (range_end + page_mask) & ~page_mask;
    int original_protection = 0;
    if (!l_mem_query_mapping(page_start, page_end, original_protection)) return "range is not inside one readable mapping";
    if (need_exec && !(original_protection & PROT_EXEC)) return "range is not inside one executable mapping";
    const size_t span = static_cast<size_t>(page_end - page_start);
    if (mprotect(reinterpret_cast<void*>(page_start), span, original_protection | PROT_WRITE) != 0) return "mprotect failed";
    const bool write_ok = safe_write_bytes(reinterpret_cast<void*>(addr), data, size);
    const int restore_status = mprotect(reinterpret_cast<void*>(page_start), span, original_protection);
    __builtin___clear_cache(reinterpret_cast<char*>(addr), reinterpret_cast<char*>(range_end));
    return write_ok && restore_status == 0 ? nullptr : "write or protection restore failed";
}

static int l_mem_nop(lua_State* L) {
    uintptr_t addr = lua_check_address(L, 1);
    lua_Integer len = static_cast<lua_Integer>(luaL_checknumber(L, 2));
    if (len <= 0 || len > 1024 || len % 4 != 0) return luaL_error(L, "memory.nop: length must be a multiple of 4 within 1..1024");
    if (addr % 4 != 0) return luaL_error(L, "memory.nop: address must be 4-byte aligned");
    std::string code;
    for (lua_Integer i = 0; i < len; i += 4) code.append("\x1F\x20\x03\xD5", 4);
    if (const char* error = l_mem_write_code(addr, reinterpret_cast<const uint8_t*>(code.data()), code.size(), true))
        return luaL_error(L, "memory.nop: %s", error);
    lua_pushboolean(L, 1);
    return 1;
}

struct l_patch_record {
    uintptr_t address;
    std::string original, patched;
};
static std::mutex g_patch_mutex;
static std::vector<l_patch_record> g_patches;

static bool l_patch_parse(lua_State* L, int idx, std::string& out) {
    if (lua_type(L, idx) == LUA_TTABLE) {
        const int count = static_cast<int>(lua_objlen(L, idx));
        for (int i = 1; i <= count; ++i) {
            lua_rawgeti(L, idx, i);
            const lua_Number value = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : -1;
            lua_pop(L, 1);
            if (value < 0 || value > 255 || std::floor(value) != value) return false;
            out.push_back(static_cast<char>(static_cast<int>(value)));
        }
        return !out.empty();
    }
    size_t size = 0;
    const char* text = luaL_checklstring(L, idx, &size);
    std::string_view view(text, size);
    if (view == "nop") { out.assign("\x1F\x20\x03\xD5", 4); return true; }
    if (view == "ret") { out.assign("\xC0\x03\x5F\xD6", 4); return true; }
    if (view == "true") { out.assign("\x20\x00\x80\x52\xC0\x03\x5F\xD6", 8); return true; }
    if (view == "false") { out.assign("\x00\x00\x80\x52\xC0\x03\x5F\xD6", 8); return true; }
    int high = -1;
    for (size_t i = 0; i < size; ++i) {
        const char c = text[i];
        if (c == ' ' || c == ',' || c == '\t' || c == '\n' || c == '\r') { if (high >= 0) return false; continue; }
        if (c == '0' && i + 1 < size && (text[i + 1] == 'x' || text[i + 1] == 'X') && high < 0) { ++i; continue; }
        if (c == '\\' && i + 1 < size && text[i + 1] == 'x' && high < 0) { ++i; continue; }
        const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0) return false;
        if (high < 0) high = digit;
        else { out.push_back(static_cast<char>(high * 16 + digit)); high = -1; }
    }
    return high < 0 && !out.empty();
}

static int l_mem_patch(lua_State* L) {
    const uintptr_t addr = lua_check_address(L, 1);
    std::string data;
    if (!l_patch_parse(L, 2, data)) return luaL_error(L, "memory.patch: bytes must be hex text like \"1F 20 03 D5\", a table of 0..255, or nop/ret/true/false");
    if (data.size() > 4096) return luaL_error(L, "memory.patch: at most 4096 bytes");
    std::string original(data.size(), '\0');
    if (!safe_copy_bytes(reinterpret_cast<const void*>(addr), original.data(), original.size())) return luaL_error(L, "memory.patch: address is not readable");
    std::lock_guard<std::mutex> lock(g_patch_mutex);
    l_patch_record* existing = nullptr;
    for (auto& record : g_patches) {
        if (record.address == addr && record.patched.size() == data.size()) existing = &record;
        else if (addr < record.address + record.patched.size() && record.address < addr + data.size())
        {
            char text[96];
            snprintf(text, sizeof(text), "memory.patch: overlaps a patch at 0x%llX, restore it first", static_cast<unsigned long long>(record.address));
            return luaL_error(L, "%s", text);
        }
    }
    if (const char* error = l_mem_write_code(addr, reinterpret_cast<const uint8_t*>(data.data()), data.size(), false))
        return luaL_error(L, "memory.patch: %s", error);
    if (existing) existing->patched = data;
    else g_patches.push_back({addr, std::move(original), data});
    const auto& kept = existing ? *existing : g_patches.back();
    lua_pushlstring(L, kept.original.data(), kept.original.size());
    return 1;
}

static int l_mem_restore(lua_State* L) {
    const bool all = lua_isnoneornil(L, 1) || (lua_type(L, 1) == LUA_TSTRING && !strcmp(lua_tostring(L, 1), "all"));
    const uintptr_t addr = all ? 0 : lua_check_address(L, 1);
    std::lock_guard<std::mutex> lock(g_patch_mutex);
    lua_Integer restored = 0;
    for (size_t i = g_patches.size(); i-- > 0;) {
        if (!all && g_patches[i].address != addr) continue;
        const auto& record = g_patches[i];
        if (l_mem_write_code(record.address, reinterpret_cast<const uint8_t*>(record.original.data()), record.original.size(), false)) continue;
        g_patches.erase(g_patches.begin() + static_cast<std::ptrdiff_t>(i));
        ++restored;
    }
    lua_pushinteger(L, restored);
    return 1;
}

static int l_mem_patches(lua_State* L) {
    std::lock_guard<std::mutex> lock(g_patch_mutex);
    lua_createtable(L, static_cast<int>(g_patches.size()), 0);
    int index = 1;
    for (const auto& record : g_patches) {
        lua_createtable(L, 0, 3);
        char text[24];
        snprintf(text, sizeof(text), "0x%llX", static_cast<unsigned long long>(record.address));
        lua_pushstring(L, text);
        lua_setfield(L, -2, "address");
        lua_pushlstring(L, record.original.data(), record.original.size());
        lua_setfield(L, -2, "original");
        lua_pushlstring(L, record.patched.data(), record.patched.size());
        lua_setfield(L, -2, "patched");
        lua_rawseti(L, -2, index++);
    }
    return 1;
}

static int l_mem_index(lua_State* L) {
    const char* key = luaL_checkstring(L, 2);
    struct entry {
        const char* name;
        lua_CFunction fn;
    };
    static const entry table[] = {
            {"read8", l_mem_read8}, {"read16", l_mem_read16}, {"read32", l_mem_read32}, {"read64", l_mem_read64},
            {"read_float", l_mem_read_float}, {"read_double", l_mem_read_double},
            {"read_bytes", l_mem_read_bytes}, {"read_string", l_mem_read_string},
            {"write8", l_mem_write8}, {"write16", l_mem_write16}, {"write32", l_mem_write32}, {"write64", l_mem_write64},
            {"write_float", l_mem_write_float}, {"write_double", l_mem_write_double},
            {"write_bytes", l_mem_write_bytes}, {"write_floats", l_mem_write_floats}, {"read_floats", l_mem_read_floats}, {"nop", l_mem_nop},
            {"patch", l_mem_patch}, {"restore", l_mem_restore}, {"patches", l_mem_patches},
            {nullptr, nullptr}
    };
    for (const entry* e = table; e->name; e++) {
        if (!strcmp(key, e->name)) {
            lua_pushcfunction(L, e->fn);
            return 1;
        }
    }
    return luaL_error(L, "memory has no member '%s'", key);
}

static int l_enum_values(lua_State* L) {
    Il2CppClass* klass = class_from_arg(L, 1);
    if (!class_metadata_readable(klass)) return luaL_error(L, "enum class not found or invalid");
    auto& m = BNM::Internal::il2cppMethods;
    if (!m.il2cpp_field_static_get_value) return luaL_error(L, "static field access is unavailable");
    if (m.il2cpp_runtime_class_init) m.il2cpp_runtime_class_init(klass);
    value_kind enum_kind = enum_underlying_kind(klass);
    if (!kind_is_numeric(enum_kind)) return luaL_error(L, "enum underlying type is unsupported");
    lua_newtable(L);
    try {
        Class c(klass);
        for (auto& f : c.GetFields(false)) {
            auto* fi = f.GetInfo();
            if (!field_metadata_readable(fi) || !(fi->type->attrs & 0x10)) continue;
            char field_name[512];
            if (!safe_copy_cstring(fi->name, field_name, sizeof(field_name)) || safe_cstring_equals(field_name, "value__")) continue;
            value_slot value{};
            m.il2cpp_field_static_get_value(fi, value.bytes);
            push_from_memory(L, enum_kind, value.bytes);
            lua_setfield(L, -2, field_name);
        }
    } catch (...) {
    }
    return 1;
}

static int l_enum_name(lua_State* L) {
    Il2CppClass* klass = class_from_arg(L, 1);
    if (!class_metadata_readable(klass)) return luaL_error(L, "enum class not found or invalid");
    lua_Number wanted = luaL_checknumber(L, 2);
    value_kind enum_kind = enum_underlying_kind(klass);
    if (!kind_is_numeric(enum_kind)) return luaL_error(L, "enum underlying type is unsupported");
    auto& m = BNM::Internal::il2cppMethods;
    if (!m.il2cpp_field_static_get_value) return luaL_error(L, "static field access is unavailable");
    if (m.il2cpp_runtime_class_init) m.il2cpp_runtime_class_init(klass);
    try {
        Class c(klass);
        for (auto& f : c.GetFields(false)) {
            auto* fi = f.GetInfo();
            if (!field_metadata_readable(fi) || !(fi->type->attrs & 0x10)) continue;
            char field_name[512];
            if (!safe_copy_cstring(fi->name, field_name, sizeof(field_name)) || safe_cstring_equals(field_name, "value__")) continue;
            value_slot value{};
            m.il2cpp_field_static_get_value(fi, value.bytes);
            double current = 0.0;
            switch (enum_kind) {
                case value_kind::int8: current = *(int8_t*)value.bytes; break;
                case value_kind::uint8: current = *(uint8_t*)value.bytes; break;
                case value_kind::int16: current = *(int16_t*)value.bytes; break;
                case value_kind::uint16: current = *(uint16_t*)value.bytes; break;
                case value_kind::int32: current = *(int32_t*)value.bytes; break;
                case value_kind::uint32: current = *(uint32_t*)value.bytes; break;
                case value_kind::int64: current = (double)*(int64_t*)value.bytes; break;
                case value_kind::uint64: current = (double)*(uint64_t*)value.bytes; break;
                default: break;
            }
            if (current == (double)wanted) {
                lua_pushstring(L, field_name);
                return 1;
            }
        }
    } catch (...) {
    }
    lua_pushnil(L);
    return 1;
}

static void l_push_array_element(lua_State* L, Il2CppClass* elem_class, const uint8_t* data, size_t elem_size) {
    value_kind k = kind_from_type(l_class_type(elem_class));
    if (k == value_kind::enumeration) k = enum_underlying_kind(elem_class);
    if (k == value_kind::string) {
        void* value = nullptr;
        memcpy(&value, data, sizeof(value));
        push_return(L, k, value);
        return;
    }
    if (k == value_kind::boolean) {
        lua_pushboolean(L, *data != 0);
        return;
    }
    if (kind_is_numeric(k) || kind_is_vector(k)) {
        push_from_memory(L, k, data);
        return;
    }
    if (bnm_type_is_value_type(l_class_type(elem_class))) {
        push_object(L, box_struct_value(elem_class, data));
        return;
    }
    Il2CppObject* ref = nullptr;
    memcpy(&ref, data, sizeof(ref));
    push_object(L, ref);
}

struct l_array_view {
    Il2CppObject* arr = nullptr;
    Il2CppClass* elem_class = nullptr;
    uint8_t* base = nullptr;
    int32_t length = 0;
    size_t elem_size = 0;
    bool elem_is_string = false;
    bool elem_is_value = false;
    value_kind elem_kind = value_kind::object;
};

static bool l_array_view_init(Il2CppObject* obj, l_array_view& view, bool validate_payload = true, size_t max_length = 1000000U) {
    uintptr_t addr = (uintptr_t)obj;
    if (!obj || !address_plausible(addr) || !is_readable_bytes(obj, sizeof(Il2CppObject))) return false;
    Il2CppClass* klass = nullptr;
    if (!safe_copy_bytes((const void*)addr, &klass, sizeof(klass)) || !class_metadata_readable(klass)) return false;
    Il2CppClass* elem_class = nullptr;
    decltype(klass->element_size) elem_size = 0;
    uint8_t rank = 0;
    il2cpp_array_size_t length = 0;
    static_assert(offsetof(Il2CppArray, max_length) == 3 * sizeof(void*));
    static_assert(offsetof(Il2CppArraySize, vector) == 4 * sizeof(void*));
    if (!safe_copy_bytes(&klass->element_class, &elem_class, sizeof(elem_class)) ||
        !safe_copy_bytes(&klass->element_size, &elem_size, sizeof(elem_size)) ||
        !safe_copy_bytes(&klass->rank, &rank, sizeof(rank)) ||
        !safe_copy_bytes((const void*)(addr + offsetof(Il2CppArray, max_length)), &length, sizeof(length)) ||
        !elem_class || !class_metadata_readable(elem_class) || rank != 1 || length > max_length) return false;
    if (!elem_size || elem_size > max_value_slot_bytes) return false;
    if ((size_t)length > SIZE_MAX / elem_size) return false;
    uintptr_t base_address = addr + offsetof(Il2CppArraySize, vector);
    if (base_address < addr) return false;
    size_t bytes = (size_t)length * elem_size;
    if (bytes > 16U * 1024U * 1024U || base_address > UINTPTR_MAX - bytes || (validate_payload && bytes && !is_readable_bytes((const void*)base_address, bytes))) return false;
    view.arr = obj;
    view.elem_class = elem_class;
    view.elem_size = elem_size;
    view.length = (int32_t)length;
    view.base = (uint8_t*)base_address;
    const Il2CppType* elem_type = l_class_type(elem_class);
    if (!type_metadata_readable(elem_type)) return false;
    view.elem_is_string = elem_type->type == IL2CPP_TYPE_STRING;
    view.elem_is_value = bnm_type_is_value_type(elem_type);
    view.elem_kind = view.elem_is_value ? kind_from_type(elem_type) : value_kind::object;
    if (view.elem_kind == value_kind::enumeration) view.elem_kind = enum_underlying_kind(elem_type);
    size_t expected = view.elem_is_value ? lua_type_storage_size(elem_type) : sizeof(void*);
    return expected && expected == elem_size;
}

static bool collection_view(lua_State* L, l_array_view& view) {
    bool is_ref = false;
    auto address = ref_address_at(L, 1, is_ref);
    Il2CppClass* klass = nullptr;
    if (!safe_copy_bytes((void*)address, &klass, sizeof(klass)) || !class_metadata_readable(klass)) return false;
    if (klass->rank == 1) return l_array_view_init((Il2CppObject*)address, view, false);
    auto* items = find_member(klass, "_items").field;
    auto* size = find_member(klass, "_size").field;
    auto valid = [&](FieldInfo* field, size_t width) {
        return field_metadata_readable(field) && !(field->type->attrs & 0x10) && field->offset >= (int)sizeof(Il2CppObject)
            && (size_t)field->offset + width <= klass->instance_size;
    };
    Il2CppObject* array = nullptr;
    int32_t count = 0;
    if (!valid(items, sizeof(array)) || !valid(size, sizeof(count))
        || !safe_copy_bytes((void*)(address + items->offset), &array, sizeof(array))
        || !safe_copy_bytes((void*)(address + size->offset), &count, sizeof(count))
        || !l_array_view_init(array, view, false) || count < 0 || count > view.length) return false;
    view.length = count;
    return true;
}

static int collection_read(lua_State* L, const l_array_view& view, int index) {
    if (index < 0 || index >= view.length) { lua_pushnil(L); return 1; }
    value_slot snapshot{};
    if (!safe_copy_bytes(view.base + (size_t)index * view.elem_size, snapshot.bytes, view.elem_size))
        return luaL_error(L, "collection element %d unreadable", index);
    l_push_array_element(L, view.elem_class, snapshot.bytes, view.elem_size);
    return 1;
}

static int collection_index(lua_State* L) {
    l_array_view view;
    if (!collection_view(L, view)) return luaL_error(L, "expected a vector array or List<T>");
    double index = luaL_checknumber(L, 2);
    if (!(index >= 0 && index < view.length && floor(index) == index)) { lua_pushnil(L); return 1; }
    return collection_read(L, view, (int)index);
}

static int collection_length(lua_State* L) {
    l_array_view view;
    if (!collection_view(L, view)) return luaL_error(L, "expected a vector array or List<T>");
    lua_pushinteger(L, view.length);
    return 1;
}

static int collection_next(lua_State* L) {
    l_array_view view;
    if (!collection_view(L, view)) return luaL_error(L, "collection is no longer readable");
    double next = luaL_checknumber(L, 2) + 1;
    if (!(next >= 0 && next < view.length)) return 0;
    lua_pushinteger(L, (int)next);
    collection_read(L, view, (int)next);
    return 2;
}

static int collection_pairs(lua_State* L) {
    if (!test_udata(L, 1, mt_ref)) {
        lua_pushvalue(L, lua_upvalueindex(1));
        lua_insert(L, 1);
        lua_call(L, lua_gettop(L) - 1, LUA_MULTRET);
        return lua_gettop(L);
    }
    lua_pushcfunction(L, collection_next);
    lua_pushvalue(L, 1);
    lua_pushinteger(L, -1);
    return 3;
}

static int l_to_table(lua_State* L) {
    l_array_view view;
    if (!collection_view(L, view)) { lua_pushnil(L); return 1; }
    if (view.length > 65536) return luaL_error(L, "to_table exceeds 65536 items, index the collection directly");
    lua_createtable(L, view.length, 0);
    for (int i = 0; i < view.length; ++i) {
        collection_read(L, view, i);
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}

static bool l_array_view_from(lua_State* L, int idx, l_array_view& view, const char* context) {
    bool is_ref = false;
    uintptr_t addr = ref_address_at(L, idx, is_ref);
    if (!addr || !l_array_view_init((Il2CppObject*)addr, view)) {
        luaL_error(L, "%s: object is not a valid one-dimensional il2cpp array", context);
        return false;
    }
    return true;
}

static void l_array_fill_element(lua_State* L, l_array_view& view, int table_index, int index, uint8_t* slot) {
    lua_rawgeti(L, table_index, index);
    if (lua_isnil(L, -1)) {
        memset(slot, 0, view.elem_size);
    } else if (view.elem_is_string && lua_isstring(L, -1)) {
        auto* s = CreateMonoString(lua_tostring(L, -1));
        memcpy(slot, &s, sizeof(s));
    } else if ((kind_is_numeric(view.elem_kind) || view.elem_kind == value_kind::boolean || kind_is_vector(view.elem_kind))
               && !test_udata(L, -1, mt_ref)) {
        value_slot value{};
        if (kind_is_vector(view.elem_kind) && lua_isnumber(L, -1)) {
            float component = (float)lua_tonumber(L, -1);
            for (size_t i = 0; i + 4 <= view.elem_size; i += 4) memcpy(value.bytes + i, &component, 4);
        } else lua_to_arg(L, -1, view.elem_kind, value);
        memcpy(slot, value.bytes, view.elem_size);
    } else {
        bool is_ref = false;
        uintptr_t target = ref_address_at(L, -1, is_ref);
        if (view.elem_is_value) {
            const uint8_t* src = nullptr;
            if (auto* r = (lua_ref*)test_udata(L, -1, mt_ref)) {
                if (r->inst && address_plausible(r->inst) && r->klass == view.elem_class && class_metadata_readable(r->klass)) {
                    size_t boxed_size = static_cast<size_t>(r->klass->instance_size);
                    if (boxed_size >= sizeof(Il2CppObject) && view.elem_size <= boxed_size - sizeof(Il2CppObject) &&
                        is_readable_bytes((const void*)r->inst, boxed_size))
                        src = (const uint8_t*)r->inst + sizeof(Il2CppObject);
                }
            } else if (target && address_plausible(target)) {
                src = (const uint8_t*)target;
            }
            if (!src || !is_readable_bytes(src, view.elem_size)) {
                lua_pop(L, 1);
                luaL_error(L, "array element %d does not match the expected value type or storage size", index);
                return;
            }
            memcpy(slot, src, view.elem_size);
        } else {
            auto* ref = (lua_ref*)test_udata(L, -1, mt_ref);
            if (!ref || !ref->inst || !ref_is_valid(ref)) luaL_error(L, "array element %d requires a live object", index);
            bool compatible = false;
            for (Class c(ref->klass); c.IsValid() && c.GetClass(); c = c.GetParent())
                if (c.GetClass() == view.elem_class) { compatible = true; break; }
            if (!compatible) luaL_error(L, "array element %d is not assignable to the requested class", index);
            memcpy(slot, &target, sizeof(target));
        }
    }
    lua_pop(L, 1);
}

static int l_list_dir(lua_State* L) {
    std::string resolved, error;
    std::vector<fs_item> items;
    if (!fs_list(luaL_optstring(L, 1, ""), resolved, items, error)) return luaL_error(L, "list_dir: %s", error.c_str());
    lua_createtable(L, (int)items.size(), 0);
    int index = 1;
    for (const auto& it : items) {
        lua_createtable(L, 0, 3);
        lua_pushstring(L, it.name.c_str());
        lua_setfield(L, -2, "name");
        lua_pushboolean(L, it.dir);
        lua_setfield(L, -2, "dir");
        lua_pushnumber(L, (double)it.size);
        lua_setfield(L, -2, "size");
        lua_rawseti(L, -2, index++);
    }
    return 1;
}

static int l_read_file(lua_State* L) {
    std::string data, error;
    long long total = 0;
    size_t max_bytes = lua_isnumber(L, 2) ? (size_t)lua_tonumber(L, 2) : 0;
    if (!fs_read(luaL_checkstring(L, 1), max_bytes, data, total, error)) return luaL_error(L, "read_file: %s", error.c_str());
    lua_pushlstring(L, data.data(), data.size());
    return 1;
}

static int l_file_exists(lua_State* L) {
    std::string resolved, error;
    lua_pushboolean(L, fs_resolve(luaL_checkstring(L, 1), resolved, error));
    return 1;
}

static int l_game_data_dir(lua_State* L) {
    lua_pushstring(L, fs_default_root().c_str());
    return 1;
}

static int l_new_struct(lua_State* L) {
    auto* klass = class_from_arg(L, 1);
    auto* type = class_metadata_readable(klass) ? l_class_type(klass) : nullptr;
    size_t size = struct_data_size(type);
    if (!size) return luaL_error(L, "expected a resolved value type up to 1024 bytes");
    bool fill = !lua_isnoneornil(L, 2);
    if (fill) luaL_checktype(L, 2, LUA_TTABLE);
    value_slot zero{};
    auto* boxed = box_struct_value(klass, zero.bytes);
    if (!boxed) return luaL_error(L, "il2cpp_value_box failed");
    push_object(L, boxed);
    auto* ref = (lua_ref*)luaL_checkudata(L, -1, mt_ref);
    if (!fill) return 1;
    lua_pushnil(L);
    while (lua_next(L, 2)) {
        if (lua_type(L, -2) != LUA_TSTRING) return luaL_error(L, "named struct fields expected");
        const char* name = lua_tostring(L, -2);
        std::string suggestion;
        auto* field = resolve_field(klass, name, true, suggestion).field;
        if (!field || (field->type->attrs & 0x10)) return luaL_error(L, "unknown instance field '%s', try '%s'", name, suggestion.c_str());
        write_field(L, ref, field, lua_gettop(L));
        lua_pop(L, 1);
    }
    return 1;
}

static int l_unbox(lua_State* L) {
    auto* ref = (lua_ref*)luaL_checkudata(L, 1, mt_ref);
    if (!ref->inst || !ref_is_valid(ref) || !struct_data_size(l_class_type(ref->klass)))
        return luaL_error(L, "expected a boxed value type");
    lua_newtable(L);
    for (auto& f : Class(ref->klass).GetFields(false)) {
        auto* field = f.GetInfo();
        if (!field_metadata_readable(field) || (field->type->attrs & 0x10)) continue;
        read_field(L, ref, field);
        lua_setfield(L, -2, field->name);
    }
    return 1;
}

static int l_make_array(lua_State* L) {
    Il2CppClass* elem_class = class_from_arg(L, 1);
    if (!class_metadata_readable(elem_class)) return luaL_error(L, "element class not found or invalid");
    if (lua_isnoneornil(L, 2)) { lua_settop(L, 1); lua_newtable(L); }
    luaL_checktype(L, 2, LUA_TTABLE);
    size_t requested = lua_objlen(L, 2);
    if (requested > 1000000U) return luaL_error(L, "array allocation exceeds the one-million-element safety limit");
    size_t stride = lua_type_storage_size(l_class_type(elem_class));
    if (!stride || stride > max_value_slot_bytes || requested > 16U*1024U*1024U/stride)
        return luaL_error(L, "unsupported array layout or payload over 16 MiB");
    auto& m = BNM::Internal::il2cppMethods;
    if (!m.il2cpp_array_new) return luaL_error(L, "il2cpp_array_new unavailable");
    auto* arr = (Il2CppObject*)m.il2cpp_array_new(elem_class, (il2cpp_array_size_t)requested);
    if (!arr) return luaL_error(L, "array allocation failed");
    lua_scene_gc_handle_guard root;
    root.handle = new_handle(arr);
    if (!root.handle) return luaL_error(L, "could not root allocated array");
    l_array_view view;
    if (!l_array_view_init(arr, view))
        return luaL_error(L, "array allocation returned invalid metadata: array header is unreadable");
    if (view.length < (int32_t)requested)
        return luaL_error(L, "array allocation returned invalid metadata: length %d < %d", (int)view.length, (int)requested);
    if (view.elem_class != elem_class) return luaL_error(L, "array element type mismatch");
    for (size_t i = 0; i < requested; i++)
        l_array_fill_element(L, view, 2, (int)i + 1, view.base + i * view.elem_size);
    push_object(L, arr);
    return 1;
}

static int l_array_set(lua_State* L) {
    l_array_view view;
    l_array_view_from(L, 1, view, "array_set");
    luaL_checktype(L, 2, LUA_TTABLE);
    int start = lua_gettop(L) >= 3 && lua_isnumber(L, 3) ? (int)lua_tonumber(L, 3) : 0;
    if (start < 0 || start >= view.length) return luaL_error(L, "array_set: start offset %d out of range (length %d)", start, (int)view.length);
    size_t requested = lua_objlen(L, 2);
    if (requested > (size_t)(view.length - start)) return luaL_error(L, "array_set: table of %d elements does not fit at offset %d (length %d)", (int)std::min<size_t>(requested, INT_MAX), start, (int)view.length);
    int n = (int)requested;
    for (int i = 0; i < n; i++)
        l_array_fill_element(L, view, 2, i + 1, view.base + (size_t)(start + i) * view.elem_size);
    lua_pushnumber(L, (double)n);
    return 1;
}

static int l_array_set_floats(lua_State* L) {
    l_array_view view;
    l_array_view_from(L, 1, view, "array_set_floats");
    if (view.elem_kind != value_kind::float32 && !(view.elem_kind == value_kind::float64))
        return luaL_error(L, "array_set_floats: array element type is not System.Single or System.Double");
    int start = lua_gettop(L) >= 3 && lua_isnumber(L, 3) ? (int)lua_tonumber(L, 3) : 0;
    if (start < 0 || start >= view.length) return luaL_error(L, "array_set_floats: start offset %d out of range (length %d)", start, (int)view.length);
    if (lua_istable(L, 2)) {
        size_t requested = lua_objlen(L, 2);
        if (requested > (size_t)(view.length - start)) return luaL_error(L, "array_set_floats: table of %d elements does not fit at offset %d (length %d)", (int)std::min<size_t>(requested, INT_MAX), start, (int)view.length);
        int n = (int)requested;
        bool wide = view.elem_kind == value_kind::float64;
        for (int i = 0; i < n; i++) {
            lua_rawgeti(L, 2, i + 1);
            double v = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : 0.0;
            if (wide) memcpy(view.base + (size_t)(start + i) * 8, &v, 8);
            else {
                float f = (float)v;
                memcpy(view.base + (size_t)(start + i) * 4, &f, 4);
            }
            lua_pop(L, 1);
        }
        lua_pushnumber(L, (double)n);
        return 1;
    }
    if (lua_isstring(L, 2)) {
        size_t size = 0;
        const char* data = lua_tolstring(L, 2, &size);
        if (size % 4 != 0) return luaL_error(L, "array_set_floats: binary string length must be a multiple of 4");
        size_t count = size / 4;
        if (count > (size_t)(view.length - start))
            return luaL_error(L, "array_set_floats: %d floats do not fit at offset %d (length %d)", (int)std::min<size_t>(count, INT_MAX), start, (int)view.length);
        if (view.elem_kind == value_kind::float32) {
            memcpy(view.base + (size_t)start * 4, data, size);
        } else {
            const float* src = (const float*)data;
            for (size_t i = 0; i < count; i++) {
                double v = src[i];
                memcpy(view.base + ((size_t)start + i) * 8, &v, 8);
            }
        }
        lua_pushnumber(L, (double)count);
        return 1;
    }
    return luaL_error(L, "array_set_floats: table or binary string expected");
}

static int l_array_to_string(lua_State* L) {
    l_array_view view;
    l_array_view_from(L, 1, view, "array_to_string");
    if (view.elem_is_string || (!view.elem_is_value && view.elem_kind == value_kind::object))
        return luaL_error(L, "array_to_string: array of references cannot be converted to a binary string");
    if (view.length <= 0) {
        lua_pushstring(L, "");
        return 1;
    }
    size_t total = (size_t)view.length * view.elem_size;
    if (total > 16777216) return luaL_error(L, "array_to_string: array is too large (%d elements)", (int)view.length);
    lua_pushlstring(L, (const char*)view.base, total);
    return 1;
}

static int l_make_float_array(lua_State* L) {
    auto& m = BNM::Internal::il2cppMethods;
    Il2CppClass* single = find_class_cached("System.Single", "");
    if (!single) return luaL_error(L, "System.Single not found");
    if (!m.il2cpp_array_new) return luaL_error(L, "il2cpp_array_new unavailable");
    if (lua_istable(L, 1)) {
        lua_pushstring(L, "System.Single");
        lua_insert(L, 1);
        return l_make_array(L);
    }
    if (!lua_isstring(L, 1)) return luaL_error(L, "make_float_array: table or binary string expected");
    size_t size = 0;
    const char* data = lua_tolstring(L, 1, &size);
    if (size % 4 != 0) return luaL_error(L, "make_float_array: binary string length must be a multiple of 4");
    size_t count = size / 4;
    if (count > 1000000U) return luaL_error(L, "make_float_array: array exceeds the one-million-element safety limit");
    auto* arr = (Il2CppObject*)m.il2cpp_array_new(single, (il2cpp_array_size_t)count);
    if (!arr) return luaL_error(L, "array allocation failed");
    l_array_view view;
    if (!l_array_view_init(arr, view) || view.elem_class != single || view.elem_kind != value_kind::float32 || view.length < (int32_t)count)
        return luaL_error(L, "make_float_array: allocated array metadata is invalid");
    if (size) memcpy(view.base, data, size);
    push_object(L, arr);
    return 1;
}

static int l_make_byte_array(lua_State* L) {
    auto& m = BNM::Internal::il2cppMethods;
    if (!m.il2cpp_array_new) return luaL_error(L, "il2cpp_array_new unavailable");
    Il2CppClass* byte_class = find_class_cached("System.Byte", "");
    if (!byte_class) return luaL_error(L, "System.Byte not found");
    std::string storage;
    const char* data = nullptr;
    size_t size = 0;
    if (lua_isstring(L, 1)) {
        data = lua_tolstring(L, 1, &size);
        if (size > 16U*1024U*1024U) return luaL_error(L, "make_byte_array: binary string exceeds 16 MiB");
    } else if (lua_istable(L, 1)) {
        size_t requested = lua_objlen(L, 1);
        if (requested > 1000000U) return luaL_error(L, "make_byte_array: array exceeds the one-million-element safety limit");
        int n = (int)requested;
        storage.resize(requested);
        data = storage.data();
        size = requested;
        for (int i = 0; i < n; i++) {
            lua_rawgeti(L, 1, i + 1);
            double byte = lua_tonumber(L,-1);
            if (lua_type(L,-1)!=LUA_TNUMBER || !(byte>=0 && byte<=255 && std::floor(byte)==byte))
                return luaL_error(L,"make_byte_array: expected byte at index %d",i+1);
            storage[(size_t)i] = (char)(uint8_t)byte;
            lua_pop(L, 1);
        }
    } else {
        return luaL_error(L, "make_byte_array: string or table expected");
    }
    auto* arr = (Il2CppObject*)m.il2cpp_array_new(byte_class, (il2cpp_array_size_t)size);
    if (!arr) return luaL_error(L, "array allocation failed");
    l_array_view view;
    if (!l_array_view_init(arr, view, true, 16U*1024U*1024U) || view.elem_class != byte_class || view.elem_size != 1 || view.length < (int32_t)size)
        return luaL_error(L, "make_byte_array: allocated array metadata is invalid");
    if (size) memcpy(view.base, data, size);
    push_object(L, arr);
    return 1;
}

static int l_hex(lua_State* L) {
    return pointer_hex(L);
}

static int l_parse_hex(lua_State* L) {
    const char* text = luaL_checkstring(L, 1);
    while (*text == ' ' || *text == '\t') text++;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) text += 2;
    lua_pushnumber(L, (lua_Number)(int64_t)strtoull(text, nullptr, 16));
    return 1;
}

static int l_set_timescale(lua_State* L) {
    float v = (float)luaL_checknumber(L, 1);
    Class time_cls("UnityEngine", "Time");
    if (!time_cls.IsValid()) return luaL_error(L, "UnityEngine.Time not found");
    Method<void> setter = time_cls.GetMethod("set_timeScale", 1);
    if (!setter.IsValid()) return luaL_error(L, "Time.timeScale setter not found");
    setter(v);
    return 0;
}

static int l_get_timescale(lua_State* L) {
    Class time_cls("UnityEngine", "Time");
    if (!time_cls.IsValid()) return luaL_error(L, "UnityEngine.Time not found");
    Method<float> getter = time_cls.GetMethod("get_timeScale", 0);
    lua_pushnumber(L, getter.IsValid() ? getter() : 1.0f);
    return 1;
}

static int l_log_with_level(lua_State* L, android_LogPriority priority) {
    int n = lua_gettop(L);
    std::string line;
    for (int i = 1; i <= n; i++) {
        if (i > 1) line += " ";
        line += describe_value(L, i);
    }
    __android_log_print(priority, "LuaBNM", "%s", line.c_str());
    rt_append_output(line);
    return 0;
}

static int l_log_info(lua_State* L) { return l_log_with_level(L, ANDROID_LOG_INFO); }
static int l_log_warn(lua_State* L) { return l_log_with_level(L, ANDROID_LOG_WARN); }
static int l_log_error(lua_State* L) { return l_log_with_level(L, ANDROID_LOG_ERROR); }

static int l_il2cpp_loaded(lua_State* L) {
    lua_pushboolean(L, BNM::Loading::IsLoaded() ? 1 : 0);
    return 1;
}

static int l_has_class(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    const char* asm_name = lua_gettop(L) >= 2 && lua_isstring(L, 2) ? lua_tostring(L, 2) : "";
    lua_pushboolean(L, find_class_cached(name, asm_name) ? 1 : 0);
    return 1;
}

static int l_pack_pack(lua_State* L) {
    const char* fmt = luaL_checkstring(L, 1);
    int arg = 2;
    bool little = true;
    std::string out;
    for (const char* f = fmt; *f; f++) {
        char c = *f;
        if (c == '<' || c == '=') {
            little = true;
            continue;
        }
        if (c == '>') {
            little = false;
            continue;
        }
        if (c == ' ') continue;
        if (c == 'x') {
            out += '\0';
            continue;
        }
        if (c == 's') {
            size_t len = 0;
            const char* s = luaL_checklstring(L, arg++, &len);
            uint32_t slen = (uint32_t)len;
            uint8_t header[4];
            for (int i = 0; i < 4; i++) header[i] = (uint8_t)(little ? (slen >> (8 * i)) : (slen >> (8 * (3 - i))));
            out.append((const char*)header, 4);
            out.append(s, len);
            continue;
        }
        size_t size = 0;
        bool floating = false;
        switch (c) {
            case 'b': case 'B': size = 1; break;
            case 'h': case 'H': size = 2; break;
            case 'i': case 'I': {
                size = 4;
                if (isdigit((unsigned char)f[1])) {
                    size = (size_t)strtoul(f + 1, nullptr, 10);
                    while (isdigit((unsigned char)f[1])) f++;
                }
                if (size < 1 || size > 8) return luaL_error(L, "string.pack: integer size %d out of range 1..8", (int)size);
                break;
            }
            case 'l': case 'L': size = 8; break;
            case 'f': size = 4; floating = true; break;
            case 'd': size = 8; floating = true; break;
            default:
                return luaL_error(L, "string.pack: unknown format character '%c'", c);
        }
        double num = luaL_checknumber(L, arg++);
        uint8_t buf[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        if (floating) {
            if (size == 4) {
                float v = (float)num;
                memcpy(buf, &v, 4);
            } else {
                memcpy(buf, &num, 8);
            }
            if (!little && size == 4) {
                std::reverse(buf,buf+4);
            } else if (!little && size == 8) {
                for (int i = 0; i < 4; i++) {
                    uint8_t t = buf[i];
                    buf[i] = buf[7 - i];
                    buf[7 - i] = t;
                }
            }
        } else {
            bool sign=c=='b' || c=='h' || c=='i' || c=='l';
            double bound=std::ldexp(1.0,int(size*8)-int(sign));
            if(!(num>=(sign?-bound:0.0) && num<bound && std::floor(num)==num))
                return luaL_error(L,"string.pack: integer out of range or fractional");
            uint64_t v=sign ? uint64_t(int64_t(num)) : uint64_t(num);
            for (size_t i = 0; i < size; i++)
                buf[i] = (uint8_t)(little ? ((uint64_t)v >> (8 * i)) : ((uint64_t)v >> (8 * (size - 1 - i))));
        }
        out.append((const char*)buf, size);
    }
    if (arg <= lua_gettop(L)) return luaL_error(L, "string.pack: more values than format characters");
    lua_pushlstring(L, out.data(), out.size());
    return 1;
}

static int l_pack_unpack(lua_State* L) {
    const char* fmt = luaL_checkstring(L, 1);
    size_t len = 0;
    const char* data = luaL_checklstring(L, 2, &len);
    double start = luaL_optnumber(L, 3, 1);
    if (start < 0) start += double(len)+1;
    if (!(start>=1 && start<=double(len)+1 && start==std::floor(start)))
        return luaL_error(L,"string.unpack: invalid position");
    size_t pos = size_t(start)-1;
    if (pos > len) return luaL_error(L, "string.unpack: initial position out of string");
    bool little = true;
    int values = 0;
    auto need = [&](size_t n) {
        if (pos + n > len) luaL_error(L, "string.unpack: string too short for format '%s'", fmt);
    };
    for (const char* f = fmt; *f; f++) {
        char c = *f;
        if (c == '<' || c == '=') {
            little = true;
            continue;
        }
        if (c == '>') {
            little = false;
            continue;
        }
        if (c == ' ') continue;
        if (c == 'x') {
            need(1);
            pos++;
            continue;
        }
        luaL_checkstack(L, 3, "too many unpacked values");
        if (c == 's') {
            need(4);
            uint32_t slen = 0;
            for (int i = 0; i < 4; i++) {
                uint8_t byte = (uint8_t)data[pos + (little ? (size_t)i : (size_t)(3 - i))];
                slen |= (uint32_t)byte << (8 * i);
            }
            pos += 4;
            if (slen > len-pos) return luaL_error(L, "string.unpack: string length exceeds remaining data");
            lua_pushlstring(L, data + pos, slen);
            values++;
            pos += slen;
            continue;
        }
        size_t size = 0;
        bool floating = false;
        bool is_signed = false;
        switch (c) {
            case 'b': size = 1; is_signed = true; break;
            case 'B': size = 1; break;
            case 'h': size = 2; is_signed = true; break;
            case 'H': size = 2; break;
            case 'i': case 'I': {
                size = 4;
                if (isdigit((unsigned char)f[1])) {
                    size = (size_t)strtoul(f + 1, nullptr, 10);
                    while (isdigit((unsigned char)f[1])) f++;
                }
                if (size < 1 || size > 8) return luaL_error(L, "string.unpack: integer size %d out of range 1..8", (int)size);
                is_signed = c == 'i';
                break;
            }
            case 'l': size = 8; is_signed = true; break;
            case 'L': size = 8; break;
            case 'f': size = 4; floating = true; break;
            case 'd': size = 8; floating = true; break;
            default:
                return luaL_error(L, "string.unpack: unknown format character '%c'", c);
        }
        need(size);
        uint64_t raw = 0;
        for (size_t i = 0; i < size; i++) {
            uint8_t byte = (uint8_t)data[pos + (little ? i : (size - 1 - i))];
            raw |= (uint64_t)byte << (8 * i);
        }
        pos += size;
        if (floating) {
            if (size == 4) {
                float v;
                memcpy(&v, &raw, 4);
                lua_pushnumber(L, v);
            } else {
                double v;
                memcpy(&v, &raw, 8);
                lua_pushnumber(L, v);
            }
        } else {
            if (is_signed && size < 8) {
                uint64_t sign = 1ULL << (size * 8 - 1);
                if (raw & sign) raw |= ~((sign << 1) - 1);
            }
            lua_pushnumber(L, is_signed ? (lua_Number)(int64_t)raw : (lua_Number)raw);
        }
        values++;
    }
    lua_pushnumber(L, (double)(pos + 1));
    return values + 1;
}

static int l_dev_log_path(lua_State* L) {
    std::string path = rt_resolve_log_path();
    lua_pushstring(L, path.c_str());
    return 1;
}

static int l_dev_log_clear(lua_State* L) {
    std::string path = rt_resolve_log_path();
    if (!path.empty()) {
        remove(path.c_str());
        lua_pushboolean(L, 1);
    } else {
        lua_pushboolean(L, 0);
    }
    return 1;
}

static int l_dev_mode(lua_State* L, std::atomic<bool>& flag) {
    if (lua_gettop(L) >= 1) flag.store(lua_toboolean(L, 1) != 0);
    lua_pushboolean(L, flag.load() ? 1 : 0);
    return 1;
}

static int l_dev_debug_pcall(lua_State* L) { return l_dev_mode(L, g_rt.debug_pcall); }
static int l_dev_main_tasks(lua_State* L) { return l_dev_mode(L, g_rt.prefer_main); }
static int l_dev_guard_calls(lua_State* L) { return l_dev_mode(L, g_rt.guard_calls); }

static int l_dev_guard(lua_State* L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    int base = lua_gettop(L);
    lua_State* co = lua_newthread(L);
    int co_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    lua_pushvalue(L, 1);
    for (int i = 2; i <= base; i++) lua_pushvalue(L, i);
    lua_xmove(L, co, base);
    int status = lua_resume(co, base - 1);
    if (lua_gettimeout(co)) {
        luaL_unref(L, LUA_REGISTRYINDEX, co_ref);
        lua_settimeout(L, 1);
        lua_settop(L, base);
        lua_pushliteral(L, "script timeout");
        return lua_error(L);
    }
    if (status == 0) {
        int count = lua_gettop(co);
        if (count > 0) lua_xmove(co, L, count);
        lua_pushboolean(L, 1);
        lua_insert(L, base + 1);
        luaL_unref(L, LUA_REGISTRYINDEX, co_ref);
        return count + 1;
    }
    const char* message = status == LUA_YIELD ? "guarded function yielded" : lua_tostring(co, -1);
    lua_pushboolean(L, 0);
    lua_pushstring(L, message ? message : "guarded function failed");
    luaL_unref(L, LUA_REGISTRYINDEX, co_ref);
    return 2;
}
static int l_dev_info(lua_State* L) {
    lua_newtable(L);
    lua_pushnumber(L, (double)g_rt.tasks.size());
    lua_setfield(L, -2, "tasks");
    lua_pushboolean(L, g_rt.prefer_main.load() ? 1 : 0);
    lua_setfield(L, -2, "main_tasks");
    lua_pushboolean(L, g_rt.debug_pcall.load() ? 1 : 0);
    lua_setfield(L, -2, "debug_pcall");
    lua_pushboolean(L, g_rt.guard_calls.load() ? 1 : 0);
    lua_setfield(L, -2, "guard_calls");
    lua_pushboolean(L, g_rt.main_hook_active.load() ? 1 : 0);
    lua_setfield(L, -2, "tick_hook");
    lua_pushboolean(L, mt_pumping() ? 1 : 0);
    lua_setfield(L, -2, "main_pumping");
    lua_pushboolean(L, g_rt.worker_started ? 1 : 0);
    lua_setfield(L, -2, "worker");
    lua_pushboolean(L, mt_on_main_thread() ? 1 : 0);
    lua_setfield(L, -2, "on_main_thread");
    return 1;
}

static int l_dev_self_test(lua_State* L) {
    il2cpp_thread_scope thread_scope;
    if (!BNM::CurrentIl2CppThread()) return luaL_error(L, "IL2CPP thread attachment is unavailable");
    auto& m = BNM::Internal::il2cppMethods;
    if (!m.il2cpp_array_new) return luaL_error(L, "il2cpp_array_new unavailable");
    Il2CppClass* single = find_class_cached("System.Single", "");
    if (!single) return luaL_error(L, "System.Single not found");
    lua_newtable(L);
    auto set_bool = [&](const char* k, bool v) {
        lua_pushboolean(L, v ? 1 : 0);
        lua_setfield(L, -2, k);
    };
    auto set_num = [&](const char* k, double v) {
        lua_pushnumber(L, v);
        lua_setfield(L, -2, k);
    };
    double small_in[4] = {0.5, 1.0, -1.0, 0.25};
    float small_out[4] = {0, 0, 0, 0};
    bool small_ok = false;
    {
        auto* arr = (Il2CppObject*)m.il2cpp_array_new(single, 4);
        if (arr) {
            l_array_view view;
            if (!l_array_view_init(arr, view) || view.elem_class != single || view.elem_kind != value_kind::float32 || view.length < 4) {
                set_bool("small_ok", false);
                set_bool("all_ok", false);
                return 1;
            }
            lua_createtable(L, 4, 0);
            int tbl = lua_gettop(L);
            for (int i = 0; i < 4; i++) {
                lua_pushnumber(L, small_in[i]);
                lua_rawseti(L, tbl, i + 1);
            }
            for (int i = 0; i < 4; i++)
                l_array_fill_element(L, view, tbl, i + 1, view.base + (size_t)i * 4);
            lua_pop(L, 1);
            memcpy(small_out, view.base, 16);
            small_ok = true;
            for (int i = 0; i < 4; i++) {
                double diff = (double)small_out[i] - small_in[i];
                if (diff < 0) diff = -diff;
                if (diff > 0.001) small_ok = false;
            }
            lua_createtable(L, 4, 0);
            for (int i = 0; i < 4; i++) {
                lua_pushnumber(L, small_out[i]);
                lua_rawseti(L, -2, i + 1);
            }
            lua_setfield(L, -2, "small");
        }
    }
    set_bool("small_ok", small_ok);
    double big_peak = 0;
    int big_count = 0;
    {
        const int count = 32000;
        auto* arr = (Il2CppObject*)m.il2cpp_array_new(single, count);
        if (arr) {
            l_array_view view;
            if (!l_array_view_init(arr, view) || view.elem_class != single || view.elem_kind != value_kind::float32 || view.length < count) {
                set_num("big_count", 0);
                set_num("big_peak", 0);
                set_bool("big_ok", false);
                set_bool("all_ok", false);
                return 1;
            }
            uint8_t* base = view.base;
            lua_createtable(L, count, 0);
            int tbl = lua_gettop(L);
            for (int i = 1; i <= count; i++) {
                lua_pushnumber(L, std::sin(i / 10.0) * 0.9);
                lua_rawseti(L, tbl, i);
            }
            for (int i = 1; i <= count; i++)
                l_array_fill_element(L, view, tbl, i, base + (size_t)(i - 1) * 4);
            lua_pop(L, 1);
            big_count = count;
            for (int i = 0; i < count; i++) {
                float v;
                memcpy(&v, base + (size_t)i * 4, 4);
                double a = v < 0 ? -(double)v : (double)v;
                if (a > big_peak) big_peak = a;
            }
        }
    }
    set_num("big_count", big_count);
    set_num("big_peak", big_peak);
    set_bool("big_ok", big_count == 32000 && big_peak > 0.85);
    bool str_ok = false;
    {
        auto* arr = (Il2CppObject*)m.il2cpp_array_new(single, 3);
        if (arr) {
            l_array_view view;
            if (!l_array_view_init(arr, view) || view.elem_class != single || view.elem_kind != value_kind::float32 || view.length < 3) {
                set_bool("float_string_ok", false);
                set_bool("all_ok", false);
                return 1;
            }
            float values[3] = {1.25f, -0.5f, 2.0f};
            memcpy(view.base, values, 12);
            lua_pushlstring(L, (const char*)view.base, 12);
            lua_setfield(L, -2, "float_string");
            int top = lua_gettop(L);
            lua_pushcfunction(L, l_make_float_array);
            lua_pushlstring(L, (const char*)values, 12);
            if (lua_pcall(L, 1, 1, 0) == 0) {
                bool is_ref = false;
                uintptr_t addr = ref_address_at(L, -1, is_ref);
                l_array_view result_view;
                if (addr && l_array_view_init((Il2CppObject*)addr, result_view) && result_view.elem_class == single && result_view.length >= 3) {
                    float check_values[3] = {};
                    if (safe_copy_bytes(result_view.base, check_values, sizeof(check_values)))
                        str_ok = memcmp(check_values, values, sizeof(values)) == 0;
                }
            } else {
                lua_pop(L, 1);
            }
            lua_settop(L, top);
        }
    }
    set_bool("float_string_ok", str_ok);
    set_bool("all_ok", small_ok && big_count == 32000 && big_peak > 0.85 && str_ok);
    return 1;
}

static void l_register_stdlib(lua_State* L) {
    lua_newtable(L);
    lua_pushcfunction(L, l_http_request);
    lua_setfield(L, -2, "request");
    lua_pushcfunction(L, l_http_get);
    lua_setfield(L, -2, "get");
    lua_pushcfunction(L, l_http_post);
    lua_setfield(L, -2, "post");
    lua_pushcfunction(L, l_http_request_async);
    lua_setfield(L, -2, "request_async");
    lua_pushcfunction(L, l_http_get_async);
    lua_setfield(L, -2, "get_async");
    lua_pushcfunction(L, l_http_post_async);
    lua_setfield(L, -2, "post_async");
    lua_pushcfunction(L, l_http_set_ssl_verify);
    lua_setfield(L, -2, "set_ssl_verify");
    lua_pushcfunction(L, l_http_set_ca_file);
    lua_setfield(L, -2, "set_ca_file");
    lua_setglobal(L, "http");

    lua_newtable(L);
    lua_pushcfunction(L, l_json_encode);
    lua_setfield(L, -2, "encode");
    lua_pushcfunction(L, l_json_decode);
    lua_setfield(L, -2, "decode");
    lua_newtable(L);
    lua_pushcfunction(L, l_json_index);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_setglobal(L, "json");

    lua_newtable(L);
    lua_pushcfunction(L, l_fs_list);
    lua_setfield(L, -2, "list");
    lua_pushcfunction(L, l_fs_read);
    lua_setfield(L, -2, "read");
    lua_pushcfunction(L, l_fs_write);
    lua_setfield(L, -2, "write");
    lua_pushcfunction(L, l_fs_rename);
    lua_setfield(L, -2, "rename");
    lua_pushcfunction(L, l_fs_absolute);
    lua_setfield(L, -2, "absolute");
    lua_pushcfunction(L, l_fs_exists);
    lua_setfield(L, -2, "exists");
    lua_pushcfunction(L, l_fs_size);
    lua_setfield(L, -2, "size");
    lua_pushcfunction(L, l_fs_delete);
    lua_setfield(L, -2, "delete");
    lua_pushcfunction(L, l_fs_mkdir);
    lua_setfield(L, -2, "mkdir");
    lua_setglobal(L, "fs");

    lua_newtable(L);
    lua_pushcfunction(L, l_asset_bundle_load_from_file);
    lua_setfield(L, -2, "load_from_file");
    lua_pushcfunction(L, l_asset_bundle_load_from_file);
    lua_setfield(L, -2, "LoadFromFile");
    lua_pushvalue(L, -1);
    lua_setglobal(L, "asset_bundle");
    lua_setglobal(L, "AssetBundle");

    lua_newtable(L);
    lua_pushcfunction(L, l_bit_band);
    lua_setfield(L, -2, "band");
    lua_pushcfunction(L, l_bit_bor);
    lua_setfield(L, -2, "bor");
    lua_pushcfunction(L, l_bit_bxor);
    lua_setfield(L, -2, "bxor");
    lua_pushcfunction(L, l_bit_lshift);
    lua_setfield(L, -2, "lshift");
    lua_pushcfunction(L, l_bit_rshift);
    lua_setfield(L, -2, "rshift");
    lua_pushcfunction(L, l_bit_arshift);
    lua_setfield(L, -2, "arshift");
    lua_pushcfunction(L, l_bit_bnot);
    lua_setfield(L, -2, "bnot");
    lua_setglobal(L, "bit");

    lua_newtable(L);
    lua_pushcfunction(L, l_b64_encode_fn);
    lua_setfield(L, -2, "encode");
    lua_pushcfunction(L, l_b64_decode_fn);
    lua_setfield(L, -2, "decode");
    lua_setglobal(L, "base64");

    lua_newtable(L);
    lua_newtable(L);
    lua_pushcfunction(L, l_mem_index);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_setglobal(L, "memory");

    l_std_register(L, "enum_values", l_enum_values);
    l_std_register(L, "enum_name", l_enum_name);
    l_std_register(L, "to_table", l_to_table);
    l_std_register(L, "make_array", l_make_array);
    l_std_register(L, "list_dir", l_list_dir);
    l_std_register(L, "read_file", l_read_file);
    l_std_register(L, "file_exists", l_file_exists);
    l_std_register(L, "game_data_dir", l_game_data_dir);
    l_std_register(L, "make_byte_array", l_make_byte_array);
    l_std_register(L, "array_set", l_array_set);
    l_std_register(L, "array_set_floats", l_array_set_floats);
    l_std_register(L, "array_to_string", l_array_to_string);
    l_std_register(L, "make_float_array", l_make_float_array);
    l_std_register(L, "has_class", l_has_class);
    l_std_register(L, "hex", l_hex);
    l_std_register(L, "parse_hex", l_parse_hex);
    l_std_register(L, "set_timescale", l_set_timescale);
    l_std_register(L, "get_timescale", l_get_timescale);
    l_std_register(L, "log_info", l_log_info);
    l_std_register(L, "log_warn", l_log_warn);
    l_std_register(L, "log_error", l_log_error);
    l_std_register(L, "il2cpp_loaded", l_il2cpp_loaded);

    lua_newtable(L);
    lua_pushcfunction(L, l_pack_pack);
    lua_setfield(L, -2, "pack");
    lua_pushcfunction(L, l_pack_unpack);
    lua_setfield(L, -2, "unpack");
    lua_setglobal(L, "pack");
    lua_getglobal(L, "string");
    if (lua_istable(L, -1)) {
        lua_pushcfunction(L, l_pack_pack);
        lua_setfield(L, -2, "pack");
        lua_pushcfunction(L, l_pack_unpack);
        lua_setfield(L, -2, "unpack");
    }
    lua_pop(L, 1);

    lua_newtable(L);
    lua_pushcfunction(L, l_dev_debug_pcall);
    lua_setfield(L, -2, "debug_pcall");
    lua_pushcfunction(L, l_dev_main_tasks);
    lua_setfield(L, -2, "main_tasks");
    lua_pushcfunction(L, l_dev_guard_calls);
    lua_setfield(L, -2, "guard_calls");
    lua_pushcfunction(L, l_dev_guard);
    lua_setfield(L, -2, "guard");
    lua_pushcfunction(L, l_dev_self_test);
    lua_setfield(L, -2, "self_test");
    lua_pushcfunction(L, l_dev_info);
    lua_setfield(L, -2, "info");
    lua_pushcfunction(L, l_dev_log_path);
    lua_setfield(L, -2, "log_path");
    lua_pushcfunction(L, l_dev_log_clear);
    lua_setfield(L, -2, "log_clear");
    lua_setglobal(L, "dev");
}

#ifdef BNM_APP_NAMESPACE_CLOSE
}
#undef BNM_APP_NAMESPACE_CLOSE
#endif
