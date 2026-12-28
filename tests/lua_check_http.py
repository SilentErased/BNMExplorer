import json
import subprocess
import tempfile
import urllib.request
import urllib.error
from pathlib import Path

root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp'
native=(src/'native-lib.cpp').read_text()
escape=native[native.index('    static std::string js_esc(const char*'):native.index('return js_esc(s.c_str()); }')+len('return js_esc(s.c_str()); }')]
route=native[native.index('        svr.Post("/api/lua/check"'):native.index('        svr.Post("/api/lua/stop"')]
with tempfile.TemporaryDirectory() as work:
    path=Path(work)
    code=path/'test.cpp'
    code.write_text('''
#include "httplib.h"
#include "native_guard.hpp"
#include "json.hpp"
#include "lua.h"
#include "lauxlib.h"
#include <iostream>
'''+escape+'''
int main(){
    httplib::Server svr;
'''+route+'''
    int port=svr.bind_to_any_port("127.0.0.1");
    std::cout<<port<<std::endl;
    svr.listen_after_bind();
}
''')
    subprocess.run(['g++','-std=c++20','-pthread','-Wno-register','-I',src/'Include','-I',src/'lua','-I',src/'explorer',src/'explorer/native_guard.cpp',code,*sorted((src/'lua').glob('*.c')),'-o',path/'test'],check=True)
    server=subprocess.Popen([path/'test'],stdout=subprocess.PIPE,text=True)
    try:
        port=int(server.stdout.readline())
        def check(data):
            try:
                reply=urllib.request.urlopen('http://127.0.0.1:'+str(port)+'/api/lua/check',json.dumps(data).encode(),timeout=3)
            except urllib.error.HTTPError as error:
                reply=error
            return reply.status,json.load(reply)['error']
        assert check({'code':'while true do end'})==(200,'')
        assert check({'code':'local x=1\nlocal = 2'})[1].startswith('code:2:')
        assert check({'code':'\x1bLua'})==(200,'code:1: bytecode is not allowed')
        assert check({'code':3})[0]==400
        assert check({'code':'local name="東京"'})==(200,'')
        print('Lua compile-only HTTP route passed')
    finally:
        server.terminate()
        server.wait()
