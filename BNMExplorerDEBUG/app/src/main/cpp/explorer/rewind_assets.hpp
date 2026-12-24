#pragma once
#include <cstddef>
#include <string_view>

struct rewind_asset {
    const char* data;
    std::size_t size;
    const char* type;
    bool gzip;
};

bool rewind_enabled() noexcept;
rewind_asset rewind_get_asset(std::string_view path) noexcept;
