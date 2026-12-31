#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

struct Il2CppClass;
struct Il2CppObject {
    Il2CppClass* klass;
    bool alive;
};
struct Il2CppClass {
    std::string name;
};
using Il2CppGCHandle = unsigned;
template<class T>
struct Array : Il2CppObject {
    size_t capacity;
    T m_Items[65536];
};
struct Il2CppType {
    std::string name;
};
struct MethodInfo {
    unsigned flags;
    bool is_generic;
    void* methodPointer;
    std::vector<Il2CppType> args;
    std::string name;
};
static Il2CppClass object_type{"UnityEngine.Object"}, game_object_type{"UnityEngine.GameObject"}, resources_type{"UnityEngine.Resources"};
static Il2CppObject first{&game_object_type,true}, second{&game_object_type,true}, type_object{&object_type,true};
static Array<Il2CppObject*> source{};
static unsigned next_handle=1, handles_created=0, handles_removed=0, query_count=0, find_count=0;
static bool unreadable_slots=false, no_array=false, extra_guard=false, primary=false, secondary=false;
static std::unordered_map<unsigned,Il2CppObject*> handles;
static Il2CppObject* target(unsigned handle) {
    auto it=handles.find(handle);
    return it==handles.end()?nullptr:it->second;
}
static Il2CppGCHandle new_handle(Il2CppObject* obj) {
    ++handles_created;
    handles.emplace(next_handle,obj);
    return next_handle++;
}
static void free_handle(Il2CppGCHandle handle) {
    if (handle) {
        ++handles_removed;
        assert(handles.erase(handle)==1);
    }
}
namespace BNM::Internal {
struct {
    decltype(&target) il2cpp_gchandle_get_target=target;
    decltype(&new_handle) il2cpp_gchandle_new=new_handle;
    decltype(&free_handle) il2cpp_gchandle_free=free_handle;
} il2cppMethods;
}
struct Class {
    explicit Class(Il2CppClass*) {}
    Il2CppObject* GetMonoType() {return &type_object;}
};
static Il2CppClass* find_class_cached(const char* name,const char*) {
    for (auto* item : {&object_type,&game_object_type,&resources_type}) if (item->name==name) return item;
    return nullptr;
}
static MethodInfo legacy_wrong{0x10,false,&first,{{"System.Int32"}},"wrong legacy"};
static MethodInfo legacy{0x10,false,&first,{{"System.Type"}},"legacy"};
static MethodInfo by_type_wrong{0x10,false,&first,{{"System.Type"},{"System.Boolean"}},"wrong newer"};
static int inactive_overload=0;
static bool expected_inactive=false;
static MethodInfo by_inactive{0x10,false,&first,{{"System.Type"},{"UnityEngine.FindObjectsInactive"}},"inactive"};
static MethodInfo by_both{0x10,false,&first,{{"System.Type"},{"UnityEngine.FindObjectsInactive"},{"UnityEngine.FindObjectsSortMode"}},"both"};
static MethodInfo by_type{0x10,false,&first,{{"System.Type"},{"UnityEngine.FindObjectsSortMode"}},"newer"};
static MethodInfo legacy_extra{0x10,false,&first,{{"System.Type"},{"System.Boolean"}},"legacy extra"};
static MethodInfo find_wrong{0x10,false,&first,{{"System.Int32"}},"wrong find"};
static MethodInfo find_exact{0x10,false,&first,{{"System.String"}},"find"};
static auto find_candidates(Il2CppClass*,const char* name,int argc) {
    std::vector<MethodInfo*> methods;
    if (std::string(name)=="FindObjectsOfType") {
        if (argc==1) {
            methods.push_back(&legacy_wrong);
            if (primary) methods.push_back(&legacy);
        } else if (secondary) methods.push_back(&legacy_extra);
    } else if (std::string(name)=="FindObjectsByType") {
        if (inactive_overload && argc==inactive_overload) {
            methods.push_back(argc==3?&by_both:&by_inactive);
            return methods;
        }
        if (argc!=2 || inactive_overload) return methods;
        methods={&by_type_wrong};
        if (!secondary) methods.push_back(&by_type);
    } else if (std::string(name)=="Find") {
        methods={&find_wrong,&find_exact};
    }
    return methods;
}
static const Il2CppType* bnm_method_parameter_type(MethodInfo* method,int idx) {return &method->args.at(idx);}
static std::string type_full_name(const Il2CppType* type) {return type->name;}
static bool class_metadata_readable(Il2CppClass* klass) {return klass!=nullptr;}
static bool safe_copy_bytes(const void* ptr,void* out,size_t count) {
    if (unreadable_slots && ptr==source.m_Items) return false;
    std::memcpy(out,ptr,count);
    return true;
}
static void* invoke_raw(MethodInfo* method,void* inst,void** args,char* err,size_t cap) {
    assert(inst==nullptr);
    if (method==&find_exact) {
        ++find_count;
        assert(std::string(static_cast<char*>(args[0]))=="present");
        return &first;
    }
    if (extra_guard) {
        std::snprintf(err,cap,"Unity main thread unavailable");
        return nullptr;
    }
    ++query_count;
    assert(args[0]==&type_object);
    if (method==&by_inactive || method==&by_both) {
        assert(*static_cast<int32_t*>(args[1])==int(expected_inactive));
        if (method==&by_both) assert(*static_cast<int32_t*>(args[2])==0);
        return no_array ? nullptr : &source;
    }
    assert(method==&legacy || method==&legacy_extra || method==&by_type);
    if (method==&legacy_extra) assert(!*static_cast<bool*>(args[1]));
    if (method==&by_type) assert(*static_cast<int32_t*>(args[1])==1);
    return no_array ? nullptr : &source;
}
static void push_object(lua_State* state,Il2CppObject* obj) {
    if (obj && obj->alive) lua_pushlightuserdata(state,obj);
    else lua_pushnil(state);
}
static void push_ref(lua_State* state,Il2CppClass*,Il2CppObject* obj) {push_object(state,obj);}
static bool address_plausible(uintptr_t) {return false;}
static bool is_readable_bytes(const void*,size_t) {return true;}
static uintptr_t lua_check_address(lua_State*,int) {return 0;}
struct lua_ref {Il2CppClass* klass;};
struct vec_value {};
static const char* mt_ref="", *mt_method="";
static void* test_udata(lua_State*,int,const char*) {return nullptr;}
static std::string lua_class_full_name(Il2CppClass* klass) {return klass->name;}
static bool read_vec(lua_State*,int,vec_value&) {return false;}
static bool ref_is_valid(lua_ref*) {return false;}
static uintptr_t ref_address_at(lua_State*,int,bool&) {return 0;}
static int destroy_object(lua_State*,uintptr_t,bool,float) {return 0;}
static Il2CppClass* class_from_arg(lua_State*,int) {return &game_object_type;}
static bool mt_on_main_thread() {return !extra_guard;}
static void* CreateMonoString(const char* str) {return const_cast<char*>(str);}
#define BNM_APP_NAMESPACE_OPEN
#include "lua_scene_impl.hpp"

