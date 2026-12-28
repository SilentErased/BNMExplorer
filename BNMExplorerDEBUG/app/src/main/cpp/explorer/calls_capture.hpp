#pragma once
#include <atomic>
#include <cstdint>

namespace calls_capture {
enum class decision { accept, method_limit, total_limit };
bool saved_register_frame(const uint32_t (&words)[4]);
struct scene_schedule {
    int64_t delay_until;
    int64_t sample_ms;
    bool initial = true;
    scene_schedule(int64_t now, int seconds, bool mute);
    bool waiting(int64_t now) const;
    int64_t entry_timer() const;
    int64_t finish_setup(int64_t now);
};
struct meter {
    std::atomic<int64_t> next_us{}, last_record_ms{};
    std::atomic<uint64_t> method_drops{}, global_drops{}, lock_drops{}, slow_drops{}, errors{}, last_seq{};
    std::atomic<uint64_t> ignored{}, paused{}, stale{};
    std::atomic<int64_t> last_hit_ms{};
    std::atomic<int> last_thread{};
    void clear();
};
decision admit(meter& method, std::atomic<int64_t>& global, int64_t now_ms, int rate, int total);
}
