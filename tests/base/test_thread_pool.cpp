// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <future>
#include <vector>

#include "coronet/base/thread_pool.hpp"

using coronet::base::ThreadPool;

TEST(ThreadPool, ExecutesSubmittedTasks) {
    ThreadPool pool("tp");
    pool.start(4);

    std::atomic<int> counter{0};
    std::vector<std::future<void>> futs;
    for (int i = 0; i < 100; ++i) {
        futs.push_back(pool.submit([&] { counter.fetch_add(1, std::memory_order_relaxed); }));
    }
    for (auto& f : futs) f.wait();
    EXPECT_EQ(counter.load(), 100);
}

TEST(ThreadPool, PropagatesReturnValues) {
    ThreadPool pool("rv");
    pool.start(2);
    auto fut = pool.submit([](int a, int b) { return a + b; }, 7, 35);
    EXPECT_EQ(fut.get(), 42);
}

TEST(ThreadPool, StopJoinsAllWorkers) {
    ThreadPool pool("join");
    pool.start(3);
    EXPECT_EQ(pool.size(), 3u);
    pool.stop();
    EXPECT_EQ(pool.size(), 0u);
}
