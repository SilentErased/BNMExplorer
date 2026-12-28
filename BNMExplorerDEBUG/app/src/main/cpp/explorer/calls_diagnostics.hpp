#pragma once
#include "json.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <deque>
#include <mutex>
#include <string>

namespace calls_diagnostics {
struct refusal {
    std::string method, detail;
    unsigned code;
};
inline std::mutex guard;
inline std::deque<refusal> recent;
inline std::array<uint64_t,12> totals{};
inline std::atomic<uint64_t> lost[6]{};
inline uint64_t discarded = 0;
inline bool reject(unsigned code, std::string method, std::string detail, std::string* message = nullptr) {
    if (message) *message = "N" + std::to_string(code) + " " + detail;
    std::lock_guard lock(guard);
    ++totals.at(code - 1);
    if (recent.size() == 40000) {
        recent.pop_front();
        ++discarded;
    }
    recent.push_back({std::move(method), std::move(detail), code});
    return false;
}
inline void clear() {
    std::lock_guard lock(guard);
    recent.clear();
    totals.fill(0);
    discarded = 0;
    for (auto& n : lost) n.store(0);
}
inline nlohmann::json snapshot(std::string query, size_t offset, bool list, size_t limit = 100) {
    auto lower = [](unsigned char ch) { return ch >= 'A' && ch <= 'Z' ? ch + 32 : ch; };
    std::transform(query.begin(), query.end(), query.begin(), lower);
    nlohmann::json result;
    std::vector<refusal> page;
    size_t matches = 0;
    {
        std::lock_guard lock(guard);
        for (size_t i = 0; i < totals.size(); ++i) result["N" + std::to_string(i + 1)] = totals[i];
        result["evicted"] = discarded;
        if (list) for (auto it = recent.rbegin(); it != recent.rend(); ++it) {
            if (!query.empty()) {
                auto has = [&](const std::string& str) {
                    return std::search(str.begin(),str.end(),query.begin(),query.end(),
                        [&](unsigned char a, unsigned char b) { return lower(a) == b; }) != str.end();
                };
                if (!has(it->method) && !has(it->detail) && query != "n" + std::to_string(it->code)) continue;
            }
            if (matches++ >= offset && page.size() < std::min<size_t>(limit,4096)) page.push_back(*it);
        }
    }
    for (unsigned i = 0; i < 6; ++i) result["L" + std::to_string(i + 1)] = lost[i].load();
    if (list) {
        result["matches"] = matches;
        auto& rows = result["rows"] = nlohmann::json::array();
        for (const auto& r : page) rows.push_back({{"code","N" + std::to_string(r.code)},{"method",r.method},{"detail",r.detail}});
    }
    return result;
}
}
