# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                       ./components.py
#     Check component overloads and managed failures

from pathlib import Path
import tempfile, subprocess

root = Path(__file__).resolve().parents[1]
src = (root / 'BNMExplorerDEBUG/app/src/main/cpp/native-lib.cpp').read_text()
helpers = src[src.index('static bool component_signature'):src.index('static Il2CppObject* component_system_type')]
helpers += src[src.index('static Il2CppObject* local_components'):src.index('static std::string go_info_json(uintptr_t addr) {')]
program = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstddef>
#include <string>
#include <vector>
enum { IL2CPP_TYPE_BOOLEAN, IL2CPP_TYPE_OBJECT };
struct param { std::string name; int type=0; bool byref=false; };
struct MethodInfo {
    const char* name;
    int parameters_count;
    param* parameters;
    bool invoker_method=true, is_generic=false;
    int flags=0;
    auto GetInfo(){return this;}
};
bool is_readable_bytes(void* p,size_t){return p;}
bool safe_cstring_equals(const char* a,const char* b){return !strcmp(a,b);}
auto get_param_type(MethodInfo* m,int i){return m->parameters+i;}
bool type_metadata_readable(param* p){return p;}
auto type_full_name(param* p){return p->name;}
auto get_param_type_name(MethodInfo* m,int i){return m->parameters[i].name;}
param args[]={{"System.Type"},{},{},{},{},{"System.Object",1}};
std::vector<MethodInfo> methods={{"GetComponents",1,args},{"GetComponentsInternal",6,args}};
struct Class {
    Class(const char*,const char*){}
    bool IsValid(){return true;}
    auto& GetMethods(bool){return methods;}
};
struct meta {int rank=1,element_size=sizeof(void*);} klass;
struct Il2CppObject { meta* klass; };
using il2cpp_array_size_t=size_t;
struct Il2CppArray { Il2CppObject obj; size_t max_length; } result={{&klass},3};
struct Il2CppException {} error;
bool unity_object_alive(Il2CppObject* p){return p;}
bool class_metadata_readable(meta* p){return p;}
bool safe_copy_bytes(void* a,void* b,size_t n){memcpy(b,a,n);return true;}
int calls=0;
Il2CppObject* invoke(MethodInfo* m,Il2CppObject*,void** a,Il2CppException** e){
    ++calls;
    if(m->parameters_count==1){*e=&error;return nullptr;}
    assert(*(bool*)a[1] && !*(bool*)a[2] && *(bool*)a[3] && !*(bool*)a[4] && !a[5]);
    return &result.obj;
}
namespace BNM::Internal { struct api {decltype(&invoke) il2cpp_runtime_invoke=invoke;} il2cppMethods; }
''' + helpers + r'''
int main(){
    assert(component_signature(&methods[0],false));
    assert(component_signature(&methods[1],true));
    methods[0].is_generic=true;
    assert(!component_signature(&methods[0],false));
    methods[0].is_generic=false;
    args[2].byref=true;
    assert(!component_signature(&methods[1],true));
    args[2].byref=false;
    args[0].name="Other.Type";
    assert(!component_signature(&methods[0],false));
    args[0].name="System.Type";
    size_t count;
    const char* reason;
    Il2CppObject go{},type{};
    assert(!local_components(&go,nullptr,count,reason) && calls==0);
    assert(local_components(&go,&type,count,reason)==&result.obj && count==3 && calls==2);
    klass.rank=2;
    assert(!local_components(&go,&type,count,reason) && count==0 && std::string(reason)=="invalid Component array");
}
'''
with tempfile.TemporaryDirectory() as work:
    binary = Path(work) / 'components'
    subprocess.run(['g++','-std=c++20','-x','c++','-','-o',binary],input=program,text=True,check=True)
    subprocess.run([binary],check=True)
