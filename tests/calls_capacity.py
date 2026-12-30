from pathlib import Path
import subprocess
import tempfile

cpp = Path(__file__).resolve().parents[1] / 'BNMExplorerDEBUG/app/src/main/cpp'
source = (cpp/'explorer/calls.hpp').read_text()
limits = source[source.index('static std::atomic<size_t> calls_capacity'):source.index('static bool calls_full()')]
start = source.index('    svr.Post("/api/calls/scene"')
route = source[start:source.index('\n    });', start)+8]
auto_ignore = source[source.index('static bool calls_auto_ignore'):source.index('#include "native_trace.hpp"')]
program = r'''
#include "json.hpp"
#include <atomic>
#include <cassert>
#include <mutex>
#include <string>
namespace httplib {
struct Request {std::string body;};
struct Response {int status=0;};
}
struct call_entry {
    std::atomic<int64_t> ignore_until{0};
    std::atomic<bool> ignored{false};
};
''' + auto_ignore + limits + r'''
std::mutex calls_control;
struct {std::atomic<bool> on{false};} g_scene_watch;
void calls_stop_scene_watch(){g_scene_watch.on=false;}
int duration = 0;
bool mute=false;
void calls_start_scene_watch(bool,const std::string&,int seconds,bool active){mute=active;duration=seconds;g_scene_watch.on=true;}
void calls_reply(httplib::Response& response,const nlohmann::json&,int status=200){response.status=status;}
struct server {
    template<typename Route> void Post(const char*,Route handle){
        httplib::Response response;
        handle({"{}"},response);
        assert(calls_capacity==64 && duration==0);
        handle({nlohmann::json{{"ignore_seconds",10}}.dump()},response);
        assert(duration==10&&mute);
        handle({nlohmann::json{{"ignore_seconds",10},{"mute_active",false}}.dump()},response);
        assert(duration==10&&!mute);
        handle({nlohmann::json{{"ignore_seconds",10},{"mute_active",true}}.dump()},response);
        assert(duration==10&&mute);
        handle({nlohmann::json{{"mute_active",1}}.dump()},response);
        assert(response.status==400&&duration==10&&mute);
        for(int seconds:{-1,86401}){
            handle({nlohmann::json{{"ignore_seconds",seconds}}.dump()},response);
            assert(response.status==400&&duration==10);
        }
        for(size_t limit:{1,64,65,1774,0}){
            handle({nlohmann::json{{"capacity",limit}}.dump()},response);
            assert(response.status==200&&calls_capacity==limit);
            calls_active=limit?limit-1:100000;
            assert(!calls_full_locked());
            ++calls_active;
            assert(calls_full_locked()==bool(limit));
        }
        for(const auto& bad:{"-1","1.5","false","null","9007199254740992"}){
            handle({std::string("{\"capacity\":")+bad+"}"},response);
            assert(response.status==400&&calls_capacity==0);
        }
    }
};
int main(){
    call_entry early, late;
    early.ignore_until=-1;
    assert(calls_auto_ignore(early,100)&&!early.ignored);
    early.ignore_until=late.ignore_until=10000;
    assert(calls_auto_ignore(early,9999)&&early.ignored);
    assert(!calls_auto_ignore(late,10000)&&!late.ignored);
    assert(!calls_auto_ignore(early,12000)&&early.ignored);
    early.ignore_until=0;
    early.ignored=false;
    assert(!calls_auto_ignore(early,100)&&!early.ignored);
    server svr;
''' + route + '\n}'
with tempfile.TemporaryDirectory() as folder:
    test = Path(folder)/'limit.cpp'
    test.write_text(program)
    binary = test.with_suffix('')
    subprocess.run(['g++','-std=c++20','-I',cpp/'Include',test,'-o',binary],check=True)
    subprocess.run([binary],check=True)
