# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                       ./host.py
#     Check pointer, file and Lua behavior on Linux

from pathlib import Path
import tempfile, subprocess
root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp'
values = (src / 'explorer/lua_values.hpp').read_text()
check = values[values.index('static uintptr_t lua_check_address(lua_State* L, int idx) {'):values.index('static std::string type_full_name')]
memory = values[values.index('static bool address_plausible(uintptr_t p) {'):values.index('static bool safe_copy_cstring(const char* value, char* output, size_t capacity) {')]
stdlib = (src / 'explorer/lua_stdlib.hpp').read_text()
objects = (src / 'explorer/lua_objects.hpp').read_text()
resolve = (src / 'Include/BNMResolve.hpp').read_text()
native = (src / 'native-lib.cpp').read_text()
types = values[values.index('enum class value_kind'):values.index('struct vec_value')]
collections = stdlib[stdlib.index('struct l_array_view'):stdlib.index('static bool l_array_view_from')]
files = stdlib[stdlib.index('static const char* fs_path_arg'):stdlib.index('static int l_asset_bundle_load_from_file')] + stdlib[stdlib.index('static int l_fs_absolute'):stdlib.index('static int l_fs_exists')]
json_bridge=stdlib[stdlib.index('static void l_json_to_lua'):stdlib.index('static int l_json_index')]
pack = stdlib[stdlib.index('static int l_pack_pack'):stdlib.index('static int l_dev_log_path')]
normalize = objects[objects.index('static std::string assembly_file_name'):objects.index('static Il2CppClass* find_class_cached(const std::string& full_name, const std::string& assembly) {')]
scalar = native[native.index('    template<typename T>\n    static nlohmann::json snapshot_number'):native.index('    static nlohmann::json snapshot_field')]
code = r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <lua.h>
#include <lualib.h>
#include <lauxlib.h>
std::string g_rt_log_path;
#include "workspace.hpp"
#include "journal.hpp"
#include "json.hpp"
using namespace BNMExplorerVariant;
static uintptr_t lua_check_address(lua_State*,int);
#include "lua_pointer.hpp"
''' + check + memory + types + files + json_bridge + pack + normalize + scalar + r'''
using il2cpp_array_size_t=size_t;
static constexpr int IL2CPP_TYPE_STRING=14;
struct Il2CppType { int type=5,attrs=0; };
struct Il2CppClass {
    Il2CppClass* element_class=nullptr;
    uint32_t element_size=1,adjacent=0x1234;
    uint8_t rank=1;
    int instance_size=32;
    Il2CppType type;
};
struct Il2CppObject { Il2CppClass* klass; void* monitor; };
struct Il2CppArray { Il2CppObject obj; void* bounds; size_t max_length; uint8_t vector[4]; };
using Il2CppArraySize=Il2CppArray;
struct FieldInfo { const Il2CppType* type; int offset; };
struct member { FieldInfo* field; };
static bool class_metadata_readable(const Il2CppClass* c){return is_readable_bytes(c,sizeof(*c));}
static bool type_metadata_readable(const Il2CppType* t){return is_readable_bytes(t,sizeof(*t));}
static bool field_metadata_readable(const FieldInfo* f){return f!=nullptr;}
static const Il2CppType* l_class_type(Il2CppClass* c){return &c->type;}
static bool bnm_type_is_value_type(const Il2CppType* t){return t->type==5;}
static value_kind kind_from_type(const Il2CppType*){return value_kind::uint8;}
static value_kind enum_underlying_kind(const Il2CppType*){return value_kind::int32;}
static size_t lua_type_storage_size(const Il2CppType*){return 1;}
static const char* mt_ref="fixture";
static void* test_udata(lua_State* l,int i,const char*){return lua_touserdata(l,i);}
static uintptr_t ref_address_at(lua_State* l,int i,bool& ref){
    ref=true;
    return *(uintptr_t*)lua_touserdata(l,i);
}
static member find_member(Il2CppClass* c,const char* name){
    static FieldInfo items{&c->type,16},size{&c->type,24};
    return {strcmp(name,"_items")==0?&items:&size};
}
static void l_push_array_element(lua_State* l,Il2CppClass*,const uint8_t* p,size_t){lua_pushinteger(l,*p);}
''' + collections + r'''
static void test_data(lua_State* l) {
    Il2CppClass elem,meta,list;
    list.rank=0;
    meta.element_class=&elem;
    Il2CppArray data{{&meta,nullptr},nullptr,3,{97,98,99}};
    struct List { Il2CppObject obj; Il2CppArray* items; int count; };
    List values{{&list,nullptr},&data,2};
    l_array_view view;
    size_t old_stride=0;
    memcpy(&old_stride,&meta.element_size,sizeof(old_stride));
    assert(old_stride>1024 && l_array_view_init(&data.obj,view) && view.elem_size==1);
    meta.element_size=2;
    assert(!l_array_view_init(&data.obj,view));
    meta.element_size=1;
    data.max_length=1000001;
    assert(!l_array_view_init(&data.obj,view));
    data.max_length=3;
    luaL_newmetatable(l,mt_ref);
    lua_pushcfunction(l,collection_length);lua_setfield(l,-2,"__len");
    lua_pushcfunction(l,collection_index);lua_setfield(l,-2,"__index");lua_pop(l,1);
    for(auto name:{"ipairs","pairs"}){
        lua_getglobal(l,name);lua_pushcclosure(l,collection_pairs,1);lua_setglobal(l,name);
    }
    lua_register(l,"to_table",l_to_table);
    for(auto name:{"array","list"}){
        *(uintptr_t*)lua_newuserdata(l,sizeof(void*))=name[0]=='a'?(uintptr_t)&data:(uintptr_t)&values;
        luaL_getmetatable(l,mt_ref);lua_setmetatable(l,-2);lua_setglobal(l,name);
    }
    assert(!luaL_dostring(l,R"lua(
      assert(#array==3 and #list==2 and array[0]==97 and list[2]==nil)
      assert(to_table(list)[2]==98 and to_table(array)[3]==99)
      for _,fn in ipairs({pairs,ipairs}) do
        local n=0
        for i,v in fn(array) do assert(i==n and v==97+n) n=n+1 end
        assert(n==3)
      end
    )lua"));
    assert(assembly_file_name("Assembly-CSharp")=="Assembly-CSharp.dll");
    assert(assembly_file_name("Game.dll")=="Game.dll");
    int8_t signed_value=-7;
    uint64_t unsigned_value=UINT64_MAX;
    assert(snapshot_scalar(&signed_value,value_kind::int8)==-7);
    assert(snapshot_scalar(&unsigned_value,value_kind::uint64)==UINT64_MAX);
}

#include "probe_fixture.hpp"
int main(int argc, char** argv) {
    auto* l = luaL_newstate();
    luaL_openlibs(l);
    register_pointer(l);
    lua_register(l,"hex",pointer_hex);
    assert(!luaL_dostring(l,"assert(_VERSION=='Lua 5.1')"));
    assert(!luaL_dostring(l,"assert(string.format ~= nil)"));
    assert(!luaL_dostring(l,R"lua(''' + (root/'tests/runtime.lua').read_text().split('for _, a in ipairs')[0] + r''')lua"));
    assert(!luaL_loadfile(l,argv[1]));
    test_data(l);
    g_ws_base=".";
    std::filesystem::create_directories("workspace");
    lua_getglobal(l,"string");
    lua_pushcfunction(l,l_pack_pack);lua_setfield(l,-2,"pack");
    lua_pushcfunction(l,l_pack_unpack);lua_setfield(l,-2,"unpack");lua_pop(l,1);
    lua_newtable(l);
    lua_pushcfunction(l,l_fs_read);lua_setfield(l,-2,"read");
    lua_pushcfunction(l,l_fs_write);lua_setfield(l,-2,"write");
    lua_pushcfunction(l,l_fs_absolute);lua_setfield(l,-2,"absolute");
    lua_pushcfunction(l,l_fs_rename);lua_setfield(l,-2,"rename");
    lua_setglobal(l,"fs");
    lua_newtable(l);
    lua_pushcfunction(l,l_json_encode);lua_setfield(l,-2,"encode");
    lua_pushcfunction(l,l_json_decode);lua_setfield(l,-2,"decode");
    lua_setglobal(l,"json");
    std::ofstream("workspace/large") << std::string(1048577,'x');
    assert(!luaL_dostring(l,R"lua(
        local binary="A\000B"
        assert(json.decode(json.encode({[binary]=binary}))[binary]==binary)
        assert(not pcall(json.encode,{1, tag="x"}))
        assert(not pcall(json.encode,{[3]=3}))
        local t=1
        for i=1,48 do t={k=t} end
        t=json.decode(json.encode(t))
        for i=1,48 do t=t.k end
        assert(t==1)
        assert(not pcall(string.pack,"B",256))
        assert(not pcall(string.pack,"b",-129))
        assert(not pcall(string.pack,"I4",1.25))
        assert(string.unpack("b",string.pack("b",-128))==-128)
        assert(string.pack(">f",1)=="\063\128\000\000")
        assert(string.unpack(">f",string.pack(">f",1.25))==1.25)
        assert(string.unpack("B","ab",-1)==98)
        assert(not pcall(string.unpack,"B","ab",1.5))
        assert(string.unpack(">I8","\128"..string.rep("\000",7))==2^63)
        assert(select("#",string.unpack(string.rep("B",512),string.rep("x",512)))==513)
        assert(fs.write("original","a\000b"))
        assert(not pcall(fs.write,"original"))
        assert(not pcall(fs.write,"original\000extra","wrong"))
        assert(not fs.rename("original","large"))
        assert(fs.rename("original","folder/moved"))
        assert(fs.read("folder/moved")=="a\000b")
        local data,err=fs.read("large")
        assert(data and #data > 1048576 and not err)
    )lua"));
    auto script=std::filesystem::path(argv[1]).filename();
    if(script=="test_probe.lua") fixture(l);
    if(script=="records.lua" || script=="test_probe.lua") {
        if(lua_pcall(l,0,0,0)){fprintf(stderr,"%s\n",lua_tostring(l,-1));return 1;}
        if(script=="records.lua") assert(!luaL_dostring(l,"assert(fs.absolute('data/records.bin'))"));
    }
    lua_close(l);
    std::ofstream(".risk-hook") << "hook example";
    journal_start(".");
    assert(journal_blocked.at("hook")=="hook example");
    journal_scope denied("hook");
    assert(!denied.ok);
    {
        journal_scope active("dump");
        {journal_scope nested("dump");assert(nested.ok);}
        assert(active.ok && std::filesystem::exists(".risk-dump"));
    }
    assert(!std::filesystem::exists(".risk-dump"));
    std::ofstream(".risk-assembly")<<"assembly";
    journal_scope late("assembly");
    assert(!late.ok && late.interrupted && journal_blocked.count("assembly"));
    assert(journal_resume("assembly")==0 && journal_blocked.count("hook"));
    {
        journal_scope retry("assembly");
        assert(retry.ok && journal_resume("assembly")!=0);
        assert(std::filesystem::exists(".risk-assembly"));
    }
    assert(!std::filesystem::exists(".risk-assembly"));
    journal_root="missing/.risk-";
    { journal_scope restored("assembly"); assert(restored.ok); }
    std::filesystem::remove("missing");
    std::ofstream("not_directory")<<"file";
    journal_root="not_directory/.risk-";
    journal_scope unavailable("assembly");
    assert(!unavailable.ok && !unavailable.interrupted && unavailable.storage_error==ENOTDIR);
    std::filesystem::remove("not_directory");
    journal_root="./.risk-";
    int target=0, input=23;
    assert(is_writable_bytes((void*)((uintptr_t)&target | 0xb400000000000000ULL),4));
    assert(safe_write_bytes(&target,&input,4) && target==23);
    assert(!safe_copy_bytes((void*)0x12000,&target,4));
    g_ws_base=".";
    std::filesystem::create_directories("workspace");
    std::filesystem::create_directories("outside");
    std::ofstream("outside/keep") << "test";
    assert(ws_write_file("sub/a",std::string("a\0b",3)));
    std::string buffer;
    assert(ws_read_file("sub/a",buffer) && buffer.size()==3);
    assert(!ws_absolute("sub/a").empty());
    std::filesystem::create_directory_symlink("../../outside","workspace/sub/dir");
    std::filesystem::create_symlink("a","workspace/sub/link");
    assert(ws_absolute("sub/link").empty() && !ws_delete("sub/link"));
    assert(!ws_write_file("sub/dir/keep","") && !ws_read_file("sub/dir/keep",buffer));
    assert(!ws_delete("sub/dir/keep") && ws_delete("sub"));
    assert(std::filesystem::file_size("outside/keep")==4);
    std::ofstream("workspace/.probe") << "keep";
    assert(ws_dir_writable("workspace"));
    assert(std::filesystem::file_size("workspace/.probe")==4);
    std::filesystem::remove("workspace/.probe");
    std::filesystem::create_symlink("../outside/keep","workspace/.probe");
    assert(ws_dir_writable("workspace"));
    assert(std::filesystem::is_symlink("workspace/.probe"));
    assert(std::filesystem::file_size("outside/keep")==4);
    std::filesystem::remove("workspace/.probe");
    assert(ws_inflate_raw("\x03\x00",2,buffer,0) && buffer.empty());
    assert(!ws_inflate_raw("\x03",1,buffer,0));
    assert(ws_write_file("keep.lua","keep"));
    std::string error;
    assert(!ws_replace_with({{"foo","x"},{"foo-sibling","y"},{"foo/bar","z"}},error));
    assert(ws_read_file("keep.lua",buffer) && buffer=="keep");
    assert(ws_replace_with({{"folder/a.lua","x"},{"folder/b.lua",""}},error));
    assert(ws_read_file("folder/b.lua",buffer) && buffer.empty());
}
'''
with tempfile.TemporaryDirectory() as temp:
    folder=Path(temp)
    (folder/'check.cpp').write_text(code)
    subprocess.run(['g++','-std=c++20','-w','-I'+str(root/'tests'),'-I'+str(src/'Include'),'-I'+str(src/'explorer'),'-I'+str(src/'lua'),'check.cpp',*map(str,(src/'lua').glob('*.c')),'-lz','-o','check'],cwd=temp,check=True)
    for script in [*root.glob('tests/*.lua'),*root.glob('docs/*/*.lua')]:
        subprocess.run(['./check',script],cwd=temp,check=True)
        for name in ['workspace','outside']:
            import shutil
            shutil.rmtree(folder/name)
        print('pass',script.name)
