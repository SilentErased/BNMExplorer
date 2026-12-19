# █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
# █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
# ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
#                            ▀
#
#                       ./scene_watch.py
#     Check scene watch filters and method order

from pathlib import Path
import tempfile, subprocess

root = Path(__file__).resolve().parents[1]
src = (root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/calls.hpp').read_text()
helpers = src[src.index('static bool scene_class_match'):src.index('static void calls_start_scene_watch')]
program = r'''
#include <sstream>
#include <cstring>
#include <cassert>
struct MethodInfo {const char* name;};
bool safe_copy_cstring(const char* from,char* to,size_t n){
    if(strlen(from)>=n)return false;
    strcpy(to,from);
    return true;
}
''' + helpers + r'''
int main(){
    std::string filter="VRRig, GorillaLocomotion.Player";
    assert(scene_class_match("VRRig",filter));
    assert(scene_class_match("GorillaLocomotion.Player",filter));
    assert(scene_class_match("GorillaLocomotion.Player","Player"));
    assert(!scene_class_match("Other.Player",filter));
    assert(!scene_class_match("SoundBankPlayer",filter));
    assert(scene_class_match("SoundBankPlayer",""));
    for(auto name:{"Awake","OnEnable","OnDisable","OnDestroy",".ctor"}){
        MethodInfo method{name};
        assert(scene_method_priority(&method)==2);
    }
    MethodInfo play{"Play"}, getter{"get_isPlaying"};
    assert(scene_method_priority(&play)<scene_method_priority(&getter));
}
'''
with tempfile.TemporaryDirectory() as work:
    binary = Path(work) / 'components'
    subprocess.run(['g++','-std=c++20','-x','c++','-','-o',binary],input=program,text=True,check=True)
    subprocess.run([binary],check=True)
