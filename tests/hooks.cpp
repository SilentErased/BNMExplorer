#include <algorithm>
#include <cassert>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <unistd.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "variant_callbacks.hpp"

#define UNITY_VER 600
using namespace explorer_callbacks;
struct Il2CppObject { uint64_t header[2]; };
namespace BNM {
    namespace Structures::Mono { struct String {}; }
    static bool CurrentIl2CppThread() { return true; }
}
static void push_object(lua_State* l, Il2CppObject* p) {
    if (p) lua_pushlightuserdata(l,p);
    else lua_pushnil(l);
}
static bool safe_managed_string_to_utf8(const BNM::Structures::Mono::String*,std::string&) { return false; }
#include "values.inc"

enum class arg_shape {normal,byref,inplace};
enum { IL2CPP_TYPE_VALUETYPE=17, IL2CPP_TYPE_BYREF=16, IL2CPP_TYPE_PTR=15, IL2CPP_TYPE_FNPTR=27, IL2CPP_TYPE_I=24, IL2CPP_TYPE_U=25 };
struct Il2CppClass;
struct Il2CppType {
    std::string name;
    bool byref=false;
    unsigned attrs=0;
    Il2CppClass* klass=nullptr;
    int type=0;
    struct { const Il2CppType* type=nullptr; } data;
};
struct FieldInfo {
    const char* name;
    Il2CppType* type;
    int offset;
    FieldInfo* GetInfo() { return this; }
};
struct Il2CppClass {
    int minimumAlignment=4;
    size_t size=0;
    std::vector<FieldInfo> fields;
    const Il2CppType* byval=nullptr;
};
static const Il2CppType* l_class_type(Il2CppClass* c) { return c->byval; }
struct Class {
    const Il2CppType* t;
    bool IsValid() const { return t && t->klass; }
    Il2CppClass* GetClass() const { return t->klass; }
    auto GetFields(bool) const { return t->klass->fields; }
};
struct MethodInfo {
    const char* name;
    const Il2CppType* return_type;
    void* methodPointer;
    unsigned flags;
    std::vector<const Il2CppType*> args;
    unsigned parameters_count=static_cast<unsigned>(args.size());
    bool is_generic=false;
};
static std::vector<MethodInfo*> methods;
static Il2CppClass owner;
static const Il2CppType* bnm_method_parameter_type(const MethodInfo* m,unsigned i) { return m->args.at(i); }
static auto type_full_name(const Il2CppType* t) { return t->name; }
static auto kind_from_type(const Il2CppType* t) { return kind_from_name(t->name); }
static auto enum_underlying_kind(const Il2CppType*) { return value_kind::unsupported; }
static auto struct_data_size(const Il2CppType* t) { return t->klass?t->klass->size:0; }
static auto arg_shape_of(const Il2CppType* t) { return t->byref?arg_shape::byref:t->klass?arg_shape::inplace:arg_shape::normal; }
static bool bnm_type_is_value_type(const Il2CppType* t) { return t->klass || (kind_from_type(t)!=value_kind::unknown && kind_from_type(t)!=value_kind::object); }
static auto field_storage_size(FieldInfo* f,value_kind k) { return f->type->klass?struct_data_size(f->type):kind_size(k); }
static bool class_metadata_readable(const Il2CppClass* p) { return p; }
static bool method_metadata_readable(const MethodInfo* p) { return p; }
static bool field_metadata_readable(const FieldInfo* p) { return p; }
static auto bnm_method_class(MethodInfo*) { return &owner; }
static bool bnm_class_is_value_type(Il2CppClass*) { return false; }
static std::string lua_class_full_name(Il2CppClass*) { return "Training"; }
static auto find_class_cached(const char*,const char*) { return &owner; }
static auto find_candidates(Il2CppClass*,const char* name,int count) {
    std::vector<MethodInfo*> result;
    for (auto m:methods) if (!strcmp(m->name,name) && (count<0 || (int)m->parameters_count==count)) result.push_back(m);
    return result;
}
struct lua_ref { uintptr_t inst; };
static void* test_udata(lua_State*,int,const char*) { return nullptr; }
static void* CreateMonoString(const char*) { return nullptr; }
static uintptr_t lua_check_address(lua_State* l,int i) { return strtoull(lua_tostring(l,i),nullptr,0); }
static uintptr_t ref_address_at(lua_State* l,int i,bool&) { return lua_check_address(l,i); }
static std::string last_message;
static void rt_append_output(const std::string& msg) { last_message=msg; }
static void rt_push_error_handler(lua_State* l) { lua_pushcfunction(l,[](lua_State*){return 1;}); }
static int rt_pcall(lua_State* l,int n,int r,int e) { return lua_pcall(l,n,r,e); }
static double clock_value=1;
static double rt_now() { return clock_value; }
struct il2cpp_thread_scope {};
static struct { lua_State* state; std::recursive_mutex mtx; double deadline; std::atomic<bool> stop_requested; } g_rt;
static bool main_thread=true;
static bool mt_on_main_thread() { return main_thread; }
static bool mt_owns_hook_target(void*) { return false; }
static std::atomic<void*> g_tick_address;
static bool native_hook_target_registered(void*) { return true; }
static bool native_hook_target_reserve(void*) { return true; }
static void native_hook_target_release(void*) {}
static void symbols_ensure() {}
static std::string symbols_describe(uintptr_t) { return "sample"; }
struct journal_scope { const char* name; std::string label; bool ok=true; };
using dobby_dummy_func_t=void(*)();
static constexpr int RT_SUCCESS=0;
static int DobbyHook(void* fn,dobby_dummy_func_t,dobby_dummy_func_t* original) {
    *original=reinterpret_cast<dobby_dummy_func_t>(fn);
    return RT_SUCCESS;
}
static void DobbyDestroy(void*) {}
#include "hooks.inc"

static void run(const char* code) {
    auto l=g_rt.state;
    if (luaL_dostring(l,code)) {
        fprintf(stderr,"%s\n%s\n",code,lua_tostring(l,-1));
        std::abort();
    }
    assert(lua_gettop(l)==0);
}

