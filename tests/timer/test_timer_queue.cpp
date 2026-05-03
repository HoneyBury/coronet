// SPDX-License-Identifier: MIT
//
// Unit tests for timer::TimerQueue via the EventLoop facade
// (run_after / run_every / cancel).
//
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

#include "coronet/event/event_loop.hpp"

using coronet::event::EventLoop;
using namespace std::chrono_literals;

namespace {

/// Helper that runs the given body on a dedicated I/O thread and gives
/// the test code a stable EventLoop* to interact with.
struct LoopFixture {
    LoopFixture() {
        thread = std::thread([this] {
            EventLoop loop;
            {
                std::lock_guard<std::mutex> lk(m);
                loop_ptr = &loop;
            }
            cv.notify_one();
            loop.loop();
        });

        std::unique_lock<std::mutex> lk(m);
        cv.wait_for(lk, std::chrono::seconds(2),
                    [&] { return loop_ptr != nullptr; });
    }

    ~LoopFixture() {
        if (loop_ptr) {
            loop_ptr->quit();
        }
        if (thread.joinable()) thread.join();
    }

    EventLoop*              loop_ptr{nullptr};
    std::thread             thread;
    std::mutex              m;
    std::condition_variable cv;
};

}  // namespace

TEST(TimerQueue, RunAfterFiresOnce) {
    LoopFixture fx;
    ASSERT_NE(fx.loop_ptr, nullptr);

    std::atomic<int> fired{0};
    fx.loop_ptr->run_after(30ms, [&] { fired.fetch_add(1); });

    std::this_thread::sleep_for(150ms);
    EXPECT_EQ(fired.load(), 1);
}

TEST(TimerQueue, RunEveryFiresRepeatedly) {
    LoopFixture fx;
    ASSERT_NE(fx.loop_ptr, nullptr);

    std::atomic<int> fired{0};
    auto id = fx.loop_ptr->run_every(20ms, [&] { fired.fetch_add(1); });

    std::this_thread::sleep_for(130ms);
    fx.loop_ptr->cancel(id);

    const int observed = fired.load();
    EXPECT_GE(observed, 4);
    EXPECT_LE(observed, 8);

    std::this_thread::sleep_for(80ms);
    EXPECT_EQ(fired.load(), observed);  // no firings after cancel
}

TEST(TimerQueue, CancelBeforeFire) {
    LoopFixture fx;
    ASSERT_NE(fx.loop_ptr, nullptr);

    std::atomic<int> fired{0};
    auto id = fx.loop_ptr->run_after(80ms, [&] { fired.fetch_add(1); });
    fx.loop_ptr->cancel(id);

    std::this_thread::sleep_for(200ms);
    EXPECT_EQ(fired.load(), 0);
}

TEST(TimerQueue, MultipleTimersOrdered) {
    LoopFixture fx;
    ASSERT_NE(fx.loop_ptr, nullptr);

    std::mutex          mut;
    std::vector<int>    order;

    fx.loop_ptr->run_after(60ms, [&] {
        std::lock_guard<std::mutex> lk(mut);
        order.push_back(2);
    });
    fx.loop_ptr->run_after(20ms, [&] {
        std::lock_guard<std::mutex> lk(mut);
        order.push_back(0);
    });
    fx.loop_ptr->run_after(40ms, [&] {
        std::lock_guard<std::mutex> lk(mut);
        order.push_back(1);
    });

    std::this_thread::sleep_for(150ms);
    std::lock_guard<std::mutex> lk(mut);
    EXPECT_EQ(order, (std::vector<int>{0, 1, 2}));
}

TEST(TimerQueue, AddFromForeignThread) {
    LoopFixture fx;
    ASSERT_NE(fx.loop_ptr, nullptr);

    std::atomic<bool> fired{false};
    std::thread foreign([&] {
        fx.loop_ptr->run_after(20ms, [&] { fired = true; });
    });
    foreign.join();

    std::this_thread::sleep_for(120ms);
    EXPECT_TRUE(fired.load());
}
