#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

enum { IL2CPP_TYPE_VOID = 1, IL2CPP_TYPE_OBJECT = 28 };
struct Il2CppType { int type; };
static Il2CppType object_type{IL2CPP_TYPE_OBJECT}, void_type{IL2CPP_TYPE_VOID};
struct MethodInfo {
    const char* name;
    int parameters_count = 0;
    int flags = 16;
    Il2CppType* return_type = &object_type;
    bool methodPointer = true, is_generic = false, is_inflated = false;
    Il2CppType* parameter = &object_type;
    MethodInfo* GetInfo() { return this; }
};
struct FieldInfo {
    const char* name;
    FieldInfo* GetInfo() { return this; }
};
struct PropertyInfo {
    const char* name;
    MethodInfo* get;
    MethodInfo* set;

};
struct Il2CppClass {
    std::vector<MethodInfo> methods;
    std::vector<FieldInfo> fields;
    PropertyInfo* properties = nullptr;
    uint16_t property_count = 0;
    Il2CppClass* parent = nullptr;
};
struct Class {
    Il2CppClass* k;
    bool IsValid() { return k; }
    Il2CppClass* GetClass() { return k; }
    Class GetParent() { return {k->parent}; }
    auto& GetMethods(bool) { return k->methods; }
    auto& GetFields(bool) { return k->fields; }

};
static bool address_plausible(uintptr_t p) { return p; }
static bool is_readable_bytes(const void* p,size_t) { return p; }
static std::string type_full_name(const Il2CppType* type) { return std::to_string(type->type); }
static bool safe_copy_cstring(const char* s,char* out,size_t n) {
    return s && snprintf(out,n,"%s",s)<int(n);
}
static bool safe_cstring_equals(const char* a,const char* b) { return a && !strcmp(a,b); }
static bool method_metadata_readable(const MethodInfo* m) { return m && m->name && m->return_type; }
static bool field_metadata_readable(FieldInfo* f) { return f; }
static bool class_metadata_readable(Il2CppClass* k) { return k; }
static Il2CppType* bnm_method_parameter_type(MethodInfo* m,int) { return m->parameter; }
#include "members.hpp"

struct lua_ref { Il2CppClass* klass; uintptr_t inst; };
struct Il2CppObject {};
static const char* mt_ref = "test_ref";
static int value = 42;
static int invoke_method_info(lua_State* L, MethodInfo* method, Il2CppObject*, int first, int argc) {
    assert(argc==method->parameters_count);
    if (argc) {
        value=luaL_checkinteger(L,first);
        return 0;
    }
    lua_pushinteger(L,value);
    return 1;
}
static int l_ref_call_member(lua_State* L) {
    auto* r=static_cast<lua_ref*>(lua_touserdata(L,lua_upvalueindex(1)));
    const auto& methods=find_candidates(r->klass,lua_tostring(L,lua_upvalueindex(2)),0);
    assert(methods.size()==1);
    return invoke_method_info(L,methods.front(),nullptr,1,0);
}
static int read_field(lua_State*,lua_ref*,FieldInfo*) { std::abort(); }
static int write_field(lua_State*,lua_ref*,FieldInfo*,int) { std::abort(); }
#include "index.hpp"

int main() {
    Il2CppClass player{{{"get_Instance"}}};
    assert(find_lua_member(&player,"get_Instance").has_method);
    assert(find_lua_member(&player,"Instance").getter==&player.methods[0]);
    assert(find_lua_member(&player,"Instance").getter==&player.methods[0]);
    Il2CppClass late;
    assert(!find_lua_member(&late,"Instance").found);
    assert(find_candidates(&late,"get_Instance",0).empty());
    late.methods.push_back({"get_Instance"});
    assert(find_lua_member(&late,"Instance").getter==&late.methods[0]);
    assert(find_candidates(&late,"get_Instance",0).size()==1);
    Il2CppClass transform{{{"get_position",0,0},{"set_position",1,0,&void_type}}};
    Il2CppClass child;
    child.parent=&transform;
    auto pos=find_lua_member(&child,"position");
    assert(pos.getter==&transform.methods[0] && pos.setter==&transform.methods[1]);
    Il2CppClass hidden{{{"get_position",0,0}}};
    hidden.parent=&transform;
    assert(!find_lua_member(&hidden,"position").setter);
    Il2CppClass fields{{{"get_name"},{"set_name",1,16,&void_type}},{{"name"}}};
    auto named=find_lua_member(&fields,"name");
    assert(named.field && !named.setter && !named.getter);
    Il2CppClass methods{{{"Run"},{"get_Run"},{"get_Item",1},{"get_Wrong",0,16,&void_type},{"set_only",1,0,&void_type}}};
    assert(find_lua_member(&methods,"Run").has_method);
    assert(!find_lua_member(&methods,"Item").found);
    assert(!find_lua_member(&methods,"Wrong").found);
    assert(find_lua_member(&methods,"only").setter==&methods.methods[4]);
    MethodInfo missing{"get_Instance",0,16,&object_type,false};
    PropertyInfo property{"Instance",&missing,nullptr};
    Il2CppClass partial{{{"get_Instance"}},{},&property,1};
    assert(find_lua_member(&partial,"Instance").getter==&partial.methods[0]);
    Il2CppClass ambiguous{{{"set_X",1,0,&void_type},{"set_X",1,0,&void_type}}};
    assert(!find_lua_member(&ambiguous,"X").setter);
    Il2CppClass generic{{{"get_Value",0,16,&object_type,true,true}}};
    assert(!find_lua_member(&generic,"Value").getter);
    Il2CppClass mixed{{{"get_X"},{"set_X",1,0,&void_type}}};
    assert(!find_member(&mixed,"X").setter);
    Il2CppClass mismatch{{{"get_X"},{"set_X",1,16,&void_type}}};
    mismatch.methods[1].parameter=&void_type;
    assert(!find_member(&mismatch,"X").setter);
    auto* state=luaL_newstate();
    luaL_openlibs(state);
    luaL_newmetatable(state,mt_ref);
    lua_pushcfunction(state,l_ref_index);
    lua_setfield(state,-2,"__index");
    lua_pushcfunction(state,l_ref_newindex);
    lua_setfield(state,-2,"__newindex");
    for (auto* k : {&player,&child}) {
        auto* ref=static_cast<lua_ref*>(lua_newuserdata(state,sizeof(lua_ref)));
        *ref={k,0};
        lua_pushvalue(state,-2);
        lua_setmetatable(state,-2);
        lua_setglobal(state,k==&player?"player_class":"child");
    }
    int status=luaL_dostring(state,R"(
        assert(player_class.get_Instance()==42)
        assert(player_class.Instance==42)
        assert(not pcall(function() player_class.Instance=1 end))
        assert(not pcall(function() return player_class.instance end))
        for i=1,10000 do
            child.position=i
            assert(child.position==i)
        end
    )");
    if (status) fprintf(stderr,"%s\n",lua_tostring(state,-1));
    assert(!status);
    lua_close(state);
    puts("PASS Lua dot access, explicit getter, read-only errors and 10000 write/read cycles");
    puts("PASS static, inherited, hidden, field, method, indexer, incomplete and delayed metadata, overloaded and generic accessors");
}
