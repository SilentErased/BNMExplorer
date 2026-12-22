from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / 'BNMExplorerDEBUG/app/src/main/cpp/explorer/lua_audio.hpp'
source = src.read_text()
bindings = source[source.index('static MethodInfo* audio_method'):source.index('static uintptr_t audio_object_address')]
fixture = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>
struct Il2CppClass;
struct MethodInfo {
    const char* name;
    int flags;
    bool is_generic;
    bool is_inflated;
    const char* return_type;
    Il2CppClass* owner;
    std::vector<const char*> parameters;
    void* methodPointer = (void*)65536;
};
struct Il2CppClass { std::vector<MethodInfo*> methods; };
struct Il2CppObject { Il2CppClass* klass; bool unity_alive = false; };
struct Il2CppException {};
static auto* rt_cpp_exception_sentinel = (Il2CppException*)1;
static auto* rt_invalid_invoke_sentinel = (Il2CppException*)2;
static Il2CppException managed_exception;
static bool main_thread = true;
static int scenario = 0;
static int invoked = 0;
static bool address_plausible(uintptr_t value) { return value > 4096; }
static bool method_metadata_readable(const MethodInfo* method) { return method != nullptr; }
static std::vector<MethodInfo*> find_candidates(Il2CppClass* klass, const char* name, int count) {
    std::vector<MethodInfo*> result;
    for (auto* method : klass->methods)
        if (!method || (method->name == std::string(name) && (int)method->parameters.size() == count)) result.push_back(method);
    return result;
}
static const char* bnm_method_parameter_type(MethodInfo* method, uint32_t index) { return method->parameters.at(index); }
static std::string type_full_name(const char* type) { return type ? type : ""; }
static Il2CppClass* bnm_method_class(MethodInfo* method) { return method->owner; }
static bool safe_copy_bytes(const void* ptr, void* out, size_t count) {
    if (!ptr) return false;
    memcpy(out, ptr, count);
    return true;
}
static bool invoke_main_thread_allowed(MethodInfo*, char* error, size_t capacity) {
    if (main_thread) return true;
    snprintf(error, capacity, "wrong thread");
    return false;
}
static const char* CreateMonoString(const char* name) { return scenario == 1 ? nullptr : name; }
static void* rt_guarded_invoke(MethodInfo*, void* target, void** args, Il2CppException** exception) {
    ++invoked;
    assert(strcmp((const char*)args[0], "LuaBNM_Audio") == 0);
    if (scenario == 2) *exception = &managed_exception;
    if (scenario == 3) *exception = rt_invalid_invoke_sentinel;
    if (!scenario) ((Il2CppObject*)target)->unity_alive = true;
    return nullptr;
}
static void format_exception(Il2CppException*, char* error, size_t capacity) { snprintf(error, capacity, "managed exception"); }
static bool unity_object_alive(Il2CppObject* object) { return object && object->unity_alive; }
static Il2CppClass* find_class_cached(const char*, const char*) { return nullptr; }
static void* audio_call_raw(MethodInfo*, void*, void**, char*, size_t) { return nullptr; }
''' + bindings + r'''
int main() {
    Il2CppClass game;
    Il2CppClass other;
    MethodInfo wrong_type{".ctor", 0, false, false, "System.Void", &game, {"System.Int32"}};
    MethodInfo wrong_generic{".ctor", 0, true, false, "System.Void", &game, {"System.String"}};
    MethodInfo wrong_static{".ctor", 0x10, false, false, "System.Void", &game, {"System.String"}};
    MethodInfo wrong_return{".ctor", 0, false, false, "System.String", &game, {"System.String"}};
    MethodInfo method{".ctor", 0, false, false, "System.Void", &game, {"System.String"}};
    game.methods = {nullptr, &wrong_type, &wrong_generic, &wrong_static, &wrong_return, &method};
    assert(audio_method(&game, ".ctor", false, "System.Void", {"System.String"}) == &method);
    char error[128] = {};
    Il2CppObject target{&game};
    Il2CppObject wrong_target{&other};
    auto construct = [&](Il2CppObject* object) {
        error[0] = 0;
        return audio_init_game_object(object, &game, error, sizeof(error));
    };
    assert(!construct(&wrong_target) && error[0] && invoked == 0);
    main_thread = false;
    assert(!construct(&target) && error[0] && invoked == 0);
    main_thread = true;
    scenario = 1;
    assert(!construct(&target) && error[0] && invoked == 0);
    scenario = 2;
    assert(!construct(&target) && error[0] && invoked == 1);
    scenario = 3;
    assert(!construct(&target) && error[0] && invoked == 2);
    scenario = 4;
    assert(!construct(&target) && error[0] && invoked == 3);
    scenario = 0;
    assert(!target.unity_alive);
    assert(construct(&target) && !error[0] && target.unity_alive && invoked == 4);
    long page = sysconf(_SC_PAGESIZE);
    auto* memory = (char*)mmap(nullptr, page * 2, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    assert(memory != MAP_FAILED);
    assert(audio_pcm_mapping_writable(memory, page * 2));
    assert(!mprotect(memory + page, page, PROT_READ));
    assert(audio_pcm_mapping_writable(memory, page));
    assert(!audio_pcm_mapping_writable(memory, page + 1));
    assert(!audio_pcm_mapping_writable(nullptr, page));
    assert(!munmap(memory, page * 2));
}
'''
with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp)
    test = temp / 'check.cpp'
    executable = temp / 'check'
    test.write_text(fixture)
    subprocess.run(['g++', '-std=c++20', '-fsanitize=undefined', str(test), '-o', str(executable)], check=True)
    subprocess.run([executable], check=True)

print('audio binding fixture passed')
