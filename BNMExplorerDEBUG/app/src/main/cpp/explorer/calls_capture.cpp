#include "calls_capture.hpp"
#include <algorithm>

namespace calls_capture {
scene_schedule::scene_schedule(int64_t now, int seconds, bool mute)
    : delay_until(seconds && !mute ? now + 1000LL * seconds : 0), sample_ms(mute ? 1000LL * seconds : 0) {}

bool scene_schedule::waiting(int64_t now) const {
    return initial && now < delay_until;
}

int64_t scene_schedule::entry_timer() const {
    return initial && sample_ms ? -1 : 0;
}

int64_t scene_schedule::finish_setup(int64_t now) {
    if (!initial || waiting(now)) return 0;
    initial = false;
    return sample_ms ? now + sample_ms : 0;
}

void meter::clear() {
    last_thread = 0;
    last_hit_ms = 0;
    ignored = 0;
    paused = 0;
    stale = 0;
    next_us = 0;
    last_record_ms = 0;
    method_drops = 0;
    global_drops = 0;
    lock_drops = 0;
    slow_drops = 0;
    errors = 0;
    last_seq = 0;
}

static bool reserve(std::atomic<int64_t>& clock, int64_t now, int rate, int burst, int reserved) {
    if (rate <= 0) return true;
    const int64_t step = (1000000LL + rate - 1) / rate;
    const auto floor = now - (burst - 1) * step;
    auto due = clock.load(std::memory_order_relaxed);
    while (due <= now - reserved * step) {
        if (clock.compare_exchange_weak(due,std::max(due,floor)+step,std::memory_order_relaxed)) return true;
    }
    return false;
}

decision admit(meter& method, std::atomic<int64_t>& global, int64_t now_ms, int rate, int total) {
    const auto now = now_ms * 1000;
    if (!reserve(method.next_us,now,rate,std::max(1,rate/10),0)) {
        ++method.method_drops;
        return decision::method_limit;
    }
    const auto last = method.last_record_ms.load(std::memory_order_relaxed);
    const int burst = std::max(1,total/10);
    const int reserved = last && now_ms-last < 1000 ? burst/4 : 0;
    if (!reserve(global,now,total,burst,reserved)) {
        ++method.global_drops;
        return decision::total_limit;
    }
    return decision::accept;
}
}
