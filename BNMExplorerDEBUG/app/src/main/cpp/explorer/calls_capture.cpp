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

bool saved_register_frame(const uint32_t (&words)[4]) {
    const bool single = (words[0] & 0xffe00fe0u) == 0xfc000fe0u;
    if (!single && (words[0] & 0xffc003e0u) != 0x6d8003e0u) return false;
    const unsigned bytes = single ? 512 - ((words[0] >> 12) & 511) : 8 * (128 - ((words[0] >> 15) & 127));
    if (bytes < 64 || bytes > (single ? 256u : 512u) || bytes % 16) return false;
    const unsigned slots = bytes / 8;
    uint64_t saved = 0, occupied = 0;
    if (single) {
        const auto reg = words[0] & 31u;
        if (reg < 8 || reg > 15) return false;
        saved = 1ull << (reg + 32);
        occupied = 1;
    }
    for (unsigned i = single ? 1 : 0; i < 4; ++i) {
        const auto word = words[i];
        const auto form = word & 0xffc003e0u;
        const bool fp = i == 0 || form == 0x6d0003e0u;
        if (!fp && form != 0xa90003e0u) return false;
        const auto index = i == 0 ? 0u : (word >> 15) & 127u;
        if (single && (!fp || index != 2 * i - 1)) return false;
        if (index + 2 > slots || (!single && index % 2) || (occupied & (3ull << index))) return false;
        occupied |= 3ull << index;
        for (auto reg : {word & 31u, (word >> 10) & 31u}) {
            if (fp ? reg < 8 || reg > 15 : reg < 19 || reg > 30) return false;
            const auto bit = 1ull << (reg + (fp ? 32 : 0));
            if (saved & bit) return false;
            saved |= bit;
        }
    }
    return true;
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
