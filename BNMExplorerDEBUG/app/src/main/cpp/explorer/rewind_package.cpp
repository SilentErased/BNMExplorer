#include "rewind_package.hpp"
#include "rewind_input.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <fstream>
#include <fcntl.h>
#include <set>
#include <string_view>
#include <unistd.h>
#include <zlib.h>

namespace {
constexpr std::string_view binary_name = "lib/arm64-v8a/libil2cpp.so";
constexpr std::string_view metadata_name = "assets/bin/Data/Managed/Metadata/global-metadata.dat";
constexpr uint64_t binary_limit = 256ull * 1024 * 1024;
constexpr uint64_t metadata_limit = 64ull * 1024 * 1024;

uint16_t le16(const unsigned char* p) { return uint16_t(p[0]) | uint16_t(p[1]) << 8; }
uint32_t le32(const unsigned char* p) { return uint32_t(le16(p)) | uint32_t(le16(p + 2)) << 16; }

bool read_at(std::ifstream& file, uint64_t offset, void* data, std::size_t count) {
    file.clear();
    file.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    return static_cast<bool>(file.read(static_cast<char*>(data), static_cast<std::streamsize>(count)));
}

struct staged_file {
    int fd = -1;
    std::string path;
    ~staged_file() { if (fd >= 0) close(fd); if (!path.empty()) unlink(path.c_str()); }
    bool create(const std::string& directory) {
        if (directory.empty()) return false;
        path = directory + "/bnm-rewind-XXXXXX";
        fd = mkstemp(path.data());
        if (fd < 0) { path.clear(); return false; }
        return fcntl(fd,F_SETFD,FD_CLOEXEC)==0;
    }
    bool append(const unsigned char* data, std::size_t count) {
        while (count) {
            const auto written = write(fd, data, count);
            if (written < 0 && errno == EINTR) continue;
            if (written <= 0) return false;
            data += written;
            count -= static_cast<std::size_t>(written);
        }
        return true;
    }
};

bool extract_entry(std::ifstream& file, uint64_t payload, uint32_t packed, uint32_t size,
                   uint32_t crc, uint16_t method, staged_file& output) {
    std::array<unsigned char, 65536> input{}, decoded{};
    uint64_t consumed = 0, produced = 0;
    uLong checksum = crc32(0L, Z_NULL, 0);
    if (method == 0) {
        if (packed != size) return false;
        while (consumed < packed) {
            const auto count = static_cast<std::size_t>(std::min<uint64_t>(packed-consumed, input.size()));
            if (!read_at(file, payload+consumed, input.data(), count) || !output.append(input.data(), count)) return false;
            checksum = crc32(checksum, input.data(), static_cast<uInt>(count));
            consumed += count;
        }
        return checksum == crc;
    }
    z_stream stream{};
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) return false;
    struct end_guard { z_stream* stream; ~end_guard() { inflateEnd(stream); } } guard{&stream};
    int status = Z_OK;
    while (status != Z_STREAM_END) {
        if (stream.avail_in == 0 && consumed < packed) {
            const auto count = static_cast<std::size_t>(std::min<uint64_t>(packed-consumed, input.size()));
            if (!read_at(file, payload+consumed, input.data(), count)) return false;
            stream.next_in = input.data();
            stream.avail_in = static_cast<uInt>(count);
            consumed += count;
        }
        const auto old_avail = stream.avail_in;
        stream.next_out = decoded.data();
        stream.avail_out = static_cast<uInt>(decoded.size());
        status = inflate(&stream, Z_NO_FLUSH);
        const auto count = decoded.size() - stream.avail_out;
        if (status != Z_OK && status != Z_STREAM_END) return false;
        if (count > size-produced || !output.append(decoded.data(), count)) return false;
        checksum = crc32(checksum, decoded.data(), static_cast<uInt>(count));
        produced += count;
        if (status == Z_OK && count == 0 && old_avail == stream.avail_in) return false;
    }
    return consumed == packed && stream.avail_in == 0 && produced == size && checksum == crc;
}

