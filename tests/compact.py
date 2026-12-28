from pathlib import Path
import tempfile,subprocess,sys
root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp/explorer'
with tempfile.TemporaryDirectory() as work:
    base=Path(work)
    subprocess.run([sys.executable,'-B',root/'tools/pack_html.py',src/'explorer_html.cpp',base/'packed_page.inc'],check=True)
    subprocess.run(['g++','-std=c++20','-Dget_explorer_html=original','-c',src/'explorer_html.cpp','-o',base/'original.o'],check=True)
    test=base/'compact.cpp'
    test.write_text(r'''
#include "variant_callbacks.hpp"
#include "explorer_html.hpp"
#include <cassert>
#include <cstring>

std::string original(int);
using namespace explorer_callbacks;
static lua_hook_regs expected{{1,2,3,4,5,6,7,8},{1.25,2.25,3.25,4.25,5.25,6.25,7.25,8.25}};
static uint64_t word(int slot,const lua_hook_regs& regs,uintptr_t caller){
    assert(caller && !memcmp(&expected,&regs,sizeof(regs)));
    return slot+1;
}
static float single(int slot,const lua_hook_regs& regs,uintptr_t caller){
    return word(slot,regs,caller)+0.5f;
}
static double real(int slot,const lua_hook_regs& regs,uintptr_t caller){
    return word(slot,regs,caller)+0.125;
}
static lua_hook_vec_ret vector(int slot,const lua_hook_regs& regs,uintptr_t caller){
    return {{single(slot,regs,caller),2,3,4}};
}
static uint64_t freeze(int slot,void* caller,const uint64_t* regs) noexcept {
    assert(caller && !memcmp(expected.x,regs,sizeof(expected.x)));
    return slot+1;
}
int main(){
    for(int count:{-1,0,1,1234567}) assert(original(count)==get_explorer_html(count));
    static constexpr callback_set table{word,single,real,vector,freeze};
    static constexpr callback_set other{word,single,real,vector,freeze};
    assert(!g_lua_hook_word_thunks[0](LUA_HOOK_UNPACK(expected)));
    assert(select_callbacks(table) && select_callbacks(table) && !select_callbacks(other));
    for(int i=0;i<256;i++)assert(g_lua_hook_word_thunks[i](LUA_HOOK_UNPACK(expected))==i+1);
    for(int i=0;i<48;i++){
        assert(g_lua_hook_float_thunks[i](LUA_HOOK_UNPACK(expected))==i+1.5);
        assert(g_lua_hook_double_thunks[i](LUA_HOOK_UNPACK(expected))==i+1.125);
        auto result=g_lua_hook_vec_thunks[i](LUA_HOOK_UNPACK(expected));
        assert(result.v[0]==i+1.5 && result.v[1]==2 && result.v[2]==3 && result.v[3]==4);
        assert(g_fz_fns[i](1,2,3,4,5,6,7,8)==i+1);
    }
}
''')
    subprocess.run(['g++','-std=c++20','-O1','-fno-rtti','-I',src,'-I',base,test,src/'compact_html.cpp',src/'variant_callbacks.cpp',base/'original.o','-lz','-o',base/'test'],check=True)
    subprocess.run([base/'test'],check=True)
print('All 448 callback slots and four page variants passed')
