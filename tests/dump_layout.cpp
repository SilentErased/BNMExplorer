#include "dump_layout.hpp"
#include <cassert>
#include <dlfcn.h>
#include <sstream>
#include <iostream>

using namespace BNMExplorerVariant;

int main(int argc, char** argv) {
    assert(argc == 2);
    const std::vector<dump_load_segment> segments{
        {0x40000000, 0x3000, 0x2000, 0x210, 0x250, "libil2cpp.so"},
        {0x50000000, 0x4000, UINT64_MAX - 1, 4, 4, "libunity.so"}
    };
    assert(!dump_find_native_location(0, segments).module);
    assert(!dump_find_native_location(0x40002FFF, segments).module);
    const auto location = dump_find_native_location(0x40003120, segments);
    assert(location.rva == 0x3120 && location.file_backed && location.offset == 0x2120);
    assert(dump_find_native_location(0x4000320F, segments).file_backed);
    assert(!dump_find_native_location(0x40003210, segments).file_backed);
    assert(!dump_find_native_location(0x40003250, segments).module);
    assert(!dump_find_native_location(0x50004003, segments).file_backed);
    assert(!dump_known_module("/test/libfakeil2cpp.so"));
    assert(std::string_view(dump_known_module("/base.apk!/lib/arm64/libil2cpp.so")) == "libil2cpp.so");
    std::ostringstream out;
    dump_write_native_location(out, "    ", location);
    dump_write_native_location(out, "", {});
    dump_write_field_layout(out, 0x10, 0);
    dump_write_field_layout(out, 0, 0x10);
    dump_write_field_layout(out, 0, 0x50);
    dump_write_field_layout(out, -1, 0x10);
    out << "|" << 26;
    assert(out.str() == "    // RVA : 0x3120 OFFSET: 0x2120 MODULE: libil2cpp.so\n"
                        "// RVA : N/A OFFSET: N/A\n"
                        " // OFFSET: 0x10 // OFFSET: 0x0 (static) // OFFSET: N/A // OFFSET: N/A|26");
    void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    assert(lib);
    auto fn = dlsym(lib, "dump_fixture_method");
    assert(fn);
    const auto real = dump_find_native_location(reinterpret_cast<std::uintptr_t>(fn), dump_loaded_segments());
    assert(real.module && std::string_view(real.module) == "libil2cpp.so" && real.file_backed);
    std::cout << real.rva << ' ' << real.offset << '\n';
    dlclose(lib);
}
