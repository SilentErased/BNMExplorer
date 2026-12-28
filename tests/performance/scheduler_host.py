from pathlib import Path
import tempfile
import subprocess

root = Path(__file__).resolve().parents[2]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/lua_runtime.hpp'
code = src.read_text()
task = code[code.index('struct lua_task {'):code.index('struct lua_task_snapshot')]
find = code[code.index('static lua_task* rt_find_task'):code.index('static std::vector<lua_task_snapshot> rt_list_tasks')]
pump = code[code.index('static lua_task* rt_due_task'):code.index('static void rt_pump_from_main();')]
fixture = r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <exception>
struct lua_State {};
''' + task + r'''
struct {
    std::vector<lua_task> tasks;
    lua_State* state;
    double deadline;
} g_rt;
''' + find + r'''
static double now=1;
static bool ready=false;
static int current=0;
static std::vector<int> seen,released;
constexpr double callback_timeout_seconds=1;
constexpr int LUA_REGISTRYINDEX=1;
static double rt_now() { return now; }
static bool rt_should_wait_main() { return false; }
static bool rt_frame_count_ready() { return ready; }
static void rt_push_error_handler(lua_State*) {}
static void rt_report_error(lua_State*,const char*) {}
static void rt_append_output(std::string) {}
static int lua_gettop(lua_State*) { return 0; }
static void lua_settop(lua_State*,int) {}
static void lua_rawgeti(lua_State*,int,int ref) { current=ref; }
static void luaL_unref(lua_State*,int,int ref) { released.push_back(ref); }
static int rt_pcall(lua_State*,int,int,int) {
    seen.push_back(current);
    if (current==1) {
        g_rt.tasks.reserve(256);
        g_rt.tasks.push_back({6,6,0,0,false,false});
        rt_find_task(2)->dead=true;
        rt_find_task(3)->paused=true;
    }
    return current==4;
}
''' + pump + r'''
int main() {
    lua_State state;
    g_rt.state=&state;
    for (int i=1;i<=5;i++) g_rt.tasks.push_back({i,i,0,0,i==4,false,i==5});
    rt_pump_locked();
    assert((seen==std::vector<int>{1,4}));
    assert((released==std::vector<int>{1,2,4}));
    assert(g_rt.tasks.size()==3 && rt_find_task(3)->paused);
    rt_find_task(3)->paused=false;
    ready=true;
    now=2;
    rt_pump_locked();
    assert((seen==std::vector<int>{1,4,3,5,6}));
    assert(g_rt.tasks.empty() && released.size()==6);
    for (int i=7;i<135;i++) g_rt.tasks.push_back({i,i,0,1,true,false});
    rt_pump_locked();
    rt_pump_locked();
    assert(seen.size()==133);
    now=3;
    rt_pump_locked();
    assert(seen.size()==261);
}
'''
with tempfile.TemporaryDirectory() as folder:
    file = Path(folder) / 'fixture.cpp'
    file.write_text(fixture)
    exe = file.with_suffix('')
    subprocess.run(['g++','-std=c++20','-O2',file,'-o',exe],check=True)
    subprocess.run([exe],check=True)
