// SPDX-License-Identifier: MIT
#pragma once

#include <atomic>
#include <chrono>
#include <utility>

#include "coronet/base/macros.hpp"
#include "coronet/base/timestamp.hpp"
#include "coronet/base/types.hpp"

namespace coronet::timer {

/// One-shot or periodic timer. Created and owned by TimerQueue.
class Timer {
public:
    using Callback = TimerCallback;
    using Interval = std::chrono::microseconds;

    Timer(Callback cb, Timestamp when, Interval interval)
        : cb_{std::move(cb)},
          expiration_{when},
          interval_{interval},
          repeat_{interval.count() > 0},
          sequence_{s_seq_.fetch_add(1, std::memory_order_relaxed)} {}

    CORONET_DISALLOW_COPY(Timer)

    void run() const { if (cb_) cb_(); }

    [[nodiscard]] Timestamp    expiration() const noexcept { return expiration_; }
    [[nodiscard]] bool         repeat()     const noexcept { return repeat_;     }
    [[nodiscard]] std::int64_t sequence()   const noexcept { return sequence_;   }

    void restart(Timestamp now) {
        if (repeat_) {
            expiration_ = now + interval_;
        } else {
            expiration_ = Timestamp::invalid();
        }
    }

private:
    Callback     cb_;
    Timestamp    expiration_;
    Interval     interval_;
    bool         repeat_;
    std::int64_t sequence_;

    inline static std::atomic<std::int64_t> s_seq_{0};
};

}  // namespace coronet::timer
