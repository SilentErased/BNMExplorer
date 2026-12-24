from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1] / 'BNMExplorerDEBUG/app/src/main/cpp'
source = (root / 'explorer/calls.hpp').read_text()
def section(start, end):
    return source[source.index(start):source.index(end, source.index(start))]

program = r'''
#include <algorithm>
#include <atomic>
#include <cassert>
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
}
'''
with tempfile.TemporaryDirectory() as work:
    src = Path(work) / 'stress.cpp'
    src.write_text(program)
    subprocess.run(['g++','-std=c++20','-O1','-pthread','-fsanitize=undefined','-fno-sanitize-recover=all',src,'-o',src.with_suffix('')],check=True)
    subprocess.run([src.with_suffix('')],check=True,timeout=60)
