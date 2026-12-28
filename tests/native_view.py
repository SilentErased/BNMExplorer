from pathlib import Path
import tempfile,subprocess
root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp'
with tempfile.TemporaryDirectory() as work:
    base=Path(work)
    data=base/'fixture.cpp'
    data.write_text('extern "C" const unsigned int fixture[320]={0xd503201f,0x14000001,0xd65f03c0,0x00000000,0x97fffffe,0x54ffffa0,0x34ffff80};')
    fixture=base/'libil2cpp.so'
    subprocess.run(['g++','-shared','-fPIC',data,'-o',fixture],check=True)
    test=base/'test.cpp'
    test.write_text(r'''
#include "native_view.hpp"
#include "arm64_decode.hpp"
#include <cassert>
#include <dlfcn.h>
#include <cstring>
static uintptr_t address;
using namespace native_view;
int main(int argc,char** argv){
    auto handle=dlopen(argv[1],RTLD_NOW);
    assert(handle);
    address=uintptr_t(dlsym(handle,"fixture"));
    assert(address);
    source symbols{
        2,
        [](size_t i){return address+i*8;},
        [](size_t i){return std::string(i?"Game.Test::End":"Game.Test::Start");},
        [](uintptr_t pc,void* out,size_t n){
            assert(pc>=address&&pc+n<=address+16);
            memcpy(out,reinterpret_cast<void*>(pc),n);
            return true;
        },
        [](uintptr_t pc,uintptr_t& begin,uintptr_t& end){
            begin=address;
            end=begin+16;
            return pc>=begin && pc<end;
        }
    };
    auto list=query("","list",0,symbols);
    assert(list.at("items").size()==2);
    auto info=query("Test.Start","resolve",0,symbols);
    auto result=query("libil2cpp.so+"+info.at("offset").get<std::string>(),"disasm",0,symbols);
    auto rows=result.at("rows");
    assert(rows.size()==2 && rows[0]["bytes"]=="1F 20 03 D5" && rows[0]["instruction"]=="nop");
    assert(rows[1]["note"]=="Game.Test::End+0x0");
    auto end=query(rows[1].at("target"),"disasm",0,symbols);
    assert(end.at("rows")[0]["instruction"].get<std::string>().starts_with("ret"));
    assert(end.at("rows")[1]["instruction"]==".word 0x0");
    auto bytes=query("Game.Test::Start","read",0,symbols);
    assert(bytes.at("rows").size()==2 && !bytes.at("rows")[0].contains("instruction"));
    for(auto invalid:{"",":","Test.Missing","libil2cpp.so+0xffffffffffffffff","0x1","0","0xfzzz"})
        assert(query(invalid,"read",0,symbols).contains("error"));
    assert(query(arm64_decode::arm64_hex(address+2),"disasm",0,symbols).contains("error"));
    symbols.read=[](uintptr_t,void*,size_t){return false;};
    assert(query("Test.Start","read",0,symbols).contains("error"));
    symbols.read=[](uintptr_t pc,void* out,size_t n){memcpy(out,reinterpret_cast<void*>(pc),n);return true;};
    auto word=[]{return *reinterpret_cast<volatile uint32_t*>(address);};
    auto target=arm64_decode::arm64_hex(address);
    assert(edit("patch",target,"zz",symbols).contains("error"));
    assert(edit("patch",target,"00000000 00000000 00000000",symbols).contains("error"));
    assert(edit("patch",target,"ret",symbols).contains("ok") && word()==0xD65F03C0);
    assert(edit("patch",target,"1F 20 03 D5",symbols).contains("ok") && word()==0xD503201F);
    assert(edit("patch",target,"true",symbols).contains("error"));
    assert(edit("list","","",symbols).at("items").size()==1);
    assert(edit("restore","all","",symbols).at("restored")==1 && word()==0xd503201f);
    assert(edit("restore","all","",symbols).contains("error"));
    symbols.claim=[](uintptr_t){return false;};
    assert(edit("patch",target,"ret",symbols).contains("error") && word()==0xd503201f);
    symbols.region=[](uintptr_t pc,uintptr_t& begin,uintptr_t& end){
        begin=address;
        end=begin+1280;
        return pc>=begin && pc<end;
    };
    auto first=query("Test.End","disasm",0,symbols);
    assert(first.at("rows").size()==128 && first["size"]==1272);
    auto middle=query(first.at("next"),"disasm",0,symbols);
    assert(middle["previous"]==first["address"] && middle["delta"]=="0x200");
    auto last=query("Test.End","disasm",1024,symbols);
    assert(last.at("rows").size()==62 && last.at("next")=="");
    assert(query("Test.End","disasm",1272,symbols).contains("error"));
    assert(query("Test.End","read",1,symbols).contains("error"));
    auto refs=query("Test.End","xrefs",0,symbols);
    assert(refs["items"].size()==4 && refs["items"][1]["op"]=="bl" && refs["next"]==0);
    dlclose(handle);
}
''')
    subprocess.run(['g++','-std=c++20','-I',src/'explorer','-I',src/'Include',src/'explorer/native_view.cpp',test,'-ldl','-o',base/'test'],check=True)
    subprocess.run([base/'test',fixture],check=True)
print('Read-only ARM64 fixture passed')
