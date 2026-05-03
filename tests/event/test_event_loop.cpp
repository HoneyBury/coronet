// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "coronet/event/event_loop.hpp"

using coronet::event::EventLoop;

TEST(EventLoop, CurrentOnForeignThreadIsNull) {
    EXPECT_EQ(EventLoop::current(), nullptr);
}

TEST(EventLoop, QueueInLoopExecutesFromForeignThread) {
    // Canonical pattern: the loop is created AND run on the same (I/O) thread.
    std::atomic<bool>           executed{false};
    std::atomic<EventLoop*>     loop_ptr{nullptr};
    std::mutex                  m;
    std::condition_variable     cv;

    std::thread io([&] {
        EventLoop loop;
        loop_ptr.store(&loop);
        cv.notify_one();
        loop.loop();
    });

    // Wait until the I/O thread has published its EventLoop pointer.
    {
        std::unique_lock<std::mutex> lk(m);
        cv.wait_for(lk, std::chrono::seconds(1),
                    [&] { return loop_ptr.load() != nullptr; });
    }
    ASSERT_NE(loop_ptr.load(), nullptr);

    loop_ptr.load()->queue_in_loop([&] { executed = true; });
    for (int i = 0; i < 100 && !executed; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    loop_ptr.load()->quit();
    io.join();
    EXPECT_TRUE(executed.load());
}

TEST(EventLoop, QuitFromLoopThreadStops) {
    std::atomic<bool> ran{false};
    std::thread io([&] {
        EventLoop loop;
        loop.queue_in_loop([&] {
            ran = true;
            loop.quit();
        });
        loop.loop();
    });
    io.join();
    EXPECT_TRUE(ran.load());
}
