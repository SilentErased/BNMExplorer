from pathlib import Path
import tempfile,subprocess
root=Path(__file__).resolve().parents[1]
src=root/'BNMExplorerDEBUG/app/src/main/cpp'
with tempfile.TemporaryDirectory() as work:
    base=Path(work)
    test=base/'diagnostics.cpp'
    test.write_text(r'''
#include "calls_diagnostics.hpp"
#include <cassert>
using namespace calls_diagnostics;
int main(){
    std::string message;
    for(int code=1;code<=12;code++){
        assert(!reject(code,"Example::Get","Reason",&message));
        assert(message=="N"+std::to_string(code)+" Reason");
    }
    for(int i=0;i<6;i++)lost[i]=i+1;
    auto first=snapshot("n1",0,true);
    assert(first.at("matches")==1 && first.at("rows").at(0).at("code")=="N1");
    assert(first.at("L6")==6 && first.at("L1")==1);
    assert(snapshot("examPLE",8,true).at("rows").size()==4);
    for(int i=0;i<40001;i++)reject(10,"Sample","limit");
    auto page=snapshot("limit",39999,true);
    assert(page.at("evicted")==13 && page.at("matches")==40000 && page.at("N10")==40002);
    assert(page.at("rows").size()==1 && snapshot("",0,true).at("rows").size()==100);
    clear();
    auto last=snapshot("",0,true);
    assert(last.at("rows").empty() && last.at("L1")==0 && last.at("N10")==0 && last.at("evicted")==0);
}
''')
    subprocess.run(['g++','-std=c++20','-I',src/'explorer','-I',src/'Include',test,'-o',base/'test'],check=True)
    subprocess.run([base/'test'],check=True)
print('Calls retention, codes, search, counters and pagination passed')
