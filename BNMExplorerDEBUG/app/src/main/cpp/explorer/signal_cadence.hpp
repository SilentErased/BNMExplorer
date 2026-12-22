#pragma once

#include <algorithm>
#include <chrono>

namespace signal_timing {

class minimum_frame_interval {
    using clock = std::chrono::steady_clock;
    clock::time_point last_{};

public:
    bool due(clock::time_point now, int fps) const {
        const auto interval = std::chrono::microseconds(1'000'000 / std::max(1, fps));
        return last_ == clock::time_point{} || now - last_ >= interval;
    }

    void advance(clock::time_point now) {
        last_ = now;
    }

    void reset() {
        last_ = {};
    }
};

class frame_cadence {
    using clock = std::chrono::steady_clock;
    clock::time_point next_{};
    bool scheduled_ = false;

    static auto step(int fps) {
        return std::chrono::nanoseconds(1'000'000'000 / std::clamp(fps, 1, 240));
    }

    static auto slack(std::chrono::nanoseconds interval) {
        return std::min(std::chrono::nanoseconds(2'000'000), interval / 10);
    }

public:
    bool due(clock::time_point now, int fps) const {
        return !scheduled_ || now + slack(step(fps)) >= next_;
    }

    void advance(clock::time_point now, int fps) {
        const auto interval = step(fps);
        if (!scheduled_) {
            next_ = now + interval;
            scheduled_ = true;
        } else {
            const auto time = now + slack(interval);
            if (time >= next_) next_ += interval * ((time - next_) / interval + 1);
        }
    }

    void reset() {
        scheduled_ = false;
    }
};

}