bool scan_package(const std::string& path, const std::string& cache, staged_file& binary, staged_file& metadata) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return false;
    const auto signed_size = file.tellg();
    if (signed_size < 22 || static_cast<uint64_t>(signed_size) > 0xffffffffull) return false;
    const auto file_size = static_cast<uint64_t>(signed_size);
    std::vector<unsigned char> tail(static_cast<std::size_t>(std::min<uint64_t>(file_size, 65557)));
    if (!read_at(file, file_size-tail.size(), tail.data(), tail.size())) return false;
    std::size_t eocd = tail.size();
    for (std::size_t i = tail.size()-22;; --i) {
        if (le32(tail.data()+i) == 0x06054b50 && i+22+le16(tail.data()+i+20) == tail.size()) { eocd=i; break; }
        if (i==0) break;
    }
    if (eocd == tail.size()) return false;
    const auto* end = tail.data()+eocd;
    const auto count = le16(end+10);
    const auto length = le32(end+12);
    const auto offset = le32(end+16);
    if (le16(end+4) || le16(end+6) || le16(end+8)!=count || count==65535 ||
        length>32u*1024*1024 || uint64_t(offset)+length>file_size-tail.size()+eocd) return false;
    std::vector<unsigned char> directory(length);
    if (length && !read_at(file, offset, directory.data(), length)) return false;
    std::size_t pos=0;
    for (uint16_t index=0; index<count; ++index) {
        if (directory.size()-pos<46) return false;
        const auto* header=directory.data()+pos;
        if (le32(header)!=0x02014b50) return false;
        const auto flags=le16(header+8), method=le16(header+10);
        const auto crc=le32(header+16), packed=le32(header+20), size=le32(header+24);
        const auto name_size=le16(header+28), extra_size=le16(header+30), comment_size=le16(header+32);
        const auto local_offset=le32(header+42);
        const std::size_t record=46u+name_size+extra_size+comment_size;
        if (record>directory.size()-pos || le16(header+34)) return false;
        const std::string_view name(reinterpret_cast<const char*>(header+46), name_size);
        pos+=record;
        if (name!=binary_name && name!=metadata_name) continue;
        auto& output=name==binary_name?binary:metadata;
        const auto limit=name==binary_name?binary_limit:metadata_limit;
        if (output.fd>=0 || flags&1 || (method!=0&&method!=8) || size==0 || size>limit ||
            packed==0 || packed>limit+1024*1024 || uint64_t(local_offset)+30>offset) return false;
        std::array<unsigned char,30> local{};
        if (!read_at(file,local_offset,local.data(),local.size()) || le32(local.data())!=0x04034b50 ||
            le16(local.data()+6)!=flags || le16(local.data()+8)!=method || le16(local.data()+26)!=name_size) return false;
        if (!(flags&8) && (le32(local.data()+14)!=crc || le32(local.data()+18)!=packed || le32(local.data()+22)!=size)) return false;
        const auto payload=uint64_t(local_offset)+30+name_size+le16(local.data()+28);
        if (payload>offset || packed>offset-payload) return false;
        std::string local_name(name_size, '\0');
        if (!read_at(file,uint64_t(local_offset)+30,local_name.data(),name_size) || local_name!=name) return false;
        if (!output.create(cache) || !extract_entry(file,payload,packed,size,crc,method,output)) return false;
    }
    return pos==directory.size();
}
}

bool rewind_register_app_files(const rewind_app_files& files, const std::string& unity_version) noexcept {
    try {
        if (files.cache_dir.empty() || files.packages.empty() || files.packages.size()>64) return false;
        staged_file binary, metadata;
        std::set<std::string> visited;
        for (const auto& package : files.packages) {
            if (package.empty() || !visited.insert(package).second) continue;
            if (!scan_package(package, files.cache_dir, binary, metadata)) return false;
        }
        if (metadata.fd<0) return false;
        const std::string binary_path = binary.fd>=0?binary.path:
            files.native_dir.empty()?std::string{}:files.native_dir+"/libil2cpp.so";
        return !binary_path.empty() && bnm_rewind_register_files(binary_path.c_str(), metadata.path.c_str(), unity_version.c_str())==1;
    } catch (...) { return false; }
}
