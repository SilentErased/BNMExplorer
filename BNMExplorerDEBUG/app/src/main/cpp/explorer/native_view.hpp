#pragma once
#include "json.hpp"

namespace native_view {
struct source {
    size_t size;
    uintptr_t (*address)(size_t);
    std::string (*name)(size_t);
    bool (*read)(uintptr_t, void*, size_t);
    bool (*region)(uintptr_t, uintptr_t&, uintptr_t&);
    bool (*claim)(uintptr_t);
    void (*release)(uintptr_t);
    std::string (*field)(size_t, int64_t) = nullptr;
};
nlohmann::json query(std::string text, const std::string& action, size_t offset, source symbols);
nlohmann::json edit(const std::string& action, const std::string& address, const std::string& value, source symbols);
}
