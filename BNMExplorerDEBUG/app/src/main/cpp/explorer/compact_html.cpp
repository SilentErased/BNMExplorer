#include "explorer_html.hpp"
#include <cstddef>
#include <stdexcept>
#include <zlib.h>

namespace {
#include "packed_page.inc"
}

std::string get_explorer_html(int asm_count) {
    auto count = std::to_string(asm_count);
    std::string html;
    html.reserve(page_size + count.size());
    html.resize(page_size);
    uLongf length = page_size;
    auto* out = reinterpret_cast<Bytef*>(html.data());
    if (uncompress(out, &length, page_data, sizeof(page_data)) != Z_OK || length != page_size)
        throw std::runtime_error("Unable to decode the Explorer page");
    html.insert(assembly_offset, count);
    return html;
}
