/*
█▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
█▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
                           ▀

               ./signal_frame_store.hpp
            Store the latest Signal frame
*/

#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace signal_frames {

inline std::mutex mtx;
inline std::condition_variable cv;
inline std::vector<uint8_t> data;
inline std::string content_type = "image/jpeg";
inline uint64_t id = 0;
inline double updated = 0.0;
inline constexpr size_t limit = 8 * 1024 * 1024;

inline double now_seconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

inline uint64_t push(const char* bytes, size_t size, const std::string& type) {
    uint64_t frame_id = 0;
    {
        std::lock_guard<std::mutex> lock(mtx);
        data.assign(reinterpret_cast<const uint8_t*>(bytes), reinterpret_cast<const uint8_t*>(bytes) + size);
        content_type = type;
        updated = now_seconds();
        frame_id = ++id;
    }
    cv.notify_all();
    return frame_id;
}

}
