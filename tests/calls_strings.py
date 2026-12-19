from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'BNMExplorerDEBUG/app/src/main/cpp'
s=(src/'explorer/calls.hpp').read_text()
program=r'''
#include <cassert>
#include <cstring>
#include "json.hpp"
struct call_record {std::vector<std::pair<int,std::string>> full_strings;};
static bool calls_safe_read(uintptr_t p,void* out,size_t n){
    assert(n<=512);memcpy(out,(void*)p,n);return true;
}
'''
program+=s[s.index('static void calls_append_utf8'):s.index('#pragma GCC diagnostic push',s.index('static void calls_append_utf8'))]
program+=r'''
struct Text { char header[16];int32_t length;char16_t chars[5000]; };
int main(){
 Text t{};
 std::u16string text(255,u'A');
 text+=u"😀\n\n\t\"end\"";
 t.length=text.size();
 memcpy(t.chars,text.data(),text.size()*2);
 call_record r;
 bool complete=true;
 auto shortText=calls_format_string((uintptr_t)&t,complete,r,0);
 assert(complete && shortText.size()==125 && r.full_strings.size()==1);
 assert(nlohmann::json::parse(r.full_strings[0].second)==std::string(255,'A')+"😀\n\n\t\"end\"");
 std::fill_n(t.chars,5000,u'X');
 t.length=4096;
 calls_format_string((uintptr_t)&t,complete,r,1);
 assert(complete && r.full_strings[1].second.size()==4098);
 t.length=4097;
 calls_format_string((uintptr_t)&t,complete,r,2);
 assert(!complete && r.full_strings.size()==2);
}
'''
with tempfile.TemporaryDirectory() as work:
 p=Path(work)/'test.cpp'
 p.write_text(program)
 subprocess.run(['g++','-std=c++20','-I'+str(src/'Include'),p,'-o',p.with_suffix('')],check=True)
 subprocess.run([p.with_suffix('')],check=True)
print('String capture passed')
