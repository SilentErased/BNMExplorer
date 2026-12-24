"""Run production Calls reference capture and lookup against a simulated IL2CPP GC."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'BNMExplorerDEBUG/app/src/main/cpp'
s=(src/'explorer/calls.hpp').read_text()
program=r'''
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <lua.h>
#include <lauxlib.h>
struct Il2CppClass{Il2CppClass* parent;};
struct Il2CppObject{Il2CppClass* klass;};
using Il2CppGCHandle=unsigned;
struct call_entry{Il2CppClass* expected[17]{};};
constexpr int call_stack_depth=1;
static Il2CppObject* target;
static unsigned releases;
static bool alive=true;
namespace BNM{
bool CurrentIl2CppThread(){return true;}
namespace Internal{
struct Api {
 unsigned (*il2cpp_gchandle_new_weakref)(Il2CppObject*,bool)=[](Il2CppObject* o,bool){target=o;return 1u;};
 void (*il2cpp_gchandle_free)(unsigned)=[](unsigned){++releases;};
 Il2CppObject* (*il2cpp_gchandle_get_target)(unsigned)=[](unsigned){return target;};
} il2cppMethods;
}}
void free_handle(unsigned h){if(h)BNM::Internal::il2cppMethods.il2cpp_gchandle_free(h);}
static bool (*pump)()=nullptr;
bool mt_post(bool (*fn)(),bool){assert(!pump);pump=fn;return true;}
bool main_thread=true;
bool mt_on_main_thread(){return main_thread;}
bool unity_object_alive(Il2CppObject*){return alive;}
bool address_plausible(uintptr_t p){return p!=0;}
bool class_metadata_readable(Il2CppClass* p){return p!=nullptr;}
bool safe_copy_bytes(const void* s,void* d,size_t n){memcpy(d,s,n);return true;}
void push_object(lua_State* L,Il2CppObject* p){lua_pushlightuserdata(L,p);}
'''
program+=s[s.index('struct recorded_ref {'):s.index('struct call_target {')]
program+='std::mutex g_call_log_mtx;std::deque<call_record> g_call_log;\n'
program+=s[s.index('static const std::string calls_session'):s.index('static int64_t calls_now_ms')]
program+=r'''
int main(){
 lua_State* L=luaL_newstate();
 Il2CppClass parent{},child{&parent},other{};
 Il2CppObject instance{&child};
 call_entry e{};
 e.expected[3]=&parent;
 auto& r=g_call_log.emplace_back(); r.seq=42;
 main_thread=false;
 calls_remember(r,&e,3,(uintptr_t)&instance);
 assert(r.references.empty());
 main_thread=true;
 calls_remember(r,&e,17,(uintptr_t)&instance);
 assert(r.references.empty());
 calls_remember(r,&e,3,(uintptr_t)&instance);
 auto test=[&](const char* session,int slot,bool ok){
    lua_pushcfunction(L,l_recorded_object);
    lua_pushstring(L,session);lua_pushinteger(L,42);lua_pushinteger(L,slot);
    int status=lua_pcall(L,3,1,0);
    assert((status==0)==ok);
    if(ok)assert(lua_touserdata(L,-1)==&instance);
    lua_pop(L,1);
 };
 auto session=calls_session.c_str();
 test(session,3,true);test("previous",3,false);test(session,0,false);
 alive=false;test(session,3,false);alive=true;
 instance.klass=&other;test(session,3,false);
 instance.klass=&child;target=nullptr;test(session,3,false);
 g_call_log.clear();assert(releases==1);test(session,3,false);
 main_thread=false;
 for(unsigned i=1;i<=257;i++){recorded_ref ref;ref.handle=i;}
 assert(pump && releases==1);
 assert(!pump() && releases==1);
 main_thread=true;
 assert(!pump() && releases==129);
 assert(!pump() && releases==257);
 assert(pump() && releases==258);
 lua_close(L);
}
'''
with tempfile.TemporaryDirectory() as work:
 p=Path(work)/'check.cpp'
 p.write_text(program)
 subprocess.run(['g++','-w','-std=c++20','-I'+str(src/'lua'),p,*list((src/'lua').glob('*.c')),'-o',p.with_suffix('')],check=True)
 subprocess.run([p.with_suffix('')],check=True)
 print('PASS Calls reference lifetime')
