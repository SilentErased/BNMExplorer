#pragma once
#include <string>
#include <vector>

struct rewind_app_files {
    std::vector<std::string> packages;
    std::string native_dir;
    std::string cache_dir;
};

bool rewind_register_app_files(const rewind_app_files& files, const std::string& unity_version) noexcept;
