from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp'
headers = src / 'explorer'
values = (headers / 'lua_values.hpp').read_text()
modules = (headers / 'lua_modules.hpp').read_text().replace('#include "lua_values.hpp"', '')
address = values[values.index('static uintptr_t lua_check_address(lua_State* L, int idx) {'):values.index('static std::string type_full_name')]
storage = values[values.index('enum class value_kind'):values.index('static const int max_call_args')]
vec_keys = values[values.index('static const char* mt_vec'):values.index('static void push_object')]
size = values[values.index('static size_t kind_size'):values.index('static bool kind_is_numeric')]
vectors = values[values.index('static bool read_vec'):values.index('template<typename T>\nstatic T lua_check_integral')]
args = values[values.index('template<typename T>\nstatic T lua_check_integral'):values.index('static bool lua_matches_kind')]

fixture = r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cerrno>
#include <limits>
#include <filesystem>
#include <string_view>
#include <type_traits>
#include <sys/mman.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
std::string g_rt_log_path;
#include "workspace.hpp"
using namespace BNMExplorerVariant;
static uintptr_t lua_check_address(lua_State*, int);
#include "lua_pointer.hpp"
''' + address + storage + vec_keys + size + r'''
static int absolute_index(lua_State* L, int idx) {
    return (idx < 0 && idx > LUA_REGISTRYINDEX) ? lua_gettop(L) + idx + 1 : idx;
}
namespace BNM {
namespace Structures::Mono {
struct String { std::string text; };
}
namespace Internal {
struct { bool il2cpp_string_new_len = true; } il2cppMethods;
}
}
using string_value = BNM::Structures::Mono::String;
struct Il2CppObject { uintptr_t words[2]; };
static string_value string_fixture;
static string_value* CreateMonoString(std::string_view text) {
    string_fixture.text = text;
    return &string_fixture;
}
static bool safe_copy_bytes(const void* ptr, void* dest, size_t size) {
    uintptr_t address = reinterpret_cast<uintptr_t>(ptr);
    if (address < 4096 || size > 4096) return false;
    memcpy(dest, ptr, size);
    return true;
}
static uintptr_t ref_address_at(lua_State* L, int idx, bool& is_ref) {
    is_ref = false;
    return lua_check_address(L, idx);
}
static bool safe_managed_string_to_utf8(const string_value* v, std::string& text) {
    if (!v) return false;
    text = v->text;
    return true;
}
static void push_object(lua_State* L, Il2CppObject*) { lua_pushnil(L); }
''' + vectors + args + modules + r'''
static int convert_u64(lua_State* L) {
    lua_push_uint64_exact(L, lua_check_uint64(L, 1));
    return 1;
}
static int convert_i64(lua_State* L) {
    lua_push_int64_exact(L, lua_check_int64(L, 1));
    return 1;
}
static int convert_int(lua_State* L) {
    lua_pushinteger(L, lua_check_integral<int>(L, 1));
    return 1;
}
static int convert_string(lua_State* L) {
    value_slot slot;
    auto* out = static_cast<string_value*>(lua_to_arg(L, 1,
        lua_toboolean(L, 2) ? value_kind::object : value_kind::string, slot));
    if (out) lua_pushlstring(L, out->text.data(), out->text.size());
    else lua_pushnil(L);
    return 1;
}
static int convert_return(lua_State* L) {
    struct boxed_int { Il2CppObject header; int32_t value; };
    boxed_int native_value{{0, 0}, 123};
    push_return(L, value_kind::int32, lua_toboolean(L, 1) ? &native_value : reinterpret_cast<void*>(1));
    return 1;
}
static int set_string_new_len(lua_State* L) {
    BNM::Internal::il2cppMethods.il2cpp_string_new_len = lua_toboolean(L, 1);
    return 0;
}
static int write_module(lua_State* L) {
    lua_pushboolean(L, ws_write_file(luaL_checkstring(L, 1), luaL_checkstring(L, 2)));
    return 1;
}
static int reset_modules(lua_State* L) { module_cache_reset(L); return 0; }
int main() {
    g_ws_base = std::filesystem::current_path().string();
    assert(std::filesystem::create_directory("workspace"));
    assert(ws_write_file("pkg/init.lua", R"LUA(calls=(calls or 0)+1; return {})LUA"));
    assert(ws_write_file("pkg/sub.lua", "return 17"));
    assert(ws_write_file("both.lua", "return 'file'"));
    assert(ws_write_file("both/init.lua", "return 'folder'"));
    assert(ws_write_file("cycle/init.lua", "alias_calls=(alias_calls or 0)+1; return require('cycle/init.lua')"));
    assert(ws_write_file("cycle_2/init.lua", "return require('cycle_2')"));
    assert(ws_write_file("false.lua", "false_calls=(false_calls or 0)+1; return false"));
    assert(ws_write_file("nil.lua", "return nil"));
    assert(ws_write_file("empty.lua", ""));
    assert(ws_write_file("error.lua", "error({})"));
    assert(ws_write_file("bad.lua", "local = 0"));
    assert(ws_write_file("child.lua", "local name = ...; return name"));
    std::filesystem::create_directory("outside");
    std::filesystem::create_symlink("../outside", "workspace/escape");
    FILE* escaped = fopen("outside/leak.lua", "w");
    assert(escaped);
    fputs("return math.huge", escaped);
    fclose(escaped);
    auto* L = luaL_newstate();
    luaL_openlibs(L);
    register_pointer(L);
    lua_register(L, "hex", pointer_hex);
    lua_register(L, "require", l_require);
    lua_register(L, "reset_modules", reset_modules);
    lua_register(L, "write_module", write_module);
    lua_register(L, "u64", convert_u64);
    lua_register(L, "i64", convert_i64);
    lua_register(L, "i32", convert_int);
    lua_register(L, "to_managed", convert_string);
    lua_register(L, "from_return", convert_return);
    lua_register(L, "set_string_new_len", set_string_new_len);
    int status = luaL_dostring(L, R"LUA(
local function errors(fragment, fn, ...)
    local ok, err = pcall(fn, ...)
    assert(not ok and type(err) == "string" and err:find(fragment, 1, true), tostring(err))
end
local expected = "0xFEDCBA9876543210"
local p = ptr(expected)
assert(tostring(p) == expected and tostring(ptr("18364758544493064720")) == expected)
assert(ptr("32") == ptr("0x20") and ptr("32") ~= 32)
assert(tostring(p + 5) == "0xFEDCBA9876543215" and tostring(5 + p) == "0xFEDCBA9876543215")
assert(tostring(p + "5") == "0xFEDCBA9876543215" and tostring(p - 5) == "0xFEDCBA987654320B")
assert(p + (-5) == p - 5 and p - (-5) == p + 5 and p < p + 1 and p <= p and p + 1 > p)
assert(hex(-1) == "0xFFFFFFFFFFFFFFFF" and hex(ptr(0)) == "0x0")
assert(getmetatable(p) == false)
errors("overflow", function() return ptr(0) - 1 end)
errors("overflow", function() return ptr("0xFFFFFFFFFFFFFFFF") + 1 end)
errors("overflow", function() return ptr(0) + (-1) end)
errors("outside", ptr, "18446744073709551616")
errors("outside", ptr, "0xG")
errors("outside", ptr, "8\0009")
errors("outside", ptr, "8 ")
errors("non-negative", ptr, "-1")
errors("non-negative", ptr, "")
errors("numeric address", ptr, 1.5)
errors("numeric address", ptr, 9007199254740992)
errors("numeric address", ptr, 0/0)
errors("numeric address", ptr, math.huge)
errors("numeric address", ptr, -1)
assert(u64("0xFFFFFFFFFFFFFFFF") == "18446744073709551615")
assert(u64("9007199254740992") == "9007199254740992")
assert(u64(" 25") == 25 and u64("+25") == 25)
errors("invalid unsigned", u64, "-1")
errors("invalid unsigned", u64, " \t-1")
errors("invalid unsigned", u64, " ")
errors("invalid unsigned", u64, "3\0009")
errors("invalid unsigned", u64, "18446744073709551616")
assert(i64("-9223372036854775808") == "-9223372036854775808")
assert(i64("9223372036854775807") == "9223372036854775807")
errors("invalid signed", i64, "9223372036854775808")
assert(i32(4) == 4)
errors("outside", i32, 4.5)
errors("outside", i32, math.huge)
errors("outside", i32, 2147483648)
assert(from_return(true) == 123)
errors("return value is unreadable", from_return, false)
assert(to_managed("a\000b") == "a\000b" and to_managed("a\000b", true) == "a\000b")
assert(to_managed(nil) == nil)
set_string_new_len(false)
assert(to_managed("ordinary") == "ordinary")
errors("zero bytes", to_managed, "a\000b")
set_string_new_len(true)
local pkg = require("pkg")
assert(pkg == require("pkg/init.lua") and pkg == require("pkg//init.lua") and pkg == require("pkg\\init.lua"))
assert(pkg == require("./pkg/init.lua"))
assert(calls == 1)
assert(require("pkg.sub") == 17 and require("pkg/sub") == 17 and require("pkg/sub.lua") == 17)
assert(require("both") == "file" and require("both/init.lua") == "folder")
assert(require("false") == false and require("false.lua") == false and false_calls == 1)
assert(require("nil") == true and require("empty") == true)
errors("circular", require, "cycle")
assert(alias_calls == 1)
errors("circular", require, "cycle_2/init.lua")
errors("module name contains", require, "bad\000.lua")
errors("invalid workspace module", require, "")
errors("invalid workspace module", require, ".lua")
errors("invalid workspace module", require, "../pkg/init.lua")
errors("invalid workspace module", require, "../pkg")
errors("not found", require, "escape/leak.lua")
errors("not found", require, "missing")
errors("error while loading", require, "error")
errors("bad.lua", require, "bad")
assert(write_module("bad.lua", "return 42") and require("bad") == 42)
assert(require("child") == "child" and require("child.lua") == "child")
assert(write_module("pkg.lua", "return 'overlay'") and require("pkg") == pkg)
reset_modules()
assert(require("pkg") == "overlay" and type(require("pkg/init.lua")) == "table" and calls == 2)
)LUA");
    if (status) fprintf(stderr, "%s\n", lua_tostring(L, -1));
    lua_close(L);
    return status != 0;
}
'''

with tempfile.TemporaryDirectory() as temp:
    folder = Path(temp)
    (folder / 'test.cpp').write_text(fixture)
    subprocess.run(['g++', '-std=c++20', '-w', '-I'+str(src/'Include'), '-I'+str(headers),
                    '-I'+str(src/'lua'), 'test.cpp', *map(str, (src/'lua').glob('*.c')),
                    '-lz', '-o', 'test_lua_types'], cwd=temp, check=True)
    subprocess.run(['./test_lua_types'], cwd=temp, check=True)
    print('Lua 5.1 host tests passed: pointers, module identity, input conversion and safe return payload')
