from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1] / 'BNMExplorerDEBUG/app/src/main/cpp'
source = (root / 'explorer/calls.hpp').read_text()
def section(start, end):
    return source[source.index(start):source.index(end, source.index(start))]

program = r'''
#include <algorithm>
#include "calls_capture.hpp"
#include <atomic>
#include <cassert>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <sys/syscall.h>
#include <unistd.h>
namespace calls_diagnostics { std::atomic<uint64_t> lost[6]{}; }
struct DobbyRegisterContext{uint64_t lr=0;};
struct MethodInfo{};
struct Il2CppClass{};
enum class value_kind{};
namespace nlohmann {struct json {static json array(){return {};}};}
struct recorded_ref{};
'''
program += section('struct call_entry {','struct recorded_ref {')
program += section('struct call_record {','static const std::string calls_session')
program += section('static std::atomic<uint64_t> call_busy','static void calls_on_enter')
program += r'''
static std::atomic<int64_t> clock_ms{0};
static int64_t calls_now_ms(){return clock_ms.load();}
static void calls_on_enter(void*, DobbyRegisterContext*) noexcept;
static int scenario=0;
static std::string calls_format_args(call_entry* e,DobbyRegisterContext* ctx,call_record&){
    if(scenario==1)calls_on_enter(e->address,ctx);
    if(scenario==2)++e->generation;
    if(scenario==3)throw 1;
    return "1, true";
}
'''
program += section('static void calls_on_enter','static std::string calls_short_type')
program += section('static void calls_unhook_entry(call_entry* e) {','static void calls_reply')
program += r'''
static bool reuse(call_entry* target,MethodInfo* mi,int& out_id){
    auto* addr=target->address;
    const auto& cls_full=target->cls;
    const auto& method_name=target->name;
    bool native_control=false;
    int64_t ignore_until=0;
    auto refuse=[](int,const std::string&){return false;};
'''
program += section('    {\n        std::unique_lock lk(g_call_mtx);\n        if (calls_full_locked())','    uint32_t words[4]{};')
program += r'''
    return false;
}
int main(){
    calls_capacity=0;
    calls_total_limit=0;
    g_call_rate_limit=0;
    g_call_max_log=128;
    call_target target{1,"fixture",{}};
    for(int id=0;id<1774;++id){
        auto entry=std::make_unique<call_entry>();
        entry->id=id;
        entry->address=entry.get();
        entry->ignore_until=22000;
        g_call_by_addr.emplace(entry.get(),entry.get());
        g_call_entries.push_back(std::move(entry));
        target.entries.push_back(id);
        ++calls_active;
    }
    g_call_targets.push_back(std::move(target));
    assert(!calls_full());
    DobbyRegisterContext ctx;
    auto first=g_call_entries[0].get();
    auto second=g_call_entries[1].get();
    calls_on_enter(nullptr,&ctx);
    calls_on_enter(first,nullptr);
    clock_ms=21999;
    calls_on_enter(first,&ctx);
    clock_ms=22000;
    calls_on_enter(first,&ctx);
    assert(first->ignored && !g_call_seq);
    scenario=1;
    calls_on_enter(second,&ctx);
    assert(call_reentered==1 && g_call_seq==1);
    scenario=2;
    calls_on_enter(second,&ctx);
    assert(g_call_seq==1);
    scenario=3;
    for(int i=0;i<3;i++)calls_on_enter(second,&ctx);
    assert(second->ignored && g_call_callback_errors==3);
    scenario=0;
    g_call_paused=true;
    calls_on_enter(g_call_entries[2].get(),&ctx);
    assert(g_call_seq==1);
    g_call_paused=false;
    std::vector<std::thread> threads;
    std::atomic<int> ready{0};
    for(int t=0;t<8;t++)threads.emplace_back([&,t]{
        DobbyRegisterContext local;
        for(int i=0;i<50000;i++){
            calls_on_enter(g_call_entries[2+(i+t)%1772].get(),&local);
            if(i==10000)++ready;
        }
    });
    while(ready!=8)std::this_thread::yield();
    assert(calls_unwatch(0)==1774);
    for(auto& thread:threads)thread.join();
    assert(calls_active==0 && calls_unwatch(0)==0);
    auto seq=g_call_seq;
    calls_on_enter(second,&ctx);
    assert(seq==g_call_seq && seq>128 && g_call_log.size()==128);
    auto expected=seq-127;
    for(const auto& row:g_call_log)assert(row.seq==expected++);
    MethodInfo mi,other;
    first->method=&mi;
    first->name="Example";
    first->cls="Demo";
    const auto before=g_call_entries.size();
    for(int i=1;i<=100;i++){
        int id=-1;
        assert(reuse(first,&mi,id)&&id==0&&calls_active==1);
        assert(!reuse(first,&other,id)&&first->aliases.size()==1);
        g_call_targets.push_back({i,"Demo",{id}});
        first->stride=0;
        calls_on_enter(first,&ctx);
        assert(first->count==1 && first->filtered==1 && first->recorded==0);
        first->stride=2;
        calls_on_enter(first,&ctx);
        calls_on_enter(first,&ctx);
        assert(first->filtered==2 && first->recorded==1);
        first->stride=1;
        g_call_rate_limit=1;
        calls_on_enter(first,&ctx);
        calls_on_enter(first,&ctx);
        assert(first->dropped==1 && first->recorded==2);
        g_call_rate_limit=0;
        calls_total_limit=1;
        calls_next_us=clock_ms.load()*1000+100;
        calls_on_enter(first,&ctx);
        assert(first->dropped==2);
        calls_total_limit=0;
        assert(calls_unwatch(i)==1 && calls_active==0);
        assert(g_call_entries.size()==before && g_call_by_addr.size()==before);
    }
    assert(calls_diagnostics::lost[0]==100 && calls_diagnostics::lost[1]==100);
    assert(calls_diagnostics::lost[4]>=200 && calls_diagnostics::lost[5]>=3);

}
'''
with tempfile.TemporaryDirectory() as work:
    src = Path(work) / 'stress.cpp'
    src.write_text(program)
    subprocess.run(['g++','-std=c++20','-O1','-pthread','-I',root/'explorer','-fsanitize=undefined','-fno-sanitize-recover=all',root/'explorer/calls_capture.cpp',src,'-o',src.with_suffix('')],check=True)
    subprocess.run([src.with_suffix('')],check=True,timeout=60)
