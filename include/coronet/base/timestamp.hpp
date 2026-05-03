// SPDX-License-Identifier: MIT
#pragma once

#include <chrono>
#include <compare>
#include <string>

#include "coronet/base/types.hpp"

namespace coronet {

/// High-resolution wall-clock timestamp (microseconds since epoch).
/// Trivially copyable, comparable and orderable.
class Timestamp {
public:
    using Clock = std::chrono::system_clock;

    constexpr Timestamp() noexcept = default;
    explicit constexpr Timestamp(i64 micros_since_epoch) noexcept
        : micros_{micros_since_epoch} {}

    /// Returns the current wall-clock time.
    [[nodiscard]] static Timestamp now() noexcept;

    /// An invalid / sentinel timestamp.
    [[nodiscard]] static constexpr Timestamp invalid() noexcept { return Timestamp{0}; }

    [[nodiscard]] constexpr i64  micros_since_epoch() const noexcept { return micros_; }
    [[nodiscard]] constexpr bool valid()              const noexcept { return micros_ > 0; }

    /// Human-readable "YYYY-MM-DD HH:MM:SS.uuuuuu" representation.
    [[nodiscard]] std::string to_string() const;

    auto operator<=>(const Timestamp&) const = default;

    /// Add a std::chrono::duration to produce a new Timestamp.
    template <class Rep, class Period>
    [[nodiscard]] constexpr Timestamp
    operator+(const std::chrono::duration<Rep, Period>& d) const noexcept {
        using namespace std::chrono;
        return Timestamp{micros_ + duration_cast<microseconds>(d).count()};
    }

    [[nodiscard]] constexpr i64 operator-(const Timestamp& rhs) const noexcept {
        return micros_ - rhs.micros_;
    }

private:
    i64 micros_{0};
};

}  // namespace coronet
