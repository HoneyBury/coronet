// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include <chrono>
#include <thread>

#include "coronet/base/timestamp.hpp"

using coronet::Timestamp;

TEST(Timestamp, DefaultIsInvalid) {
    Timestamp t;
    EXPECT_FALSE(t.valid());
    EXPECT_EQ(t.micros_since_epoch(), 0);
    EXPECT_EQ(t.to_string(), "<invalid-timestamp>");
}

TEST(Timestamp, NowIsMonotonicOverSleep) {
    const auto before = Timestamp::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const auto after  = Timestamp::now();
    EXPECT_GT(after, before);
    EXPECT_GT(after - before, 1'000);  // ≥ 1 ms
}

TEST(Timestamp, AddDuration) {
    const auto t0 = Timestamp::now();
    const auto t1 = t0 + std::chrono::milliseconds(500);
    EXPECT_EQ(t1 - t0, 500'000);
}

TEST(Timestamp, ToStringShape) {
    const auto t = Timestamp::now();
    const auto s = t.to_string();
    EXPECT_EQ(s.size(), 26u);   // YYYY-MM-DD HH:MM:SS.uuuuuu
    EXPECT_EQ(s[4],  '-');
    EXPECT_EQ(s[7],  '-');
    EXPECT_EQ(s[10], ' ');
    EXPECT_EQ(s[13], ':');
}
