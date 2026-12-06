#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "signal_frame_store.hpp"

namespace signal_ws {

inline std::atomic<int> client_count{0};
inline std::atomic<bool> started{false};
inline constexpr int max_clients = 8;

inline std::string sha1(const std::string& input) {
    uint32_t h0 = 0x67452301, h1 = 0xEFCDAB89, h2 = 0x98BADCFE, h3 = 0x10325476, h4 = 0xC3D2E1F0;
    std::string message = input;
    uint64_t bit_length = (uint64_t)input.size() * 8;
    message.push_back((char)0x80);
    while (message.size() % 64 != 56) message.push_back(0);
    for (int i = 7; i >= 0; i--) message.push_back((char)((bit_length >> (i * 8)) & 0xFF));
    auto rotl = [](uint32_t v, int n) { return (v << n) | (v >> (32 - n)); };
    for (size_t chunk = 0; chunk < message.size(); chunk += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++) {
            const unsigned char* p = (const unsigned char*)message.data() + chunk + i * 4;
            w[i] = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
        }
        for (int i = 16; i < 80; i++) w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
            else { f = b ^ c ^ d; k = 0xCA62C1D6; }
            uint32_t temp = rotl(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rotl(b, 30); b = a; a = temp;
        }
        h0 += a; h1 += b; h2 += c; h3 += d; h4 += e;
    }
    std::string out;
    for (uint32_t h : {h0, h1, h2, h3, h4})
        for (int i = 3; i >= 0; i--) out.push_back((char)((h >> (i * 8)) & 0xFF));
    return out;
}

inline std::string base64(const std::string& input) {
    static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < input.size(); i += 3) {
        uint32_t v = (unsigned char)input[i] << 16;
        if (i + 1 < input.size()) v |= (unsigned char)input[i + 1] << 8;
        if (i + 2 < input.size()) v |= (unsigned char)input[i + 2];
        out.push_back(table[(v >> 18) & 63]);
        out.push_back(table[(v >> 12) & 63]);
        out.push_back(i + 1 < input.size() ? table[(v >> 6) & 63] : '=');
        out.push_back(i + 2 < input.size() ? table[v & 63] : '=');
    }
    return out;
}

