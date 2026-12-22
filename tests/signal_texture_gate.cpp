#include "signal_cadence.hpp"
#include "signal_texture_gate.hpp"

#include <cassert>
#include <chrono>
#include <thread>

using gate_type = signal_timing::texture_frame_gate;
using publish_result = gate_type::publish_result;
using clock_type = std::chrono::steady_clock;

static void simulate(int game_fps, int producer_fps, int configured_fps, int expected, bool gated) {
    gate_type gate;
    gate.reset(gated);
    signal_timing::frame_cadence cadence;
    const auto start = clock_type::time_point{} + std::chrono::seconds(1);
    int submitted = 0;
    for (int tick = 0; tick < game_fps; ++tick) {
        const auto now = start + std::chrono::nanoseconds(1'000'000'000LL * tick / game_fps);
        if (gated && tick % (game_fps / producer_fps) == 0) assert(gate.publish() == publish_result::fresh);
        const auto frame = gate.snapshot();
        if (!gate_type::may_capture(frame) || !cadence.due(now, configured_fps)) continue;
        cadence.advance(now, configured_fps);
        if (gated) assert(gate.consumed(frame));
        ++submitted;
    }
    assert(submitted == expected);
}

int main() {
    gate_type gate;
    assert(gate_type::may_capture(gate.snapshot()));
    assert(gate.publish() == publish_result::inactive);

    gate.reset(true);
    assert(gate_type::gated(gate.snapshot()));
    assert(!gate_type::may_capture(gate.snapshot()));
    assert(gate.publish() == publish_result::fresh);
    auto previous = gate.snapshot();
    std::thread producer([&] { assert(gate.publish() == publish_result::coalesced); });
    producer.join();
    assert(!gate.consumed(previous));
    assert(gate_type::pending(gate.snapshot()));
    assert(gate.consumed(gate.snapshot()));
    assert(!gate_type::may_capture(gate.snapshot()));

    assert(gate.publish() == publish_result::fresh);
    previous = gate.snapshot();
    gate.reset(false);
    assert(gate_type::may_capture(gate.snapshot()));
    assert(gate.publish() == publish_result::inactive);
    gate.reset(true);
    assert(!gate_type::may_capture(gate.snapshot()));
    assert(gate.publish() == publish_result::fresh);
    assert(!gate.consumed(previous));
    assert(gate.consumed(gate.snapshot()));
    assert(!gate_type::may_capture(gate.snapshot()));

    simulate(60, 30, 60, 30, true);
    simulate(60, 15, 60, 15, true);
    simulate(120, 60, 60, 60, true);
    simulate(60, 30, 60, 60, false);
}
