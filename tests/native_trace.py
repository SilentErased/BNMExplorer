from pathlib import Path
import tempfile
import subprocess

src=Path(__file__).resolve().parents[1]/'BNMExplorerDEBUG/app/src/main/cpp/explorer'
with tempfile.TemporaryDirectory() as work:
    base=Path(work)
    code=base/'fixture.cpp'
    code.write_text(r'''
#include "json.hpp"
#include "arm64_decode.hpp"
#include <charconv>
#include <atomic>
#include <chrono>
#include <thread>
#include <condition_variable>
#include <mutex>
#include <cassert>
#include <cstring>
#include <sys/syscall.h>
#include <unistd.h>
struct DobbyRegisterContext {
    uintptr_t dmmpy_0{},sp{},dmmpy_1{};
    struct {uintptr_t x[29]{};} general;
    uintptr_t fp{},lr{};
    struct {uintptr_t q[64]{};} floating;
};
enum class value_kind { unknown, boolean, uint64, object };
struct call_entry {
    void* address;
    bool is_static;
    int param_count;
    value_kind kinds[16]{};
};
uintptr_t symbol_strip(uintptr_t p){return p;}
bool calls_safe_read(uintptr_t p,void* dest,size_t size){
    if(!p)return false;
    memcpy(dest,reinterpret_cast<void*>(p),size);
    return true;
}
int64_t calls_now_ms(){
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
namespace native_guard {
thread_local bool server_thread=false;
std::atomic<bool> unity_paused{false};
}
static bool main_thread=false;
bool mt_on_main_thread(){return main_thread;}
#define __aarch64__ 1
#include "native_trace.hpp"
using namespace arm64_decode;
std::mutex calls_control;
std::atomic<int> calls_stop_epoch{0};
struct stub_symbol {
    uintptr_t address = 4096;
    int method = 1;
} symbol;
stub_symbol* symbols_find(uintptr_t){ return &symbol; }
std::string symbols_describe(uintptr_t){ return "Test::Hit"; }
std::string symbol_class_name(int){ return "Test"; }
int bnm_method_class(int){ return 1; }
bool method_metadata_readable(int){ return true; }
bool calls_hook_method(int,std::string,int& id,int,std::string*,bool native_control){ assert(native_control); id=3; return true; }
int calls_new_target(std::string){ return 5; }
void calls_target_add(int target,int id){ assert(target==5 && id==3); }
void calls_unwatch(int target){ assert(target==5); native_debug.pc=0; }
bool mt_call_string(std::function<std::string()> fn,std::string& result,int){ result=fn(); return true; }
nlohmann::json native_query(std::string address,std::string,int){ return {{"address",address}}; }
#include "native_controls.hpp"
int main(){
    alignas(16) uintptr_t stack[16]{};
    stack[0]=42;
    stack[9]=1234;
    DobbyRegisterContext ctx{};
    ctx.general.x[1]=7;
    ctx.sp=uintptr_t(stack);
    ctx.fp=uintptr_t(stack+8);
    ctx.lr=5678;
    ctx.floating.q[63]=123;
    call_entry entry{reinterpret_cast<void*>(4096),false,10};
    for(auto& kind:entry.kinds)kind=value_kind::uint64;
    entry.kinds[8]=value_kind::object;
    assert(native_control("hook","0x1004","").contains("error"));
    assert(native_control("hook","0x1000","x29==1").contains("error"));
    assert(native_control("hook","0x1000","x1==0x6")["ok"]==true);
    native_hit(&entry,&ctx);
    assert(!native_debug.sample.serial);
    assert(native_control("hook","0x1000","x1==7")["ok"]==true);
    native_hit(&entry,&ctx);
    auto hit=native_debug.sample;
    assert(hit.serial==1 && hit.depth==2 && hit.frames[1]==1234);
    assert(hit.regs[1]==7 && hit.vectors[63]==123 && hit.stack[0]==42 && hit.slots==1);
    assert(hit.editable==0x1fe);
    assert(native_control("pause","0x1000","")["ok"]==true);
    std::thread worker([&]{native_hit(&entry,&ctx);});
    bool edited=false;
    for(int n=0;n<1000 && !edited;++n){
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        auto snapshot=native_state();
        if(snapshot["paused"]!=true)continue;
        assert(snapshot["serial"]==2 && snapshot["registers"]["sp+0"]=="0x2A");
        assert(native_control("set","1","1=10").contains("error"));
        assert(native_control("set","2","0=42").contains("error"));
        assert(native_control("set","2","17=42").contains("error"));
        assert(native_control("set","2","1=0x10000000000000000").contains("error"));
        assert(native_control("set","2","1=9")["ok"]==true);
        assert(native_control("set","2","8=0x58")["ok"]==true);
        assert(native_control("resume","2","")["ok"]==true);
        edited=true;
    }
    worker.join();
    assert(edited && ctx.general.x[1]==9 && stack[0]==88 && !native_debug.paused && !native_debug.armed);
    native_debug.armed=true;
    native_debug.condition=-1;
    native_guard::server_thread=true;
    native_hit(&entry,&ctx);
    assert(native_debug.armed && native_debug.sample.serial==2);
    native_guard::server_thread=false;
    main_thread=true;
    native_hit(&entry,&ctx);
    assert(!native_debug.paused && native_debug.main_refused && !native_guard::unity_paused);
    native_debug.armed=true;
    native_debug.allow_main=true;
    auto start=calls_now_ms();
    native_hit(&entry,&ctx);
    assert(!native_guard::unity_paused && calls_now_ms()-start>=2900 && !native_debug.paused && !native_debug.armed);
    assert(native_control("resume","3","").contains("error"));
    assert(native_control("stop","","")["ok"]==true && native_debug.pc==0);
}
''')
    subprocess.run(['g++','-std=c++20','-pthread','-I',src,'-I',src.parent/'Include',code,'-o',base/'fixture'],check=True)
    subprocess.run([base/'fixture'],check=True,timeout=10)
    print('Synthetic trace, frame walk, condition, argument edits, resume and timeout passed')
