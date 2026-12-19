/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

                      ./mcp.cpp
         Check MCP schemas, errors and paging
*/

#include <cassert>
#include <mutex>
#include <memory>
#include <iostream>
#include "httplib.h"
#include "lua_docs.hpp"
struct dump_snapshot {
    std::mutex mtx;
    std::shared_ptr<FILE> file;
    size_t bytes = 0;
};
static dump_snapshot g_dump;
static int g_port = 0;
#include "mcp.hpp"

int main() {
    using namespace BNMExplorerVariant;
    auto tools = mcp_list_tools().at("tools");
    std::set<std::string> names;
    for (auto& item : tools) {
        auto schema = item.at("inputSchema");
        assert(names.insert(item.at("name").get<std::string>()).second);
        for (auto& key : schema["required"]) assert(schema.at("properties").contains(key.get<std::string>()));
        for (auto& prop : schema.at("properties")) if(prop.at("type") == "array") assert(prop.contains("items"));
        bool failed;
        mcp_json error;
        auto invalid = mcp_call_tool({{"name",item.at("name")},{"arguments",{{"unexpected",1}}}},error,failed);
        assert(!failed && invalid.at("isError") == true);
    }
    assert(mcp_page("éabc",{{"max_chars",1}}).starts_with("é"));
    assert(mcp_from_reply({true,200,R"({"ok":false})",""},{}).is_error);
    assert(mcp_from_reply({true,200,R"({"stale":true})",""},{}).is_error);
    bool failed;
    mcp_json error;
    auto index = mcp_call_tool({{"name","lua_api_docs"}},error,failed);
    assert(!failed && index.at("isError")==false);
    auto topic = mcp_call_tool({{"name","lua_api_docs"},{"arguments",{{"topic","arrays"}}}},error,failed);
    assert(!failed && topic.dump().find("make_array") != std::string::npos);
    auto unknown = mcp_call_tool({{"name","lua_api_docs"},{"arguments",{{"topic","missing"}}}},error,failed);
    assert(unknown.at("isError")==true);
    std::cout << names.size() << " tool schemas checked\n";
}
