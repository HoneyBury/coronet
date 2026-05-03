// SPDX-License-Identifier: MIT
#include "coronet/base/timestamp.hpp"

#include <array>
#include <chrono>
#include <ctime>

#include <fmt/format.h>

namespace coronet {

Timestamp Timestamp::now() noexcept {
    using namespace std::chrono;
    const auto us = duration_cast<microseconds>(Clock::now().time_since_epoch()).count();
    return Timestamp{static_cast<i64>(us)};
}

std::string Timestamp::to_string() const {
    if (!valid()) {
        return "<invalid-timestamp>";
    }

    const auto    seconds     = static_cast<std::time_t>(micros_ / 1'000'000);
    const auto    micros_part = static_cast<i64>(micros_ % 1'000'000);
    std::tm       tm_buf{};
    ::localtime_r(&seconds, &tm_buf);

    return fmt::format(
        "{:04d}-{:02d}-{:02d} {:02d}:{:02d}:{:02d}.{:06d}",
        tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday,
        tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec, micros_part);
}

}  // namespace coronet
