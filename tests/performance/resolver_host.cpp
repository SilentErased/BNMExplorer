#include <cassert>
#include "il2cpp_runtime.cpp"
using namespace il2cpp_autodetect;
static int calls;
static bool available;
static void* fake_export(void* handle,const char* key) {
    ++calls;
    return !strcmp(key,"direct") || (available && !strcmp(key,"late")) ? handle : nullptr;
}
int main() {
    int a,b;
    std::string actual;
    begin_export_lookup();
    assert(is_runtime_path("base.apk!/lib/arm64-v8a/libil2cpp.so"));
    assert(is_runtime_path("libunity.so"));
    assert(!is_runtime_path("libunity.so.disabled"));
    assert(!resolve_export(nullptr,"direct",fake_export,actual));
    assert(resolve_export(&a,"direct",fake_export,actual)==&a);
    assert(resolve_export(&a,"direct",fake_export,actual)==&a);
    assert(calls==1 && actual=="direct" && export_snapshot().scans==0);
    assert(!resolve_export(&a,"late",fake_export,actual));
    assert(!resolve_export(&a,"late",fake_export,actual));
    assert(export_snapshot().scans==1 && export_snapshot().missing.size()==1);
    available=true;
    assert(resolve_export(&a,"late",fake_export,actual)==&a);
    assert(export_snapshot().missing.empty() && export_snapshot().exact==2);
    assert(resolve_export(&b,"direct",fake_export,actual)==&b);
    runtime_names["alias"]="direct";
    assert(resolve_export(&b,"alias",fake_export,actual)==&b && actual=="direct");
    assert(export_snapshot().mapped==1 && export_snapshot().exact==1);
    begin_export_lookup();
    assert(!export_snapshot().scans && !export_snapshot().exact);
}
