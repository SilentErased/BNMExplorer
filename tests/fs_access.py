# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                      ./fs_access.py
#         Check bounded file downloads

from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp'
folder=src/'explorer'
source=(folder/'fs_access.hpp').read_text()
start=source.index('static std::vector<std::string> fs_roots()')
end=source.index('static std::string fs_default_root()',start)
source=source[:start]+'static std::vector<std::string> fs_roots(){return {std::filesystem::current_path().string()+"/fixture"};}\n\n'+source[end:]
code=r'''
#include <cassert>
#include <filesystem>
#include <fstream>
#include <thread>
std::string g_rt_log_path;
#include "fs_access_test.hpp"
using namespace BNMExplorerVariant;
int main(){
    std::filesystem::create_directory("fixture");
    std::ofstream("fixture/small") << "keep";
    std::ofstream("fixture/big").seekp(fs_max_read).put('x');
    httplib::Server svr;
    register_fs_routes(svr);
    int port=svr.bind_to_any_port("127.0.0.1");
    assert(port>0);
    std::thread run([&]{svr.listen_after_bind();});
    svr.wait_until_ready();
    httplib::Client c("127.0.0.1",port);
    assert(c.Get("/api/fs/raw?path=small")->body=="keep");
    assert(c.Get("/api/fs/raw?path=big")->status==413);
    assert(c.Get("/api/fs/read?path=big&max=16")->body.find("\"truncated\":true")!=std::string::npos);
    svr.stop();run.join();
}
'''
with tempfile.TemporaryDirectory() as temp:
    work=Path(temp)
    (work/'fs_access_test.hpp').write_text(source)
    (work/'test.cpp').write_text(code)
    subprocess.run(['g++','-w','-std=c++20','-pthread','-I'+str(root/'tests'),'-I'+str(src/'Include'),'-I'+str(folder),'test.cpp','-lz','-o','test'],cwd=temp,check=True)
    subprocess.run(['./test'],cwd=temp,timeout=30,check=True)
    print('PASS file downloads reject oversized files without returning partial content')
