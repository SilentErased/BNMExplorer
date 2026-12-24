from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
cpp = root / 'BNMExplorerDEBUG/app/src/main/cpp'
source = (cpp / 'native-lib.cpp').read_text()
routes = source[source.index('        const auto rewind_lan ='):source.index('        svr.Get(R"(/rewind/(.+))"')]
code = r'''
#include "Include/httplib.h"
#include "Include/json.hpp"
#include "explorer/rewind_input.hpp"
#include <cassert>
#include <array>
#include <filesystem>
#include <fstream>
#include <thread>
bool rewind_enabled() noexcept { return true; }
const char* rewind_auto_input_request() noexcept { return "preparing"; }
const char* rewind_auto_input_reason() noexcept { return "reading_standard_package_inputs"; }
int main() {
    httplib::Server svr;
''' + routes + r'''
    char pattern[] = "/tmp/rewind_http_test_XXXXXX";
    const auto directory = std::filesystem::path(mkdtemp(pattern));
    const auto binary = directory / "binary";
    const auto metadata = directory / "metadata";
    std::array<unsigned char,64> elf{};
    elf[0]=0x7f;elf[1]='E';elf[2]='L';elf[3]='F';elf[4]=2;elf[5]=1;elf[18]=183;
    std::array<unsigned char,16> magic{0xaf,0x1b,0xb1,0xfa};
    std::ofstream(binary,std::ios::binary).write(reinterpret_cast<char*>(elf.data()),elf.size());
    std::ofstream(metadata,std::ios::binary).write(reinterpret_cast<char*>(magic.data()),magic.size());
    assert(bnm_rewind_register_files(binary.c_str(), metadata.c_str(), "2021.3.21f1"));
    std::filesystem::remove_all(directory);
    const int port=svr.bind_to_any_port("127.0.0.1");
    assert(port>0);
    std::thread server([&]{svr.listen_after_bind();});
    httplib::Client cli("127.0.0.1",port);
    auto code=cli.Post("/rewind/pair",{{"X-BNM-Rewind-Input","pair"}},"","text/plain");
    assert(code&&code->status==200&&code->body.size()==8);
    assert(rewind_lan_host("192.168.1.25","192.168.1.1",4192,"192.168.1.1:4192","http://192.168.1.1:4192"));
    assert(!rewind_lan_host("8.8.8.8","192.168.1.1",4192,"192.168.1.1:4192",""));
    assert(!rewind_lan_host("192.168.1.25","192.168.1.1",4192,"evil.test:4192",""));
    assert(!rewind_lan_host("192.168.1.25","192.168.1.1",4192,"192.168.1.1:4192","https://evil.test"));
    assert(code->body.find_first_not_of("23456789ABCDEFGHJKLMNPQRSTUVWXYZ")==std::string::npos);
    assert(rewind_pair_browser("192.168.1.25","0000").empty());
    auto lowercase=code->body;
    std::transform(lowercase.begin(),lowercase.end(),lowercase.begin(),[](unsigned char c){ return std::tolower(c); });
    const auto token=rewind_pair_browser("192.168.1.25",lowercase);
    assert(!token.empty()&&rewind_pair_browser("192.168.1.25",code->body).empty());
    assert(rewind_paired("192.168.1.25","a=b; "+token));
    assert(!rewind_paired("192.168.1.26",token));
    const auto expired=rewind_pair_code();
    assert(!rewind_paired("192.168.1.25",token));
    for (int i=0;i<5;++i) assert(rewind_pair_browser("192.168.1.25","########").empty());
    assert(rewind_pair_browser("192.168.1.25",expired).empty());
    auto status=cli.Get("/rewind/status");
    assert(status&&status->status==200&&!nlohmann::json::parse(status->body)["auto_input"].get<bool>());
    assert(nlohmann::json::parse(status->body)["auto_reason"]=="loopback_required");
    status=cli.Get("/rewind/status",{{"X-BNM-Rewind-Input","status"}});
    assert(status&&status->status==200);
    auto obj=nlohmann::json::parse(status->body);
    assert(obj["auto_input"].get<bool>()&&obj["unity"]=="2021.3.21f1");
    const auto generation=obj["generation"].get<std::string>();
    auto result=cli.Get("/rewind/input/binary",{{"X-BNM-Rewind-Input",generation}});
    assert(result&&result->status==200&&result->body.size()==elf.size());
    assert(result->body[1]=='E');
    result=cli.Get("/rewind/input/metadata",{{"X-BNM-Rewind-Input",generation}});
    assert(result&&result->status==200&&result->body.size()==magic.size());
    result=cli.Get("/rewind/input/binary");
    assert(result&&result->status==409);
    result=cli.Get("/rewind/input/binary",{{"X-BNM-Rewind-Input",generation},{"Origin","http://evil.example"}});
    assert(result&&result->status==403);
    result=cli.Get("/rewind/input/binary",{{"X-BNM-Rewind-Input",generation},{"Host","evil.example"}});
    assert(result&&result->status==403);
    bnm_rewind_unregister_files();
    status=cli.Get("/rewind/status",{{"X-BNM-Rewind-Input","status"}});
    assert(status&&nlohmann::json::parse(status->body)["auto_reason"]=="reading_standard_package_inputs");
    result=cli.Get("/rewind/input/binary",{{"X-BNM-Rewind-Input",generation}});
    assert(result&&result->status==409);
    svr.stop();
    server.join();
}
'''
with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp)
    test = temp / 'test.cpp'
    test.write_text(code)
    executable = temp / 'test'
    subprocess.run(['g++','-std=c++17','-pthread','-I',str(cpp),str(test),str(cpp/'explorer/rewind_input.cpp'),'-o',str(executable)],check=True)
    subprocess.run([str(executable)],check=True)
print('Host HTTP registration, exact content, loopback and origin checks passed')
