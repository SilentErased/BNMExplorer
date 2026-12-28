from pathlib import Path
import tempfile
import subprocess

root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp'
calls=(src/'explorer/calls.hpp').read_text()

def route(name):
    start=calls.index('    svr.Get("/api/calls/'+name+'"')
    end=calls.index('\n    });',start)
    return calls[start:end+8]

program=r'''
#include "json.hpp"
#include "calls_capture.hpp"
#include "calls_diagnostics.hpp"
#include "arm64_decode.hpp"
#include "native_guard.hpp"
#include <shared_mutex>
#include <cassert>
#include <thread>
#include <unordered_map>
#include <memory>
#include <vector>
#include <string>
#include <deque>
using namespace arm64_decode;
using json=nlohmann::json;
struct MethodInfo{};
struct Il2CppClass{};
enum class value_kind{};
namespace httplib {
struct Request {
    std::string get_param_value(std::string key) const {
        return key=="export"?"1":"";
    }
};
struct Response {json data;};
}
struct server {
    json data;
    template<class Route> void Get(const char*,Route handler){
        httplib::Response response;
        handler({},response);
        data=response.data;
    }
};
static void calls_reply(httplib::Response& response,const json& data){response.data=data;}
uintptr_t symbol_strip(uintptr_t value){ return value; }
'''
program+=calls[calls.index('struct call_entry {'):calls.index('static const int call_stack_depth')]
program+=r'''
struct call_record {uint64_t seq;};
static std::vector<std::unique_ptr<call_entry>> g_call_entries;
static std::shared_mutex g_call_mtx;
static std::mutex g_call_log_mtx;
static uint64_t g_call_clear_generation=4,g_call_cleared_through=0,g_call_seq=30;
static std::string calls_session="run";
static std::deque<call_record> g_call_log{{29},{30}};
'''
program+=calls[calls.index('struct calls_log_snapshot {'):calls.index('static void register_calls_routes(')]
program+=r'''
int main(){
    server svr;
    auto e=std::make_unique<call_entry>();
    e->name="Slow";
    e->cls="Demo";
    e->id=0;
    e->observation_only=true;
    e->count=50;
    e->recorded=5;
    e->dropped=40;
    e->muted=5;
    e->capture.last_seq=8;
    e->capture.global_drops=12;
    e->capture.method_drops=28;
    e->capture.ignored=3;
    e->capture.paused=2;
    e->capture.last_thread=102;
    g_call_entries.push_back(std::move(e));
'''
program+=route('methods')
program+=r'''
    assert(svr.data.at("oldest")==29 && svr.data.at("generation")==4);
    auto method=svr.data.at("methods").at(0);
    assert(method["observation_only"]==true);
    assert(method["last_seq"]==8 && method["n"]==50 && method["global_limit"]==12);
    assert(method["method_limit"]==28 && method["last_thread"]==102);
    assert(method["paused_hits"]==2 && method["ignored_hits"]==3);
    for(int i=0;i<4200;i++)calls_diagnostics::reject(1,"Demo::Sample","Frame");
'''
program+=route('reasons')
program+=r'''
    assert(svr.data.at("matches")==4200 && svr.data.at("rows").size()==4096);
    assert(!native_guard::server_thread);
    assert(!native_guard::reject_request("/api/calls/log",""));
    assert(native_guard::server_thread);
    native_guard::unity_paused=true;
    assert(native_guard::reject_request("/api/calls/log",""));
    assert(native_guard::reject_request("/api/native/debug","pause"));
    assert(!native_guard::reject_request("/api/native/debug","state"));
    assert(!native_guard::reject_request("/api/native/debug","resume"));
    assert(!native_guard::reject_request("/api/native/debug","stop"));
    std::thread worker([]{assert(!native_guard::server_thread);});
    worker.join();
}
'''
with tempfile.TemporaryDirectory() as work:
    base=Path(work)
    code=base/'fixture.cpp'
    code.write_text(program)
    subprocess.run(['g++','-std=c++20','-pthread','-I',src/'explorer','-I',src/'Include','-I',src/'lua','-ffunction-sections','-Wl,--gc-sections',src/'explorer/native_guard.cpp',code,'-o',base/'fixture'],check=True)
    subprocess.run([base/'fixture'],check=True)
    print('Method counters, bounded refusal export and pause routing passed')
