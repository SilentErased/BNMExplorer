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
bool fail=false, returns_void=false;
struct result { Il2CppObject header; int value; } box{{&calls,nullptr},123};
void* invoke_test(info*, void* instance, void** args, Il2CppException** error){
    ++calls;
    static Il2CppException exception;
    if(fail)*error=&exception;
    if(instance)assert(*static_cast<int*>(instance)==123);
    if(args)assert(*static_cast<int*>(args[0])==2);
    return returns_void ? nullptr : &box;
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
    struct wide_scene { Il2CppObject header; uint64_t value; } wide{{&calls,nullptr},0x100000000ULL};
    assert(*static_cast<uint64_t*>(scene_payload(&wide.header))==0x100000000ULL);
    assert(scene_payload(nullptr)==nullptr);
    info fill{true,1,0};
    bool completed=false;
    returns_void=true;
    assert(!scene_invoke({&fill},&handle,args,&completed) && completed);
    fail=true;
    assert(!scene_invoke({&fill},&handle,args,&completed) && !completed);
    fail=false;
    BNM::Internal::il2cppMethods.il2cpp_runtime_invoke=nullptr;
    assert(!scene_scalar({&get_scene},args,handle));
    assert(calls==6);
}
'''
with tempfile.TemporaryDirectory() as work:
    binary = Path(work) / 'scene'
    subprocess.run(['g++','-std=c++20','-x','c++','-','-o',binary],input=program,text=True,check=True)
    subprocess.run([binary],check=True)

web = (root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/explorer_html.cpp').read_text()
loader = web[web.index('const scene_pages=new Map()'):web.index('let scene_filter_frame=')]
subprocess.run(['node','-'], input=r"""
const assert=require('node:assert/strict');
const open_scene_nodes=new Set(),status={},requests=[];
const document={getElementById:()=>status,createElement:()=>({})};
let scene_load_generation=0,live_sync_active=true,paints=0;
function toggle_live_sync(){live_sync_active=false}
function filter_scene(){paints++}
status.append=()=>{};
let response={error:'Root enumeration unavailable. Use Full.'};
async function fetch(url){
  requests.push(url);
  return {ok:true,json:async()=>url.includes('branch')?response:[{addr:'1'},{addr:'2',parent:'1'}]};
}
""" + loader + r"""
(async()=>{
  await load_scene(true);
  assert.equal(requests.length,2);
  assert.equal(requests[1],'/api/scene?refresh=1');
  assert.equal(legacy_mode,true);
  assert.equal(live_sync_active,false);
  assert.equal(scene_pages.get('0').items[0].expand,true);
  assert.equal(scene_pages.get('1').items[0].addr,'2');
  response={error:'different',fallback:'full'};
  await load_scene(true);
  assert.equal(paints,2);
  response={error:'timed out'};
  await load_scene(true);
  assert.equal(requests.length,5);
  response={nodes:[{addr:'3'}],next:null};
  await load_scene(true);
  assert.equal(legacy_mode,false);
  assert.equal(scene_pages.get('0').items[0].addr,'3');
})();
""",text=True,check=True)
