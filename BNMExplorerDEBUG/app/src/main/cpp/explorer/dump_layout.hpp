#pragma once

#include <cstdint>
#include <limits>
#include <link.h>
#include <ostream>
#include <string_view>
#include <vector>

#include "autodetect/variant_namespace.hpp"
#ifndef BNM_APP_NAMESPACE_OPEN
namespace BNM_APP_NAMESPACE {
#define BNM_DUMP_LAYOUT_NAMESPACE_CLOSE
#endif

struct dump_load_segment {
    std::uintptr_t load_bias;
    std::uint64_t virtual_address;
    std::uint64_t file_offset;
    std::uint64_t file_size;
    std::uint64_t memory_size;
    const char* module;
};

struct dump_native_location {
    const char* module = nullptr;
    std::uint64_t rva = 0;
    std::uint64_t offset = 0;
    bool file_backed = false;
};

static inline dump_native_location dump_find_native_location(
    std::uintptr_t address, const std::vector<dump_load_segment>& segments) {
    if (!address) return {};
    for (const auto& segment : segments) {
        if (address < segment.load_bias) continue;
        const auto rva = static_cast<std::uint64_t>(address - segment.load_bias);
        if (rva < segment.virtual_address) continue;
        const auto relative = rva - segment.virtual_address;
        if (relative >= segment.memory_size) continue;
        dump_native_location location{segment.module, rva};
        if (relative < segment.file_size &&
            relative <= std::numeric_limits<std::uint64_t>::max() - segment.file_offset) {
            location.offset = segment.file_offset + relative;
            location.file_backed = true;
        }
        return location;
    }
    return {};
}

static inline const char* dump_known_module(std::string_view path) {
    const auto split = path.rfind('/');
    const auto basename = split == std::string_view::npos ? path : path.substr(split + 1);
    if (basename == "libil2cpp.so") return "libil2cpp.so";
    if (basename == "libunity.so") return "libunity.so";
    return nullptr;
}

static inline std::vector<dump_load_segment> dump_loaded_segments() {
    struct result {
        std::vector<dump_load_segment> segments;
        bool failed = false;
    } collected;
    dl_iterate_phdr([](dl_phdr_info* info, size_t, void* opaque) -> int {
        auto& current = *static_cast<result*>(opaque);
        const char* module = info->dlpi_name ? dump_known_module(info->dlpi_name) : nullptr;
        if (!module || !info->dlpi_phdr) return 0;
        try {
            for (std::size_t i = 0; i < info->dlpi_phnum; ++i) {
                const auto& phdr = info->dlpi_phdr[i];
                if (phdr.p_type != PT_LOAD || !(phdr.p_flags & PF_X) || !phdr.p_memsz) continue;
                current.segments.push_back({static_cast<std::uintptr_t>(info->dlpi_addr),
                    phdr.p_vaddr, phdr.p_offset, phdr.p_filesz, phdr.p_memsz, module});
            }
            return 0;
        } catch (...) {
            current.failed = true;
            return 1;
        }
    }, &collected);
    if (collected.failed) return {};
    return collected.segments;
}

static inline void dump_write_native_location(
    std::ostream& out, std::string_view indent, const dump_native_location& location) {
    const auto flags = out.flags();
    out << indent << "// RVA : ";
    if (location.module) out << "0x" << std::hex << std::uppercase << location.rva;
    else out << "N/A";
    out << " OFFSET: ";
    if (location.file_backed) out << "0x" << std::hex << std::uppercase << location.offset;
    else out << "N/A";
    if (location.module) out << " MODULE: " << location.module;
    out << '\n';
    out.flags(flags);
}

static inline void dump_write_field_layout(std::ostream& out, std::int32_t offset, std::uint32_t flags) {
    const auto old_flags = out.flags();
    out << " // OFFSET: ";
    if (offset >= 0 && !(flags & 0x40u)) {
        out << "0x" << std::hex << std::uppercase << offset;
        if (flags & 0x10u) out << " (static)";
    } else {
        out << "N/A";
    }
    out.flags(old_flags);
}

#ifdef BNM_DUMP_LAYOUT_NAMESPACE_CLOSE
}
#undef BNM_DUMP_LAYOUT_NAMESPACE_CLOSE
#endif
