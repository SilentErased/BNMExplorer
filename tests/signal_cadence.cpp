#include "signal_cadence.hpp"
#include <cassert>
#include <chrono>

using clock_type = std::chrono::steady_clock;
using namespace std::chrono_literals;

static void simulate(int target, int refresh, int expected) {
    signal_timing::frame_cadence cadence;
    const auto start = clock_type::time_point{} + 1s;
    int sampled = 0;
    for (int i = 0; i < refresh; ++i) {
        const auto time = start + std::chrono::nanoseconds(1'000'000'000LL * i / refresh)
            - (i % 2 ? 600us : 0us);
        if (!cadence.due(time, target)) continue;
        cadence.advance(time, target);
        ++sampled;
        assert(!cadence.due(time + 4ms, target));
    }
    assert(sampled == expected);
    assert(cadence.due(start + 4s, target));
    cadence.advance(start + 4s, target);
    assert(!cadence.due(start + 4s + 1ms, target));
    cadence.reset();
    assert(cadence.due(start + 4s + 1ms, target));
}

static void test_v60_interval() {
    signal_timing::minimum_frame_interval legacy;
    const auto now = clock_type::time_point{} + 1s;
    assert(legacy.due(now, 60));
    legacy.advance(now);
    assert(!legacy.due(now + 16665us, 60));
    assert(legacy.due(now + 16666us, 60));
    legacy.advance(now + 17ms);
    assert(!legacy.due(now + 33ms, 60));
    assert(legacy.due(now + 34ms, 60));
    legacy.reset();
    assert(legacy.due(now + 18ms, 60));
}

int main() {
    test_v60_interval();
    simulate(60, 60, 60);
    simulate(30, 60, 30);
    simulate(60, 30, 30);
    simulate(60, 120, 60);
}
