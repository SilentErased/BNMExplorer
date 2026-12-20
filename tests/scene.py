# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                       ./scene.py
#     Check boxed scene values and failed managed calls

from pathlib import Path
import tempfile, subprocess

root = Path(__file__).resolve().parents[1]
src = (root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/scene_branch.hpp').read_text()
helpers = src[src.index('static Il2CppObject* scene_invoke'):src.index('static bool scene_register_inspected_game_object')]
helpers += src[src.index('static bool scene_scalar'):src.index('static int scene_loaded_count')]
program = r'''
#include <cassert>
#include <cstring>
#include <cstdint>
struct Il2CppObject { void* klass; void* monitor; };
struct Il2CppException {};
struct info { bool invoker_method; int parameters_count; int flags; };
struct MethodBase {
    info* method;
    bool IsValid(){return method!=nullptr;}
    info* GetInfo(){return method;}
};
bool method_has_pointer(MethodBase m){return m.IsValid();}
bool class_metadata_readable(void* klass){return klass!=nullptr;}
bool safe_copy_bytes(void* from,void* to,size_t n){
    if(!from)return false;
    memcpy(to,from,n);
    return true;
}
int calls=0;
bool fail=false;
struct result { Il2CppObject header; int value; } box{{&calls,nullptr},123};
void* invoke_test(info*, void* instance, void** args, Il2CppException** error){
    ++calls;
    static Il2CppException exception;
    if(fail)*error=&exception;
    if(instance)assert(*static_cast<int*>(instance)==123);
    if(args)assert(*static_cast<int*>(args[0])==2);
    return &box;
}
namespace BNM::Internal {
    struct api { decltype(&invoke_test) il2cpp_runtime_invoke; };
    api il2cppMethods{invoke_test};
}
''' + helpers + r'''
int main(){
    info get_scene{true,1,16},roots{true,0,0};
    int index=2,handle=0;
    void* args[]={&index};
    assert(scene_scalar({&get_scene},args,handle)&&handle==123);
    assert(scene_invoke({&roots},&handle,nullptr)==&box.header);
    assert(!scene_invoke({&roots},nullptr,nullptr));
    assert(!scene_invoke({&get_scene},nullptr,nullptr));
    roots.invoker_method=false;
    assert(!scene_invoke({&roots},&handle,nullptr));
    assert(calls==2);
    fail=true;
    assert(!scene_scalar({&get_scene},args,handle));
    fail=false;
    box.header.klass=nullptr;
    assert(!scene_scalar({&get_scene},args,handle));
    BNM::Internal::il2cppMethods.il2cpp_runtime_invoke=nullptr;
    assert(!scene_scalar({&get_scene},args,handle));
    assert(calls==4);
}
'''
with tempfile.TemporaryDirectory() as work:
    binary = Path(work) / 'scene'
    subprocess.run(['g++','-std=c++20','-x','c++','-','-o',binary],input=program,text=True,check=True)
    subprocess.run([binary],check=True)