struct vector3 { float x,y,z; };
struct hit_data { vector3 point,normal; float distance; int collider; };
static int originals;
static uint64_t probe(LUA_HOOK_PARAMS) {
    ++originals;
    assert(a0==77 && a1==2 && a2==0);
    auto normal=reinterpret_cast<const vector3*>(a3);
    auto& d=*reinterpret_cast<float*>(a4);
    auto& point=*reinterpret_cast<vector3*>(a5);
    auto& hit=*reinterpret_cast<hit_data*>(a6);
    d+=1;
    point={0,normal->y*d,0};
    hit={point,*normal,d,81};
    return 1;
}
static lua_hook_vec_ret add(LUA_HOOK_PARAMS) {
    ++originals;
    auto r=lua_hook_regs LUA_HOOK_REGS;
    lua_hook_vec_ret result{};
    for (int i=0;i<3;i++) result.v[i]=lua_hook_reg_to_float(r.d[i])+lua_hook_reg_to_float(r.d[i+3]);
    return result;
}
static uint64_t pair_value(LUA_HOOK_PARAMS) { ++originals; return a0; }
static uint64_t identity(LUA_HOOK_PARAMS) { ++originals; return 0; }
static uint64_t identity_motion(LUA_HOOK_PARAMS) { ++originals; return 0; }
static uint64_t identity_pair(LUA_HOOK_PARAMS) { ++originals; return 2; }
static lua_hook_vec_ret identity_tint(LUA_HOOK_PARAMS) { return {{12,0,0,0}}; }
static lua_hook_vec_ret identity_rotate(LUA_HOOK_PARAMS) { return {{9,0,0,0}}; }
static uint64_t identity_switch(LUA_HOOK_PARAMS) { return 8; }
static uint64_t limit(LUA_HOOK_PARAMS) { ++originals; return a0; }
static uint64_t sum(LUA_HOOK_PARAMS) { ++originals; return a0+a1+a2+a3+a4+a5+a6; }
static uint64_t copy_hit(LUA_HOOK_PARAMS) {
    ++originals;
    return reinterpret_cast<hit_data*>(a0)->collider;
}
static void notify_once(LUA_HOOK_PARAMS) { ++originals; }
static uint64_t pass_owner(LUA_HOOK_PARAMS) { ++originals; return a0; }
static uint64_t measure_word(LUA_HOOK_PARAMS) { return a0+1; }
static lua_hook_vec_ret coordinates(LUA_HOOK_PARAMS) {
    return {{lua_hook_reg_to_float(d0),lua_hook_reg_to_float(d1),0,0}};
}
static int slot(const char* name) {
    auto l=g_rt.state;
    lua_getglobal(l,name);
    assert(lua_isnumber(l,-1));
    int value=lua_tointeger(l,-1)-1;
    lua_pop(l,1);
    return value;
}
#if defined(__aarch64__)
struct test_pair { int a,b; };
struct vector2 { float x,y; };
struct vector4 { float x,y,z,w; };
static test_pair typed_pair(test_pair value, const MethodInfo* method) {
    ++originals;
    assert(method && method->parameters_count==1);
    return {value.a+1,value.b+1};
}
static vector2 typed_offset(vector2 a, vector2 b, const MethodInfo* method) {
    ++originals;
    assert(method && method->parameters_count==2);
    return {a.x+b.x,a.y+b.y};
}
static vector4 typed_rotate(vector4 a, vector4 b, const MethodInfo* method) {
    ++originals;
    assert(method && method->parameters_count==2);
    return {a.x+b.x,a.y+b.y,a.z+b.z,a.w+b.w};
}
static bool typed_instance(Il2CppObject* self, int layer, Il2CppObject* other, const vector3* normal,
                           float* distance, vector3* point, hit_data* hit, const MethodInfo* method) {
    ++originals;
    assert(self && self->header[0]==99 && !other && layer==5 && method && method->parameters_count==6);
    *distance+=2;
    *point={0,normal->y * *distance,0};
    *hit={*point,*normal,*distance,33};
    return true;
}
static void check_typed_layouts(MethodInfo instance, Il2CppType* pair, Il2CppType* v2, Il2CppType* v4, Il2CppType* quat) {
    instance.name="StepTyped";
    instance.methodPointer=(void*)typed_instance;
    MethodInfo pair_op{"PairTyped",pair,(void*)typed_pair,16,{pair}};
    MethodInfo offset{"Offset",v2,(void*)typed_offset,16,{v2,v2}};
    MethodInfo rotate{"RotateTyped",quat,(void*)typed_rotate,16,{v4,quat}};
    methods={&instance,&pair_op,&offset,&rotate};
    run(R"lua(
        local owner=luabnm.mod({id="typed.layouts"})
        step_slot=owner:patch("Training","StepTyped","int,object,in Vector3,ref float,out Vector3,out RaycastHit",{
            prefix=function(c)
                assert(c.instance and c:get(1)==2 and c:get(2)==nil and c:get(3).y==1)
                c:set(1,5)
                c:set(4,4)
            end,
            postfix=function(c)
                assert(c.ran_original and c.result and c:get(5).y==6 and c:get(6,"distance")==6)
                c:set(6,"distance",8)
                c.result=false
            end
        }).hook_id
        pair_slot=owner:patch("Training","PairTyped","Training.Pair",{
            prefix=function(c) c:set(1,"a",7) end,
            postfix=function(c) c:set_result("b",c:get_result("b")+3) end
        }).hook_id
        offset_slot=owner:patch("Training","Offset","Vector2,Vector2",{
            prefix=function(c) c:set(2,{2,4}) end,
            postfix=function(c) c.result={c.result.x,c.result.y+1} end
        }).hook_id
        rotate_slot=owner:patch("Training","RotateTyped","Vector4,Quaternion",{
            prefix=function(c) c:set(2,{1,2,3,4}) end,
            postfix=function(c)
                local v=c.result
                v.w=v.w*2
                c.result=v
            end
        }).hook_id
    )lua");
    auto step=reinterpret_cast<decltype(&typed_instance)>(g_lua_hook_word_thunks[slot("step_slot")]);
    auto copy=reinterpret_cast<decltype(&typed_pair)>(g_lua_hook_word_thunks[slot("pair_slot")]);
    auto shift=reinterpret_cast<decltype(&typed_offset)>(g_lua_hook_vec_thunks[slot("offset_slot")]);
    auto rotate_value=reinterpret_cast<decltype(&typed_rotate)>(g_lua_hook_vec_thunks[slot("rotate_slot")]);
    auto before=originals;
    Il2CppObject self{{99,0}};
    vector3 normal{0,1,0},point{};
    float distance=1;
    hit_data hit{};
    assert(!step(&self,2,nullptr,&normal,&distance,&point,&hit,&instance));
    assert(point.y==6 && distance==6 && hit.distance==8 && hit.collider==33);
    auto value=copy({1,2},&pair_op);
    assert(value.a==8 && value.b==6);
    auto xy=shift({1,2},{0,0},&offset);
    assert(xy.x==3 && xy.y==7);
    auto q=rotate_value({1,2,3,4},{0,0,0,0},&rotate);
    assert(q.x==2 && q.y==4 && q.z==6 && q.w==16 && originals==before+4);
    run("assert(luabnm.unload('typed.layouts') and #luabnm.patches()==0)");
    puts("AArch64 instance, custom value and vector layout checks passed");
}
static vector3 typed_move(vector3 first, vector3 second, const MethodInfo* method) {
    ++originals;
    assert(method && method->parameters_count==2);
    return {first.x+second.x, first.y+second.y, first.z+second.z};
}
static bool typed_probe(vector3 origin, float radius, vector3 movement, float scale, vector3* point, hit_data* hit, const MethodInfo* method) {
    ++originals;
    assert(method && method->parameters_count==6);
    *point={origin.x+movement.x*scale,origin.y+movement.y*scale,origin.z+movement.z*scale};
    *hit={*point,{0,1,0},radius,77};
    return true;
}
static void check_typed_calls(Il2CppType* v3, Il2CppType* real, Il2CppType* boolean, Il2CppType* point_type, Il2CppType* hit_type) {
    MethodInfo move{"MoveTyped",v3,(void*)typed_move,16,{v3,v3}};
    MethodInfo probe_method{"Sweep",boolean,(void*)typed_probe,16,{v3,real,v3,real,point_type,hit_type}};
    methods={&move,&probe_method};
    run(R"lua(
        typed=luabnm.mod({id="typed"})
        move_slot=typed:patch("Training","MoveTyped",2,{
            prefix=function(c) c:set(2,{1,2,3}) end,
            postfix=function(c) local value=c.result value.y=value.y+10 c.result=value end
        }).hook_id
        probe_slot=typed:patch("Training","Sweep","Vector3,float,Vector3,float,out Vector3,out RaycastHit",{
            prefix=function(c)
                assert(c:get(1).z==3 and c:get(2)==4 and c:get(3).x==5 and c:get(4)==8)
                c:set(4,2)
            end,
            postfix=function(c)
                assert(c.result and c:get(5).z==17 and c:get(6,"distance")==4)
                c:set(5,{7,8,9})
                c:set(6,"distance",11)
                c.result=false
            end
        }).hook_id
    )lua");
    auto typed_sum=reinterpret_cast<decltype(&typed_move)>(g_lua_hook_vec_thunks[slot("move_slot")]);
    auto sweep=reinterpret_cast<decltype(&typed_probe)>(g_lua_hook_word_thunks[slot("probe_slot")]);
    auto before=originals;
    auto v=typed_sum({1,1,1},{0,0,0},&move);
    assert(v.x==2 && v.y==13 && v.z==4);
    vector3 p{};
    hit_data hit{};
    assert(!sweep({1,2,3},4,{5,6,7},8,&p,&hit,&probe_method));
    assert(p.y==8 && hit.distance==11 && hit.point.x==11 && hit.collider==77 && originals==before+2);
    run("typed:unload()");
    assert(sweep({1,2,3},4,{5,6,7},8,&p,&hit,&probe_method));
    assert(p.y==50 && hit.distance==4 && originals==before+3);
    puts("AArch64 typed call checks passed");
}
#endif
static void benchmark(int id, int expected, const char* mode) {
    lua_hook_regs regs{};
    regs.x[0]=1;
    auto fn=g_lua_hook_word_thunks[id];
    for (int i=0;i<5000;i++) assert(fn(LUA_HOOK_UNPACK(regs))==(unsigned)expected);
    lua_State* l=g_rt.state;
    lua_gc(l,LUA_GCCOLLECT,0);
    int start_kb=lua_gc(l,LUA_GCCOUNT,0);
#if defined(__aarch64__)
    const int count=500;
#else
    const int count=100000;
#endif
    auto start=std::chrono::steady_clock::now();
    uint64_t result=0;
    for (int i=0;i<count;i++) result+=fn(LUA_HOOK_UNPACK(regs));
    auto duration=std::chrono::steady_clock::now()-start;
    assert(result==(unsigned)expected*count);
    int end_kb=lua_gc(l,LUA_GCCOUNT,0);
    lua_gc(l,LUA_GCCOLLECT,0);
    printf("%s %.1f ns/call, Lua %d/%d/%d KiB\n",mode,std::chrono::duration<double,std::nano>(duration).count()/count,start_kb,end_kb,lua_gc(l,LUA_GCCOUNT,0));
}
int main(int argc, char** argv) {
    auto l=g_rt.state=luaL_newstate();
    luaL_openlibs(l);
    register_lua_hooks(l);
    static const callback_set callbacks={dispatch_word,dispatch_float,dispatch_double,dispatch_vec,nullptr};
    assert(select_callbacks(callbacks));
    Il2CppType integer{"System.Int32"}, v3{"UnityEngine.Vector3"}, output{"UnityEngine.Vector3",true,2};
    MethodInfo test{"step",&integer,nullptr,16,{&integer,&v3,&output}};
    std::string error;
    lua_hook_entry plan;
    plan.is_static=true;
    plan.param_count=3;
    assert(lua_hook_assign_registers(&test,plan,error));
    assert(plan.params[0].reg==0 && plan.params[1].reg==0 && plan.params[2].reg==1);
    Il2CppType boolean{"System.Boolean"}, real{"System.Single"}, object{"System.Object"};
    Il2CppType normal_type{"UnityEngine.Vector3",true,1},distance_type{"System.Single",true};
    const int base=sizeof(Il2CppObject);
    Il2CppClass hit_class{4,sizeof(hit_data),{{"m_Point",&v3,base},{"m_Normal",&v3,base+12},{"m_Distance",&real,base+24},{"m_Collider",&integer,base+28}}};
    Il2CppType hit_value{"UnityEngine.RaycastHit",false,0,&hit_class};
    hit_class.byval=&hit_value;
    Il2CppType hit_type{"UnityEngine.RaycastHit",true,2,&hit_class};
    MethodInfo inspect{"Probe",&boolean,(void*)probe,0,{&integer,&object,&normal_type,&distance_type,&output,&hit_type}};
    MethodInfo vector_sum{"Move",&v3,(void*)add,16,{&v3,&v3}};
    MethodInfo larger{"Move",&v3,(void*)add,16,{&v3,&v3,&v3}};
    MethodInfo maximum{"Sum",&integer,(void*)sum,16,{&integer,&integer,&integer,&integer,&integer,&integer,&integer}};
    MethodInfo overflow=maximum;
    overflow.flags=0;
    overflow.name="TooMany";
    MethodInfo speed{"Speed",&integer,(void*)measure_word,16,{&integer}};
    methods={&inspect,&vector_sum,&larger,&maximum,&overflow,&speed};
    run(R"lua(
        assert(not pcall(hook_get_ref,1))
        assert(not pcall(hook_set_ref,1,1))
        assert(not pcall(hook_method,"Training","Move",nil,print))
        assert(not pcall(hook_method,"Training","Move","(Vector3,,Vector3)",print))
        assert(not pcall(hook_method,"Training","Move","Vector3,Vector3[",print))
        assert(not pcall(hook_method,"Training","Probe","int,object,ref Vector3,float&,Vector3&,RaycastHit&",print))
        local ok, err=pcall(hook_method,"Training","Move",3,print)
        assert(not ok and err:find("parameter 3"))
        ok,err=pcall(hook_method,"Training","TooMany",7,print)
        assert(not ok and err:find("parameter 7"))
        sum_id=hook_method("Training","Sum",7,function(a,b,c,d,e,f,g)
            assert(a==1 and g==7)
            return hook_original(10)
        end)
        move=hook_method("Training","Move","(UnityEngine.Vector3, Vector3)",function(a,b)
            b.z=20
            local r=hook_original(a,b)
            r.y=r.y+1
            return r
        end)
        probe_id=hook_method("Training","Probe","int, object, in Vector3, ref float, out Vector3, out UnityEngine.RaycastHit",function(self,layer,obj,n,d,p,h)
            assert(self and layer==2 and obj==nil and type(h)=="string")
            assert(not pcall(hook_get_ref,1))
            assert(not pcall(hook_set_ref,3,{x=1,y=1,z=1}))
            assert(not pcall(hook_get_ref,5))
            assert(not pcall(hook_set_ref,6,"distance",1))
            assert(hook_get_ref(3).y==1)
            assert(not pcall(hook_set_ref,4,0/0))
            hook_set_ref(4,hook_get_ref(4)+2)
            assert(hook_get_ref(4)==3)
            assert(hook_original())
            assert(hook_get_ref(6,"m_Point").y==4 and hook_get_ref(5).y==4)
            assert(not pcall(hook_get_ref,6,"missing"))
            hook_set_ref(6,"distance",hook_get_ref(6,"distance")+1)
            hook_set_ref(5,{x=0,y=8,z=0})
            return false
        end)
        local params=get_hook(probe_id).parameters
        assert(params[3].mode=="in" and params[4].mode=="ref" and params[5].mode=="out")
        assert(params[6].typed_ref and #params[6].fields==4)
    )lua");
    lua_hook_regs words{{1,2,3,4,5,6,7,0},{}};
    assert(g_lua_hook_word_thunks[slot("sum_id")](LUA_HOOK_UNPACK(words))==37);
    lua_hook_regs vectors{};
    for(int i=0;i<6;i++) vectors.d[i]=lua_hook_float_to_reg(i+1);
    auto move=g_lua_hook_vec_thunks[slot("move")];
    auto total=move(LUA_HOOK_UNPACK(vectors));
    assert(total.v[0]==5 && total.v[1]==8 && total.v[2]==23);
    vector3 normal{0,1,0},point{};
    float distance=1;
    hit_data hit{};
    lua_hook_regs mixed{{77,2,0,(uintptr_t)&normal,(uintptr_t)&distance,(uintptr_t)&point,(uintptr_t)&hit,0},{}};
    auto call=g_lua_hook_word_thunks[slot("probe_id")];
    assert(call(LUA_HOOK_UNPACK(mixed))==0);
    assert(distance==4 && point.y==8 && hit.distance==5 && hit.point.y==4 && hit.collider==81);
    run("set_hook_callback(probe_id,function() hook_set_ref(4,99) error('expected') end)");
    assert(call(LUA_HOOK_UNPACK(mixed))==1 && distance==5);
    run("set_hook_callback(probe_id,function() hook_original() hook_set_ref(4,99) error('expected') end)");
    int before=originals;
    assert(call(LUA_HOOK_UNPACK(mixed))==1 && distance==6 && originals==before+1);
    run("set_hook_callback(probe_id,function() hook_set_ref(4,20) end)");
    main_thread=false;
    assert(call(LUA_HOOK_UNPACK(mixed))==1 && distance==7);
    main_thread=true;
    assert(call(LUA_HOOK_UNPACK(mixed))==1 && distance==21);
    run("set_hook_callback(probe_id,function() hook_set_ref(4,99) unhook_method(probe_id) end)");
    assert(call(LUA_HOOK_UNPACK(mixed))==1 && distance==22);
    run("assert(not has_method_hook(probe_id))");
    lua_pushcfunction(l,[](lua_State* state) { lua_pushboolean(state,mt_on_main_thread()); return 1; });
    lua_setglobal(l,"is_main_thread");
    assert(argc==4);
    if (luaL_dofile(l,argv[1])) {
        fprintf(stderr,"%s\n",lua_tostring(l,-1));
        std::abort();
    }
    for (int pass=0; pass<3; ++pass) {
        const int count=1000;
        lua_gc(l,LUA_GCCOLLECT,0);
        const int start_kb=lua_gc(l,LUA_GCCOUNT,0);
        auto start=std::chrono::steady_clock::now();
        for (int i=0;i<count;++i) {
            distance=1;
            assert(call(LUA_HOOK_UNPACK(mixed))==1);
            assert(distance==4 && point.y==5 && hit.point.y==5 && hit.distance==4 && hit.collider==81);
        }
        auto elapsed=std::chrono::steady_clock::now()-start;
        int end_kb=lua_gc(l,LUA_GCCOUNT,0);
        lua_gc(l,LUA_GCCOLLECT,0);
        printf("probe %.1f ns/call, Lua %d/%d/%d KiB\n",std::chrono::duration<double,std::nano>(elapsed).count()/count,start_kb,end_kb,lua_gc(l,LUA_GCCOUNT,0));
    }
    run("assert(stop_probe())");
    distance=1;
    assert(call(LUA_HOOK_UNPACK(mixed))==1 && distance==2 && point.y==2 && hit.point.y==2);
    run("set_hook_callback(move,function() return {x=1,z=2} end)");
    total=move(LUA_HOOK_UNPACK(vectors));
    assert(total.v[2]==9);
    run("set_hook_callback(move,function() return setmetatable({},{__index=function() error('conversion') end}) end)");
    for(int i=0;i<3;i++) assert(move(LUA_HOOK_UNPACK(vectors)).v[0]==5);
    run("assert(not has_method_hook(move) and get_hook(move).failures==3)");
    assert(!g_lua_hook_depth && !lua_hook_output && !lua_hook_changes && !g_rt.deadline && lua_gettop(l)==0);
    Il2CppClass pair_class{4,8,{{"a",&integer,base},{"b",&integer,base+4}}};
    Il2CppClass point_class{4,8,{{"x",&real,base},{"y",&real,base+4}}};
    Il2CppType pair{"Training.Pair",false,0,&pair_class},coords{"Training.Point",false,0,&point_class};
    MethodInfo pair_method{"Pair",&pair,(void*)pair_value,16,{&pair}};
    MethodInfo coords_method{"Coords",&coords,(void*)coordinates,16,{&coords}};
    MethodInfo copy{"Copy",&integer,(void*)copy_hit,16,{&hit_value}};
    MethodInfo unsupported{"Big",&hit_value,(void*)limit,16,{}};
    Il2CppType f64{"System.Double"};
    Il2CppClass packed3{4,12,{{"v",&v3,base}}};
    Il2CppClass packed4{4,16,{{"v",&v3,base},{"w",&real,base+12}}};
    Il2CppClass double_class{8,8,{{"d",&f64,base}}};
    Il2CppClass single_class{4,4,{{"f",&real,base}}};
    Il2CppClass padded{4,8,{{"x",&integer,base}}};
    Il2CppClass overlap{4,4,{{"x",&integer,base},{"y",&real,base}}};
    Il2CppClass managed{8,8,{{"owner",&object,base}}};
    auto storage=[](Il2CppClass& cls) {
        Il2CppType type{"Training.Record",false,0,&cls};
        lua_hook_param result{};
        return lua_hook_return_storage(&type,result);
    };
    assert(storage(single_class)==value_kind::float32);
    assert(storage(packed3)==value_kind::vec3);
    assert(storage(packed4)==value_kind::vec4);
    assert(storage(double_class)==value_kind::float64);
    assert(storage(padded)==value_kind::unsupported);
    assert(storage(overlap)==value_kind::unsupported);
    assert(storage(managed)==value_kind::unsupported);
    methods={&pair_method,&coords_method,&copy,&unsupported,&speed};
    run(R"lua(
        local ok,err=pcall(hook_method,"Training","Big",0,print)
        assert(not ok and err:find("unsupported return"))
        pair_id=hook_method("Training","Pair",1,function(a)
            local p=hook_original(a)
            assert(p.type=="Training.Pair" and #p.data==8)
            p.data=string.char(55)..p.data:sub(2)
            return p
        end)
        coord_id=hook_method("Training","Coords",1,function(v)
            local p=hook_original(v)
            assert(p.type=="Training.Point" and p.size==8)
            p.data=p.data:sub(5)..p.data:sub(1,4)
            return p
        end)
        copy_id=hook_method("Training","Copy",1,function(h)
            h.data=h.data:sub(1,28)..string.char(91,0,0,0)
            return hook_original(h)
        end)
    )lua");
    words.x[0]=0x1234567800000001ULL;
    assert(g_lua_hook_word_thunks[slot("pair_id")](LUA_HOOK_UNPACK(words))==0x1234567800000037ULL);
    auto coords_result=g_lua_hook_vec_thunks[slot("coord_id")](LUA_HOOK_UNPACK(vectors));
    assert(coords_result.v[0]==2 && coords_result.v[1]==1);
    words.x[0]=(uintptr_t)&hit;
    assert(g_lua_hook_word_thunks[slot("copy_id")](LUA_HOOK_UNPACK(words))==91 && hit.collider==81);
    run("assert(unhook_all_methods()==4) assert(unhook_all_methods()==0)");
    Il2CppType v2{"UnityEngine.Vector2"},v4{"UnityEngine.Vector4"},quat{"UnityEngine.Quaternion"},color{"UnityEngine.Color"};
    Il2CppType velocity{"UnityEngine.Vector3",true},out_hit{"UnityEngine.Vector3",true,2};
    Il2CppType output_data{"Training.Pair",true,0,&pair_class};
    pair_class.byval=&pair;
    MethodInfo rotate{"Rotate",&quat,(void*)identity_rotate,16,{&v4,&quat}};
    MethodInfo tint{"Tint",&color,(void*)identity_tint,16,{&v2,&color}};
    MethodInfo set_motion{"TryMove",&boolean,(void*)identity,16,{&velocity,&out_hit}};
    MethodInfo update_pair{"Update",&integer,(void*)pair_value,16,{&output_data}};
    MethodInfo a{"Switch",&integer,(void*)identity_switch,16,{&v3}};
    MethodInfo b{"Switch",&integer,(void*)identity,16,{&velocity}};
    Il2CppType other{"Other.Vector3"};
    MethodInfo c{"Switch",&integer,(void*)limit,16,{&other}};
    methods={&rotate,&tint,&set_motion,&update_pair,&a,&b,&speed};
    run(R"lua(
        assert(not pcall(hook_method,"Training","Switch",1,print))
        value_id=hook_method("Training","Switch","Vector3",function() end)
        assert(get_hook(value_id).parameters[1].mode=="value")
        assert(unhook_method(value_id))
        ref_id=hook_method("Training","Switch","Vector3&",function() end)
        assert(get_hook(ref_id).parameters[1].mode=="ref")
        assert(unhook_method(ref_id))
    )lua");
    methods.push_back(&c);
    run("assert(not pcall(hook_method,'Training','Switch','Vector3',print))");
    methods={&rotate,&tint,&set_motion,&update_pair,&speed};
    run(R"lua(
        rotation=hook_method("Training","Rotate",2,function(v,q)
            return {v.x,v.y,q.z,q.w}
        end)
        tint=hook_method("Training","Tint",2,function(uv,c)
            return {r=uv.x,g=uv.y,b=c.b}
        end)
        local ok,err=pcall(hook_method,"Training","TryMove",2,print)
        assert(not ok and err:find("shared by different"))
    )lua");
    for(int i=0;i<8;i++) vectors.d[i]=lua_hook_float_to_reg(i+1);
    auto rotated=g_lua_hook_vec_thunks[slot("rotation")](LUA_HOOK_UNPACK(vectors));
    auto tinted=g_lua_hook_vec_thunks[slot("tint")](LUA_HOOK_UNPACK(vectors));
    assert(rotated.v[0]==1 && rotated.v[1]==2 && rotated.v[2]==7 && rotated.v[3]==8);
    assert(tinted.v[0]==1 && tinted.v[1]==2 && tinted.v[2]==5 && tinted.v[3]==1);
    set_motion.methodPointer=(void*)identity_motion;
    update_pair.methodPointer=(void*)identity_pair;
    run(R"lua(
        motion=hook_method("Training","TryMove","ref Vector3, out Vector3",function()
            local v=hook_get_ref(1)
            v.z=3
            hook_set_ref(1,v)
            hook_set_ref(2,{x=7,y=8,z=9})
            assert(hook_get_ref(2).x==7)
            return true
        end)
        change=hook_method("Training","Update","Training.Pair&",function()
            assert(not pcall(hook_set_ref,1,"a",1.3))
            assert(not pcall(hook_set_ref,1,"a",2147483648))
            hook_set_ref(1,"a",hook_get_ref(1,"b")+1)
            return 15
        end)
    )lua");
    vector3 velocity_arg{1,2,0};
    lua_hook_regs byref{{(uintptr_t)&velocity_arg,(uintptr_t)&point},{}};
    auto motion=g_lua_hook_word_thunks[slot("motion")];
    before=originals;
    assert(motion(LUA_HOOK_UNPACK(byref))==1 && originals==before);
    assert(velocity_arg.z==3 && point.x==7 && point.y==8 && point.z==9);
    run("set_hook_callback(motion,function() hook_set_ref(1,{4,5,6}) return true end)");
    assert(motion(LUA_HOOK_UNPACK(byref))==0 && originals==before+1 && velocity_arg.x==1);
    assert(last_message.find("out parameter 2")!=std::string::npos);
    run("set_hook_callback(motion,function() hook_set_ref(1,{4,5,6}) set_hook_callback(motion,function() return true end) return true end)");
    assert(motion(LUA_HOOK_UNPACK(byref))==0 && velocity_arg.x==1);
    int pair_arg[2]={5,8};
    words.x[0]=(uintptr_t)pair_arg;
    assert(g_lua_hook_word_thunks[slot("change")](LUA_HOOK_UNPACK(words))==15 && pair_arg[0]==9 && pair_arg[1]==8);
    run("unhook_all_methods()");
    run("speed=hook_method('Training','Speed',1,function(i) return i+2 end)");
    int id=slot("speed");
    lua_pushcfunction(l,[](lua_State* state) {
        lua_hook_regs regs{}; regs.x[0]=2;
        auto id=slot("speed");
        lua_pushinteger(state,g_lua_hook_word_thunks[id](LUA_HOOK_UNPACK(regs)));
        return 1;
    });
    lua_setglobal(l,"nested");
    lua_pushcfunction(l,[](lua_State*) { clock_value+=0.1; return 0; });
    lua_setglobal(l,"advance");
    lua_hook_regs sample{{1},{}};
    auto fn=g_lua_hook_word_thunks[id];
    run("set_hook_callback(speed,function() return nested()+1 end)");
    assert(fn(LUA_HOOK_UNPACK(sample))==4 && lua_hook_entries()[id].nested==1);
    run("set_hook_callback(speed,function() advance() return 7 end)");
    assert(fn(LUA_HOOK_UNPACK(sample))==2 && lua_hook_entries()[id].timeouts==1);
    for(int i=0;i<3;i++) {
        run("unhook_method(speed)");
        benchmark(id,2,"inactive");
        run("set_hook_callback(speed,function(i) return i+2 end)");
        benchmark(id,3,"replace");
        run("set_hook_callback(speed,function(i) return hook_original(i+1)+1 end)");
        benchmark(id,4,"wrap");
    }
    run("unhook_all_methods()");
    methods={&speed,&inspect,&vector_sum,&larger,&pair_method,&coords_method,&set_motion,&maximum};
    run("function get_time() return 1 end");
    assert(luaL_loadfile(l,argv[2])==0);
    lua_getglobal(l,"tostring");
    lua_pushliteral(l,"training");
    lua_hook_mod_api(l);
    if (lua_pcall(l,3,1,0)) {
        fprintf(stderr,"%s\n",lua_tostring(l,-1));
        std::abort();
    }
    lua_setglobal(l,"cleanup_mods");
    run(R"lua(
        alpha=luabnm.mod({id="alpha"})
        beta=luabnm.mod({id="beta"})
        gamma=luabnm.mod({id="gamma"})
        local info=hook_signature("Training","Speed","int")
        assert(not info.active and info.id==speed and info.param_count==1 and info.is_static)
        assert(not pcall(hook_signature,"Training","Move",3))
        assert(#luabnm.patches()==0)
        order=""
        second=beta:patch("Training","Speed",1,{
            priority=500,
            prefix=function(c) order=order.."b" assert(c:get(1)==4 and c.state==nil) c:set(1,6) end,
            postfix=function(c) order=order.."B" assert(c.result==7 and c.ran_original) c.result=14 end,
            finalizer=function(c) order=order.."2" assert(c.error==nil) end
        })
        first=alpha:patch("Training","Speed","System.Int32",{
            before={"beta"},
            prefix=function(c) saved=c order=order.."a" c.state=c:get(1) c:set(1,c.state+3) end,
            postfix=function(c) order=order.."A" c.result=c.result+c.state end,
            finalizer=function(c) order=order.."1" end
        })
        assert(first.hook_id==second.hook_id and #luabnm.patches()==2)
        assert(not pcall(gamma.patch,gamma,"Training","Speed",1,{before={"alpha"},after={"beta"},prefix=print}))
    )lua");
    assert(fn(LUA_HOOK_UNPACK(sample))==15);
    run(R"lua(
        assert(order=="abBA21" and not pcall(function() saved:get(1) end))
        beta:unload()
        assert(not second:cancel() and first:active())
    )lua");
    assert(fn(LUA_HOOK_UNPACK(sample))==6);
    run("assert(first:cancel() and not first:cancel() and #luabnm.patches()==0 and not has_method_hook(speed))");
    assert(fn(LUA_HOOK_UNPACK(sample))==2);
    run(R"lua(
        beta=luabnm.mod({id="beta"})
        local a=alpha:patch("Training","Speed",1,{before={"beta"},prefix=function() end})
        local b=beta:patch("Training","Speed",1,{before={"gamma"},prefix=function() end})
        local g=gamma:patch("Training","Speed",1,{priority=200,prefix=function() end})
        local list=luabnm.patches()
        assert(list[1].owner=="alpha" and list[2].owner=="beta" and list[3].owner=="gamma")
        assert(b:cancel())
        list=luabnm.patches()
        assert(list[1].owner=="gamma" and list[2].owner=="alpha","priority after removing dependency")
        assert(a:cancel() and g:cancel() and #luabnm.patches()==0)
        assert(not pcall(alpha.patch_all,alpha,{[2]={class="Training",method="Speed",selector=1,prefix=print}}))
        assert(not pcall(alpha.patch_all,alpha,{
            {class="Training",method="Speed",selector=1,postfix=function(c) c.result=99 end},
            {class="Training",method="Move",selector=3,prefix=print}
        }))
        assert(#luabnm.patches()==0 and not has_method_hook(speed))
        batch=alpha:patch_all({
            {class="Training",method="Pair",selector="Training.Pair",
              prefix=function(c) c:set(1,"a",13) end,
              postfix=function(c)
                  assert(c:get_result("a")==13 and c:get_result("b")==19)
                  c:set_result("b",21)
              end},
            {class="Training",method="Move",selector="Vector3,Vector3",
              prefix=function(c)
                  local v=c:get(2)
                  v.z=9
                  c:set(2,v)
              end,
              postfix=function(c)
                  local v=c.result
                  v.x=v.x+10
                  c.result=v
              end}
        })
        assert(#batch==2 and #luabnm.patches()==2)
        assert(hook_signature("Training","Pair",1).return_fields[2]=="b")
    )lua");
    words.x[0]=(19ULL<<32)|8;
    assert(g_lua_hook_word_thunks[slot("pair_id")](LUA_HOOK_UNPACK(words))==((21ULL<<32)|13));
    total=move(LUA_HOOK_UNPACK(vectors));
    assert(total.v[0]==15 && total.v[1]==7 && total.v[2]==12);
    run(R"lua(
        assert(alpha:unpatch_all()==2 and #luabnm.patches()==0)
        failed=0
        bad=alpha:patch("Training","Probe",6,{
            priority=2,
            prefix=function(c)
                assert(c.instance and c.argc==6)
                c:set(4,100)
                error("failed owner")
            end,
            finalizer=function(c)
                assert(c.error:find("failed owner"))
                assert(not pcall(hook_set_ref,4,50) and not pcall(c.set,c,4,50))
                failed=failed+1
            end
        })
        good=gamma:patch("Training","Probe",6,{
            prefix=function(c)
                assert(c:get(2)==nil and c:get(3).y==1 and c:get(4)==1)
                c:set(4,2)
            end,
            postfix=function(c)
                assert(c.ran_original and c.result and c:get(5).y==3)
                c:set(6,"distance",5)
                c.result=false
            end
        })
    )lua");
    before=originals;
    for(int i=0;i<4;i++) {
        distance=1;
        assert(call(LUA_HOOK_UNPACK(mixed))==0);
        assert(distance==3 && point.y==3 && hit.distance==5 && hit.collider==81);
    }
    assert(originals==before+4);
    run(R"lua(
        assert(failed==3 and not bad:active() and good:active())
        local patches=luabnm.patches()
        assert(patches[1].failures==3 and patches[1].last_error:find("failed owner"))
        assert(bad:enable() and bad:active())
        assert(bad:cancel() and good:cancel())
        intercept=alpha:patch("Training","TryMove",2,{
            replace=function(c)
                c:set(2,{2,3,4})
                return false
            end,
            postfix=function(c)
                assert(c.skipped and not c.ran_original and c.result==false)
                c.result=true
            end
        })
    )lua");
    before=originals;
    assert(motion(LUA_HOOK_UNPACK(byref))==1 && point.x==2 && point.z==4 && originals==before);
    run(R"lua(
        assert(intercept:cancel())
        incomplete=alpha:patch("Training","TryMove",2,{
            prefix=function(c) c:skip(true) end
        })
    )lua");
    assert(motion(LUA_HOOK_UNPACK(byref))==0 && originals==before+1);
    run(R"lua(
        assert(luabnm.patches()[1].last_error:find("out parameter"))
        incomplete:cancel()
        only=alpha:patch("Training","Speed",1,{
            prefix=function(c) c:skip(41) end,
            postfix=function(c) c.result=c.result+1 end
        })
    )lua");
    assert(fn(LUA_HOOK_UNPACK(sample))==42);
    main_thread=false;
    assert(fn(LUA_HOOK_UNPACK(sample))==2);
    main_thread=true;
    run(R"lua(
        assert(only:enable(false))
        assert(not only:active())
        assert(only:enable())
        local previous=only.hook_id
        set_hook_callback(previous,function() return 7 end)
        assert(not only:cancel() and has_method_hook(previous))
        assert(not pcall(alpha.patch,alpha,"Training","Speed",1,{prefix=print}))
    )lua");
    assert(fn(LUA_HOOK_UNPACK(sample))==7);
    run(R"lua(
        unhook_all_methods()
        bad=alpha:patch("Training","Speed",1,{
            prefix=function(c) c:set(1,12) hook_original() end
        })
        good=gamma:patch("Training","Speed",1,{
            postfix=function(c) c.result=c.result+1 end
        })
    )lua");
    assert(fn(LUA_HOOK_UNPACK(sample))==3);
    run(R"lua(
        assert(luabnm.patches()[1].last_error:find("automatically"))
        alpha=luabnm.mod({id="alpha"})
        assert(not bad:active() and good:active())
        bad=alpha:patch("Training","Speed",1,{postfix=function(c) c.result=3.25 end})
    )lua");
    assert(fn(LUA_HOOK_UNPACK(sample))==3);
    run(R"lua(
        assert(luabnm.patches()[2].failures==1)
        alpha:unload()
        gamma:unload()
        assert(#luabnm.patches()==0)
        alpha=luabnm.mod({id="alpha"})
        owned=alpha:patch("Training","Speed",1,{prefix=function(c) c:set(1,c:get(1)+1) end,postfix=function(c) c.result=c.result+1 end})
    )lua");
    for(int i=0;i<3;i++) benchmark(id,4,"mod:patch");
    run("cleanup_mods() assert(not owned:active() and #luabnm.patches()==0 and not has_method_hook(speed))");
    assert(fn(LUA_HOOK_UNPACK(sample))==2);
    Il2CppType nothing{"System.Void"};
    MethodInfo notify{"Notify",&nothing,(void*)notify_once,16,{}};
    MethodInfo owner{"Owner",&object,(void*)pass_owner,16,{&object}};
    methods={&notify,&owner,&speed};
    run(R"lua(
        lifecycle=luabnm.mod({id="lifecycle"})
        local info=hook_signature("Training","Notify",0)
        assert(info.active==false and info.id==nil and info.return_type=="void")
        counters=0
        notify_patch=lifecycle:patch("Training","Notify",0,{
            prefix=function(c) c:skip() end,
            postfix=function(c)
                assert(not c.ran_original and c.skipped and c.instance==nil)
                assert(not pcall(c.set_result,c,3))
                counters=counters+1
            end
        })
        notify_slot=notify_patch.hook_id
        owner_slot=lifecycle:patch("Training","Owner",1,{
            prefix=function(c)
                assert(c:get(1)~=nil)
                c:set(1,nil)
            end,
            postfix=function(c)
                assert(c:get(1)==nil and c.result==nil and c.ran_original)
                c.result=nil
                counters=counters+1
            end
        }).hook_id
    )lua");
    auto notify_fn=g_lua_hook_word_thunks[slot("notify_slot")];
    auto owner_fn=g_lua_hook_word_thunks[slot("owner_slot")];
    before=originals;
    notify_fn(LUA_HOOK_UNPACK(sample));
    assert(originals==before && owner_fn(LUA_HOOK_UNPACK(sample))==0 && originals==before+1);
    run("assert(counters==2 and notify_patch:enable(false))");
    notify_fn(LUA_HOOK_UNPACK(sample));
    assert(originals==before+2);
    main_thread=false;
    assert(owner_fn(LUA_HOOK_UNPACK(sample))==1 && originals==before+3);
    run("assert(not pcall(lifecycle.patch,lifecycle,'Training','Speed',1,{prefix=print}))");
    main_thread=true;
    run("lifecycle:unload() assert(counters==2 and #luabnm.patches()==0)");
    if (luaL_dofile(l,argv[3])) {
        fprintf(stderr,"%s\n",lua_tostring(l,-1));
        std::abort();
    }
    assert(fn(LUA_HOOK_UNPACK(sample))==7);
    run("stop_speed_demo() assert(#luabnm.patches()==0)");
    assert(fn(LUA_HOOK_UNPACK(sample))==2);
#if defined(__aarch64__)
    check_typed_calls(&v3,&real,&boolean,&output,&hit_type);
    check_typed_layouts(inspect,&pair,&v2,&v4,&quat);
#endif
    lua_close(l);
    puts("Host hook assertions passed");
}
