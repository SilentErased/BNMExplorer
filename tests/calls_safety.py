from pathlib import Path
import tempfile
import subprocess

root = Path(__file__).resolve().parents[1] / 'BNMExplorerDEBUG/app/src/main/cpp/explorer'
calls = (root / 'calls.hpp').read_text()
hooks = (root / 'lua_hooks.hpp').read_text()
program = r'''
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>
#include <string>
enum class value_kind { unsupported = 4 };
struct MethodInfo {};
constexpr int LUA_NOREF=-2;
'''
program += (root / 'variant_callbacks.hpp').read_text().replace('#pragma once','')
program += hooks[hooks.index('using namespace explorer_callbacks;'):hooks.index('static std::mutex g_lua_hook_install_mutex')]
program += calls[calls.index('static bool calls_safe_prologue'):calls.index('static bool calls_safe_entry')]
program += r'''
int main(){
    std::array<lua_hook_entry*,16> seen{};
    std::vector<std::thread> threads;
    for(int i=0;i<16;++i) threads.emplace_back([&,i]{seen[i]=lua_hook_entries().data();});
    for(auto& thread:threads)thread.join();
    for(auto p:seen)assert(p==seen.front());
    assert(lua_hook_entries().size()==256);
    for(auto& e:lua_hook_entries()){
        assert(!e.active && !e.installed && !e.installing && !e.original && !e.method_info);
        assert(e.callback_ref==LUA_NOREF && e.return_kind==value_kind::unsupported);
        for(auto& param:e.params)assert(param.kind==value_kind::unsupported);
    }
    uint32_t words[]={0xa9bf7bfd,0x910003fd,0xaa0103f3,0xaa0003f4};
    assert(calls_safe_prologue(words));
    words[0]=0xd10083ff;
    assert(calls_safe_prologue(words));
    for(unsigned i=0;i<4;i++){
        auto prev=words[i];
        for(uint32_t bad:{0x7cu,0u,0xd65f03c0u,0xd61f0200u,0x14000001u,0x94000001u,
                          0x54000041u,0x34000000u,0x36000000u,0x10000000u,0x90000000u,0x58000000u}){
            words[i]=bad;
            assert(!calls_safe_prologue(words));
        }
        words[i]=prev;
    }
}
'''
with tempfile.TemporaryDirectory() as work:
    src = Path(work) / 'calls.cpp'
    src.write_text(program)
    subprocess.run(['g++','-std=c++20','-pthread','-Wall','-Werror',src,'-o',src.with_suffix('')],check=True)
    subprocess.run([src.with_suffix('')],check=True)
