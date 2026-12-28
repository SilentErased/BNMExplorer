from pathlib import Path
import tempfile
import subprocess
root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp'
raw=(root/'tools/mods.lua').read_text()
assert raw in (src/'explorer/mods.hpp').read_text()
with tempfile.TemporaryDirectory() as d:
    path=Path(d)
    case=path/'test.lua'
    case.write_text('mod_source=[====['+raw+']====]\n'+(root/'tests/mods.lua').read_text())
    main=path/'test.cpp'
    main.write_text('''#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include <cstdio>
int main(int argc,char** argv){
    auto* l=luaL_newstate();
    luaL_openlibs(l);
    int status=luaL_dofile(l,argv[1]);
    if(status) fprintf(stderr,"%s",lua_tostring(l,-1));
    lua_close(l);
    return status;
}
''')
    binary=path/'test'
    subprocess.run(['g++','-std=c++20','-w','-I',src/'lua',main,*sorted((src/'lua').glob('*.c')),'-o',binary],check=True)
    subprocess.run([binary,case],check=True)