inline bool send_all(int fd, const char* data, size_t size) {
    size_t offset = 0;
    while (offset < size) {
        ssize_t n = send(fd, data + offset, size - offset, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        offset += (size_t)n;
    }
    return true;
}

inline std::string build_frame(uint8_t opcode, const char* payload, size_t size) {
    std::string frame;
    frame.reserve(size + 10);
    frame.push_back((char)(0x80 | opcode));
    if (size < 126) {
        frame.push_back((char)size);
    } else if (size <= 0xFFFF) {
        frame.push_back((char)126);
        frame.push_back((char)((size >> 8) & 0xFF));
        frame.push_back((char)(size & 0xFF));
    } else {
        frame.push_back((char)127);
        for (int shift = 56; shift >= 0; shift -= 8) frame.push_back((char)((size >> shift) & 0xFF));
    }
    frame.append(payload, size);
    return frame;
}

inline std::string header_value(const std::string& request, const std::string& name) {
    std::string lower = request;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    std::string needle = "\r\n" + name + ":";
    size_t pos = lower.find(needle);
    if (pos == std::string::npos) return "";
    size_t start = pos + needle.size();
    size_t end = request.find("\r\n", start);
    std::string value = request.substr(start, end == std::string::npos ? std::string::npos : end - start);
    size_t first = value.find_first_not_of(" \t");
    size_t last = value.find_last_not_of(" \t");
    if (first == std::string::npos) return "";
    return value.substr(first, last - first + 1);
}

inline bool handshake(int fd) {
    std::string request;
    char buffer[1024];
    while (request.find("\r\n\r\n") == std::string::npos) {
        ssize_t n = recv(fd, buffer, sizeof(buffer), 0);
        if (n <= 0) return false;
        request.append(buffer, (size_t)n);
        if (request.size() > 16384) return false;
    }
    std::string key = header_value(request, "sec-websocket-key");
    if (key.empty()) {
        const char* reply = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        send_all(fd, reply, strlen(reply));
        return false;
    }
    std::string accept = base64(sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"));
    std::string reply = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + accept + "\r\n\r\n";
    return send_all(fd, reply.data(), reply.size());
}

inline bool service_incoming(int fd, std::string& rx) {
    char buffer[2048];
    for (;;) {
        ssize_t n = recv(fd, buffer, sizeof(buffer), MSG_DONTWAIT);
        if (n == 0) return false;
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            if (errno == EINTR) continue;
            return false;
        }
        rx.append(buffer, (size_t)n);
        if (rx.size() > (1u << 20)) return false;
    }
    while (rx.size() >= 2) {
        uint8_t opcode = (uint8_t)rx[0] & 0x0F;
        bool masked = ((uint8_t)rx[1] & 0x80) != 0;
        uint64_t length = (uint8_t)rx[1] & 0x7F;
        size_t header = 2;
        if (length == 126) {
            if (rx.size() < 4) break;
            length = ((uint8_t)rx[2] << 8) | (uint8_t)rx[3];
            header = 4;
        } else if (length == 127) {
            if (rx.size() < 10) break;
            length = 0;
            for (int i = 0; i < 8; i++) length = (length << 8) | (uint8_t)rx[2 + i];
            header = 10;
        }
        size_t mask_size = masked ? 4 : 0;
        if (rx.size() < header + mask_size + length) break;
        if (opcode == 8) return false;
        if (opcode == 9) {
            std::string payload = rx.substr(header + mask_size, (size_t)length);
            if (masked)
                for (size_t i = 0; i < payload.size(); i++) payload[i] ^= rx[header + (i & 3)];
            std::string pong = build_frame(10, payload.data(), payload.size());
            if (!send_all(fd, pong.data(), pong.size())) return false;
        }
        rx.erase(0, header + mask_size + (size_t)length);
    }
    return true;
}

inline void serve_client(int fd) noexcept {
    timeval timeout{3, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    int buffer_size = 1 << 20;
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &buffer_size, sizeof(buffer_size));
    if (handshake(fd)) {
        std::string rx;
        uint64_t last_id = 0;
        std::vector<uint8_t> payload;
        for (;;) {
            bool have_frame = false;
            {
                std::unique_lock<std::mutex> lock(signal_frames::mtx);
                signal_frames::cv.wait_for(lock, std::chrono::milliseconds(200), [&] {
                    return !signal_frames::data.empty() && signal_frames::id > last_id;
                });
                if (!signal_frames::data.empty() && signal_frames::id > last_id) {
                    payload = signal_frames::data;
                    last_id = signal_frames::id;
                    have_frame = true;
                }
            }
            if (have_frame) {
                std::string frame = build_frame(2, reinterpret_cast<const char*>(payload.data()), payload.size());
                if (!send_all(fd, frame.data(), frame.size())) break;
            }
            if (!service_incoming(fd, rx)) break;
        }
    }
    close(fd);
    client_count.fetch_sub(1);
}

inline void accept_loop(int listener) noexcept {
    for (;;) {
        int fd = accept(listener, nullptr, nullptr);
        if (fd < 0) {
            if (errno == EINTR) continue;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        if (client_count.fetch_add(1) >= max_clients) {
            client_count.fetch_sub(1);
            close(fd);
            continue;
        }
        try {
            std::thread([fd]() noexcept { serve_client(fd); }).detach();
        } catch (...) {
            client_count.fetch_sub(1);
            close(fd);
        }
    }
}

inline bool start(int port) {
    if (started.exchange(true)) return true;
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) {
        started.store(false);
        return false;
    }
    int one = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons((uint16_t)port);
    if (bind(listener, (sockaddr*)&address, sizeof(address)) != 0 || listen(listener, 8) != 0) {
        close(listener);
        started.store(false);
        return false;
    }
    try {
        std::thread([listener]() noexcept { accept_loop(listener); }).detach();
    } catch (...) {
        close(listener);
        started.store(false);
        return false;
    }
    return true;
}

}
