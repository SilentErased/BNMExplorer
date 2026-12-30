from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

cpp = Path(__file__).resolve().parents[1] / 'BNMExplorerDEBUG/app/src/main/cpp'
lua = cpp / 'lua'
source = (cpp / 'explorer/lua_stdlib.hpp').read_text()
path_arg = source[source.index('static const char* fs_path_arg'):source.index('static int l_fs_rename')]
load_bundle = source[source.index('static int l_asset_bundle_load_from_file'):source.index('static int l_fs_absolute')]
start = source.index('    lua_newtable(L);', source.index('lua_setglobal(L, "fs");'))
register = source[start:source.index('    lua_newtable(L);', start + 1)]
fixture = r'''
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "workspace.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace explorer_storage;
struct Il2CppObject {} bundle;
struct method_info {
    int flags = 16;
    bool is_generic = false;
    bool methodPointer = true;
} method;
bool main_thread = true;
bool mt_on_main_thread() { return main_thread; }
int arity = 3;
bool compatible = true;
bool return_null = false;
auto* find_class_cached(std::string name, std::string) {
    assert(name == "UnityEngine.AssetBundle");
    return &bundle;
}
const auto& find_candidates(Il2CppObject*, std::string name, int count) {
    static std::vector<method_info*> methods{&method}, empty;
    assert(name == "LoadFromFile");
    return arity == count ? methods : empty;
}
std::string bnm_method_parameter_type(method_info*, int index) {
    return index == 0 ? "System.String" : index == 1 ? "System.UInt32" : compatible ? "System.UInt64" : "System.Int32";
}
std::string type_full_name(std::string type) { return type; }
void* CreateMonoString(char* path) {
    assert(std::string(path).ends_with("/workspace/fixture.bundle"));
    return path;
}
void* invoke_raw(method_info*, void*, void** args, char*, size_t) {
    assert(*static_cast<uint32_t*>(args[1]) == (arity >= 2 ? UINT32_MAX : 0));
    assert(*static_cast<uint64_t*>(args[2]) == (arity >= 3 ? 5 : 0));
    return return_null ? nullptr : &bundle;
}
void push_object(lua_State* state, Il2CppObject* object) { lua_pushlightuserdata(state, object); }
''' + path_arg + load_bundle + r'''
int main() {
    g_ws_base = ".";
    lua_State* L = luaL_newstate();
    luaL_openlibs(L);
''' + register + r'''
    auto check = [&](const char* chunk) {
        if(luaL_dostring(L,chunk)) {
            std::cerr << lua_tostring(L,-1) << std::endl;
            std::abort();
        }
    };
    check(R"(
        load_bundle = asset_bundle.load_from_file
        path = "fixture.bundle"
        assert(AssetBundle.LoadFromFile(path,4294967295,5))
        for _, name in ipairs({"missing","../escape","link","/absolute","directory","empty"}) do
            assert(not pcall(load_bundle,name))
        end
        for _, crc in ipairs({-1,0.5,4294967296}) do assert(not pcall(load_bundle,path,crc)) end
        for _, offset in ipairs({-1,0.5,6}) do assert(not pcall(load_bundle,path,0,offset)) end
    )");
    compatible = false;
    check("assert(not pcall(load_bundle,path,4294967295,5))");
    compatible = true;
    arity = 2;
    check("assert(load_bundle(path,4294967295))");
    check("assert(not pcall(load_bundle,path,4294967295,5))");
    arity = 1;
    check("assert(load_bundle(path))");
    return_null = true;
    check("assert(load_bundle(path)==nil)");
    main_thread = false;
    check("assert(not pcall(load_bundle,path))");
    lua_close(L);
}
'''
with TemporaryDirectory() as temp:
    root = Path(temp)
    workspace = root / 'workspace'
    workspace.mkdir()
    (workspace / 'fixture.bundle').write_bytes(b'123456')
    (workspace / 'empty').touch()
    (workspace / 'directory').mkdir()
    (workspace / 'link').symlink_to('fixture.bundle')
    source_file = root / 'fixture.cpp'
    source_file.write_text(fixture)
    run(['g++', '-std=c++20', '-Wno-register', '-I', lua, '-I', cpp / 'Include', '-I', cpp / 'explorer', source_file, *sorted(lua.glob('*.c')), '-o', root / 'fixture', '-lz'], check=True)
    run([root / 'fixture'], cwd=root, check=True)
print('Lua AssetBundle validation, overloads and return values passed')