static int run(lua_State* state,const char* code) {
    assert(!luaL_loadstring(state,code));
    return lua_pcall(state,0,LUA_MULTRET,0);
}
int main() {
    char error[192]{};
    for (int count : {2,3}) {
        inactive_overload=count;
        expected_inactive=true;
        assert(scene_find_by_type(&object_type,&type_object,true,error,sizeof(error))==&source);
        no_array=true;
        assert(!scene_find_by_type(&object_type,&type_object,true,error,sizeof(error)));
        no_array=false;
        expected_inactive=false;
        assert(find_objects_array(&game_object_type,error,sizeof(error))==&source);
    }
    inactive_overload=0;
    query_count=0;
    auto* state=luaL_newstate();
    assert(state);
    luaL_openlibs(state);
    lua_register(state,"objects",l_scene_get_objects);
    lua_register(state,"find_object",l_scene_find_object);
    source.capacity=3;
    source.m_Items[0]=&first;
    source.m_Items[1]=nullptr;
    source.m_Items[2]=&second;
    assert(!run(state,"local o=objects(); assert(#o==2 and o[3]==nil)"));
    assert(query_count==1 && handles_created==1 && handles_removed==0);
    second.alive=false;
    assert(!run(state,"assert(#objects()==1)"));
    assert(query_count==1 && handles_created==1);
    g_lua_scene_cache[&game_object_type].updated-=g_lua_scene_cache_ttl;
    assert(!run(state,"assert(#objects()==1)"));
    assert(query_count==2 && handles_created==2 && handles_removed==1);
    assert(lua_scene_cache_clear()==1 && handles.empty());

    secondary=true;
    source.capacity=0;
    assert(!run(state,"assert(#objects()==0)"));
    assert(query_count==3 && lua_scene_cache_clear()==1 && handles.empty());

    primary=true;
    source.capacity=3;
    unreadable_slots=true;
    assert(!run(state,"local ok,why=pcall(objects); assert(not ok and why:find('unreadable'))"));
    assert(g_lua_scene_cache.empty() && handles.empty());
    unreadable_slots=false;
    source.capacity=65537;
    assert(!run(state,"local ok,why=pcall(objects); assert(not ok and why:find('65536'))"));
    assert(handles.empty());
    no_array=true;
    assert(!run(state,"local ok,why=pcall(objects); assert(not ok and why:find('no array'))"));
    extra_guard=true;
    assert(!run(state,"local ok,why=pcall(objects); assert(not ok and why:find('main thread'))"));
    assert(!run(state,"assert(find_object('present'))"));
    assert(find_count==1);
    lua_close(state);
    state=luaL_newstate();
    assert(state);
    luaL_openlibs(state);
    const int status=luaL_dofile(state,"tests/scene_tools.lua");
    if (status) std::fprintf(stderr,"%s\n",lua_tostring(state,-1));
    lua_close(state);
    assert(!status);
    std::puts("PASS exact scene overloads, sorted fallback, sparse/dead results, single GC handle, expiry, failure cleanup");
}
