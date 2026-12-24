#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

struct rewind_input_file {
    int fd = -1;
    std::size_t size = 0;
    ~rewind_input_file();
    rewind_input_file() = default;
    rewind_input_file(const rewind_input_file&) = delete;
    rewind_input_file& operator=(const rewind_input_file&) = delete;
    bool read(std::size_t offset, char* buffer, std::size_t length) const noexcept;
};

struct rewind_input_snapshot {
    std::shared_ptr<const rewind_input_file> binary;
    std::shared_ptr<const rewind_input_file> metadata;
    std::string version;
    std::string generation;
};

bool rewind_input_local(std::string_view remote, std::string_view host, std::string_view origin) noexcept;
std::shared_ptr<const rewind_input_snapshot> rewind_input_current();
extern "C" int bnm_rewind_register_files(const char* binary, const char* metadata, const char* version) noexcept;
extern "C" void bnm_rewind_unregister_files() noexcept;

std::string rewind_pair_code();
bool rewind_lan_host(const std::string& remote, const std::string& local, int port, const std::string& host, const std::string& origin);
std::string rewind_pair_browser(const std::string& address, const std::string& code);
bool rewind_paired(const std::string& address, const std::string& cookies);
