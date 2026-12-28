#include "native_guard.hpp"
#include "json.hpp"
#include "lua.h"
#include "lauxlib.h"
#include <memory>

namespace native_guard {
thread_local bool server_thread = false;
std::atomic<bool> unity_paused{false};

bool reject_request(const std::string& path, const std::string& action) {
    server_thread = true;
    if (!unity_paused.load(std::memory_order_acquire)) return false;
    if (path == "/" || path == "/api/lua/check") return false;
    return path != "/api/native/debug" || (action != "state" && action != "resume" && action != "stop" && action != "set");
}

std::string check_lua(const std::string& request,int& status) {
    using json = nlohmann::json;
    auto body = json::parse(request,nullptr,false);
    if (!body.is_object() || !body.contains("code") || !body.at("code").is_string()) {
        status = 400;
        return R"({"error":"Expected a code string"})";
    }
    const auto& code = body.at("code").get_ref<const std::string&>();
    std::unique_ptr<lua_State,decltype(&lua_close)> state(luaL_newstate(),lua_close);
    if (!state) {
        status = 503;
        return R"({"error":"Lua unavailable"})";
    }
    status = 200;
    std::string error;
    if (!code.empty() && code[0] == 27) error = "code:1: bytecode is not allowed";
    else if (luaL_loadbuffer(state.get(),code.data(),code.size(),"=code")) {
        const auto* detail = lua_tostring(state.get(),-1);
        error = detail ? detail : "Compilation failed";
    }
    return json{{"error",error}}.dump(-1,' ',false,json::error_handler_t::replace);
}
}
