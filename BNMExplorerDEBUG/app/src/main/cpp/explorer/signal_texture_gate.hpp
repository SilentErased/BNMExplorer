#pragma once

#include <atomic>
#include <cstdint>

namespace signal_timing {

class texture_frame_gate {
public:
    using snapshot_type = std::uint64_t;
    enum class publish_result { inactive, fresh, coalesced };

    snapshot_type snapshot() const {
        return value_.load(std::memory_order_acquire);
    }

    static bool gated(snapshot_type value) {
        return (value & gated_bit) != 0;
    }

    static bool pending(snapshot_type value) {
        return (value & pending_bit) != 0;
    }

    static bool may_capture(snapshot_type value) {
        return !gated(value) || pending(value);
    }

    void reset(bool enabled) {
        const auto next_epoch = (snapshot() & epoch_mask) + epoch_step;
        value_.store(next_epoch | (enabled ? gated_bit : 0), std::memory_order_release);
    }

    publish_result publish() {
        auto expected = snapshot();
        const auto epoch = expected & epoch_mask;
        while (gated(expected) && (expected & epoch_mask) == epoch) {
            const auto next_revision = ((expected & revision_mask) + revision_step) & revision_mask;
            const auto next = epoch | next_revision | gated_bit | pending_bit;
            if (value_.compare_exchange_weak(expected, next, std::memory_order_acq_rel, std::memory_order_acquire))
                return pending(expected) ? publish_result::coalesced : publish_result::fresh;
        }
        return publish_result::inactive;
    }

    bool consumed(snapshot_type captured) {
        return pending(captured) && value_.compare_exchange_strong(
            captured, captured & ~pending_bit, std::memory_order_acq_rel, std::memory_order_acquire);
    }

private:
    static constexpr snapshot_type gated_bit = 1;
    static constexpr snapshot_type pending_bit = 2;
    static constexpr snapshot_type revision_step = 4;
    static constexpr snapshot_type revision_mask = 0xFFFFFFFCULL;
    static constexpr snapshot_type epoch_mask = 0xFFFFFFFF00000000ULL;
    static constexpr snapshot_type epoch_step = 0x100000000ULL;

    std::atomic<snapshot_type> value_{0};
};

}
