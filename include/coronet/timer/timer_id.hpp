// SPDX-License-Identifier: MIT
#pragma once

#include <compare>
#include <cstdint>

namespace coronet::timer {

class Timer;

/// Opaque identifier for a registered timer. Safe to copy/compare.
class TimerId {
public:
    constexpr TimerId() noexcept = default;
    constexpr TimerId(Timer* t, std::int64_t seq) noexcept : timer_{t}, seq_{seq} {}

    [[nodiscard]] constexpr Timer*       timer()    const noexcept { return timer_; }
    [[nodiscard]] constexpr std::int64_t sequence() const noexcept { return seq_;   }

    auto operator<=>(const TimerId&) const = default;

private:
    Timer*       timer_{nullptr};
    std::int64_t seq_{0};
};

}  // namespace coronet::timer
