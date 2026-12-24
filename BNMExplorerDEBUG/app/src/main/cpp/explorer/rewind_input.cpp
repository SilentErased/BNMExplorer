#include <arpa/inet.h>
#include <chrono>
#include "rewind_input.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <cstdint>
#include <fcntl.h>
#include <mutex>
#include <sys/stat.h>
#include <unistd.h>

namespace {
std::mutex input_mutex;
std::shared_ptr<const rewind_input_snapshot> current_input;

bool read_at(int fd, std::size_t offset, char* buffer, std::size_t length) noexcept {
    while (length) {
        const auto n = pread(fd, buffer, length, static_cast<off_t>(offset));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        offset += static_cast<std::size_t>(n);
        buffer += n;
        length -= static_cast<std::size_t>(n);
    }
    return true;
}

std::shared_ptr<rewind_input_file> open_input(const char* path, std::size_t cap, std::size_t minimum) {
    if (!path || !*path) return {};
    auto file = std::make_shared<rewind_input_file>();
    file->fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    struct stat status{};
    if (file->fd < 0 || fstat(file->fd, &status) || !S_ISREG(status.st_mode) ||
        status.st_size < static_cast<off_t>(minimum) || status.st_size > static_cast<off_t>(cap)) return {};
    file->size = static_cast<std::size_t>(status.st_size);
    return file;
}

std::string fresh_generation() {
    std::array<unsigned char, 16> bytes{};
    const int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return {};
    std::size_t done = 0;
    while (done < bytes.size()) {
        const auto n = read(fd, bytes.data() + done, bytes.size() - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        done += static_cast<std::size_t>(n);
    }
    close(fd);
    if (done != bytes.size()) return {};
    const char* hex = "0123456789abcdef";
    std::string result;
    result.reserve(32);
    for (const auto byte : bytes) {
        result.push_back(hex[byte >> 4]);
        result.push_back(hex[byte & 15]);
    }
    return result;
}

bool valid_version(std::string_view version) noexcept {
    if (version.empty() || version.size() > 40) return false;
    return std::all_of(version.begin(), version.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c == '.';
    });
}

bool local_host(std::string_view host) noexcept {
    for (const std::string_view name : {"127.0.0.1", "localhost", "[::1]"}) {
        if (host == name) return true;
        if (host.size() <= name.size() + 1 || host.substr(0, name.size()) != name ||
            host[name.size()] != ':') continue;
        const auto port = host.substr(name.size()+1);
        if (port.size() > 5) continue;
        unsigned value = 0;
        bool valid = true;
        for (char c : port) {
            if (c < '0' || c > '9') { valid = false; break; }
            value = value * 10 + static_cast<unsigned>(c - '0');
        }
        if (valid && value > 0 && value <= 65535) return true;
    }
    return false;
}
}

rewind_input_file::~rewind_input_file() { if (fd >= 0) close(fd); }

bool rewind_input_file::read(std::size_t offset, char* buffer, std::size_t length) const noexcept {
    return fd >= 0 && offset <= size && length <= size - offset && read_at(fd, offset, buffer, length);
}

bool rewind_input_local(std::string_view remote, std::string_view host, std::string_view origin) noexcept {
    if (remote != "127.0.0.1" && remote != "::1" && remote != "::ffff:127.0.0.1") return false;
    if (!local_host(host)) return false;
    if (origin.empty()) return true;
    for (const std::string_view scheme : {"http://", "https://"}) {
        if (origin.size() == scheme.size() + host.size() &&
            origin.substr(0, scheme.size()) == scheme && origin.substr(scheme.size()) == host) return true;
    }
    return false;
}

std::shared_ptr<const rewind_input_snapshot> rewind_input_current() {
    std::lock_guard<std::mutex> lock(input_mutex);
    return current_input;
}

