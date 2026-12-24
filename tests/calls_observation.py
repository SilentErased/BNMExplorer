from pathlib import Path
import tempfile
import subprocess

src=Path(__file__).resolve().parents[1]/'BNMExplorerDEBUG/app/src/main/cpp'
source=(src/'explorer/calls.hpp').read_text()
program=r'''
#include <cassert>
#include <atomic>
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "json.hpp"
struct call_entry {
    std::atomic<bool> dead{false}, ignored{false};
    std::atomic<uint64_t> count{0}, recorded{0}, muted{0}, dropped{0};
};
struct call_record {uint64_t seq;};
static std::vector<std::unique_ptr<call_entry>> g_call_entries;
static std::unordered_map<void*,call_entry*> g_call_by_addr;
static uint64_t g_call_seq=0,g_call_clear_generation=0,g_call_cleared_through=0;
static std::deque<call_record> g_call_log;
static std::string calls_session="fixture";
'''
program+=source[source.index('static nlohmann::json calls_capture_counts()'):source.index('static void register_calls_routes(')]
program+=r'''
int main(){
    auto counts=calls_capture_counts();
    assert(counts.at("hooked")==0);
    for(int i=1;i<=3;++i){
        auto entry=std::make_unique<call_entry>();
        entry->count=11*i;entry->recorded=3*i;entry->muted=2*i;entry->dropped=6*i;
        entry->dead=i==3;entry->ignored=i==2;
        g_call_by_addr[entry.get()]=entry.get();
        g_call_entries.push_back(std::move(entry));
    }
    counts=calls_capture_counts();
    assert(counts.at("hooked")==2&&counts.at("ignored")==1&&counts.at("occupied")==3);
    assert(counts.at("hits")==33&&counts.at("recorded")==9&&counts.at("muted")==6&&counts.at("dropped")==18);
    g_call_seq=13;
    g_call_log={{8},{11},{13}};
    auto meta=calls_log_metadata(calls_log_capture());
    assert(meta.at("oldest")==8&&meta.at("retained")==3&&meta.at("latest")==13);
    assert(meta.at("session")=="fixture"&&meta.at("generation")==0&&meta.at("cleared_through")==0);
    g_call_log.clear();
    g_call_clear_generation++;
    g_call_cleared_through=g_call_seq;
    meta=calls_log_metadata(calls_log_capture());
    assert(meta.at("retained")==0&&meta.at("oldest")==0&&meta.at("latest")==13);
    assert(meta.at("generation")==1&&meta.at("cleared_through")==13);
    g_call_log={{17},{19}};g_call_seq=19;
    assert(calls_log_metadata(calls_log_capture()).at("cleared_through")==13&&calls_log_metadata(calls_log_capture()).at("latest")==19);
}
'''
status_route=source[source.index('svr.Get("/api/calls/status"'):source.index('svr.Get("/api/calls/log"')]
log_route=source[source.index('svr.Get("/api/calls/log"'):source.index('svr.Post("/api/calls/watch_method"')]
clear_route=source[source.index('svr.Post("/api/calls/clear"'):source.index('svr.Post("/api/calls/config"')]
assert 'j = calls_capture_counts();' in status_route
assert 'j.update(calls_log_metadata(snapshot));' in status_route and 'j["seq"] = snapshot.latest;' in status_route
assert 'auto j = calls_log_metadata(snapshot);' in log_route and 'snapshot = calls_log_capture();' in log_route
assert 'g_call_log.clear();' in clear_route and '++g_call_clear_generation;' in clear_route
assert 'g_call_cleared_through = g_call_seq;' in clear_route and 'auto j = calls_log_metadata(snapshot);' in clear_route
with tempfile.TemporaryDirectory() as work:
    p=Path(work)/'fixture.cpp'
    p.write_text(program)
    subprocess.run(['g++','-std=c++20','-I'+str(src/'Include'),str(p),'-o',str(p.with_suffix(''))],check=True)
    subprocess.run([str(p.with_suffix(''))],check=True)
print('Calls native observation fixture passed: live counts, occupied slots, retained boundaries and clear generation.')