extern "C" int bnm_rewind_register_files(const char* binary, const char* metadata, const char* version) noexcept {
    try {
        if (!version || !valid_version(version)) return 0;
        auto pair = std::make_shared<rewind_input_snapshot>();
        pair->binary = open_input(binary, 256u * 1024 * 1024, 64);
        pair->metadata = open_input(metadata, 64u * 1024 * 1024, 16);
        if (!pair->binary || !pair->metadata) return 0;
        std::array<unsigned char, 20> elf{};
        std::array<unsigned char, 4> magic{};
        if (!pair->binary->read(0, reinterpret_cast<char*>(elf.data()), elf.size()) ||
            !pair->metadata->read(0, reinterpret_cast<char*>(magic.data()), magic.size()) ||
            elf[0] != 0x7f || elf[1] != 'E' || elf[2] != 'L' || elf[3] != 'F' ||
            elf[4] != 2 || elf[5] != 1 || elf[18] != 183 || elf[19] != 0 ||
            magic != std::array<unsigned char,4>{0xaf,0x1b,0xb1,0xfa}) return 0;
        pair->version = version;
        pair->generation = fresh_generation();
        if (pair->generation.empty()) return 0;
        std::lock_guard<std::mutex> lock(input_mutex);
        current_input = std::move(pair);
        return 1;
    } catch (...) { return 0; }
}

extern "C" void bnm_rewind_unregister_files() noexcept {
    std::lock_guard<std::mutex> lock(input_mutex);
    current_input.reset();
}

namespace {
using pair_clock = std::chrono::steady_clock;
std::mutex pairing_mutex;
std::string pairing_code, paired_address, paired_cookie;
pair_clock::time_point code_expiry, session_expiry;
unsigned attempts_left = 0;

bool private_ipv4(const std::string& address) {
    in_addr parsed{};
    if (inet_pton(AF_INET, address.c_str(), &parsed) != 1) return false;
    const auto ip = ntohl(parsed.s_addr);
    return (ip >> 24) == 10 || (ip >> 20) == 0xac1 || (ip >> 16) == 0xc0a8;
}
}

bool rewind_lan_host(const std::string& remote, const std::string& local, int port, const std::string& host, const std::string& origin) {
    return private_ipv4(remote) && private_ipv4(local) && host == local + ":" + std::to_string(port)
        && (origin.empty() || origin == "http://" + host);
}

std::string rewind_pair_code() {
    std::lock_guard lock(pairing_mutex);
    paired_cookie.clear();
    const auto random = fresh_generation();
    pairing_code.clear();
    if (random.size() != 32) return {};
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < 10; ++i) {
        const unsigned digit = random[i] >= 'a' ? random[i] - 'a' + 10 : random[i] - '0';
        bits = (bits << 4) | digit;
    }
    constexpr char alphabet[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    for (int shift = 35; shift >= 0; shift -= 5) pairing_code.push_back(alphabet[(bits >> shift) & 31]);
    attempts_left = 5;
    code_expiry = pair_clock::now() + std::chrono::minutes(2);
    return pairing_code;
}

std::string rewind_pair_browser(const std::string& address, const std::string& code) {
    std::lock_guard lock(pairing_mutex);
    if (!attempts_left || pairing_code.empty() || pair_clock::now() >= code_expiry) return {};
    --attempts_left;
    if (code.size() != pairing_code.size()) return {};
    unsigned difference = 0;
    for (std::size_t i = 0; i < code.size(); ++i) {
        const char c = code[i] >= 'a' && code[i] <= 'z' ? code[i] - 'a' + 'A' : code[i];
        difference |= static_cast<unsigned>(c ^ pairing_code[i]);
    }
    if (difference) return {};
    pairing_code.clear();
    auto token = fresh_generation();
    if (token.empty()) return {};
    paired_address = address;
    paired_cookie = "bnm_rewind=" + token;
    session_expiry = pair_clock::now() + std::chrono::minutes(15);
    return paired_cookie;
}

bool rewind_paired(const std::string& address, const std::string& cookies) {
    std::lock_guard lock(pairing_mutex);
    if (paired_cookie.empty() || address != paired_address || pair_clock::now() >= session_expiry) return false;
    std::string_view rest(cookies);
    while (!rest.empty()) {
        auto end = rest.find(';');
        if (rest.substr(0, end) == paired_cookie) return true;
        if (end == rest.npos) break;
        rest.remove_prefix(end + 1);
        while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
    }
    return false;
}
