// SPDX-License-Identifier: MIT
//
// Tests for coronet::coro awaitables:
//   - sleep_for  : TimerQueue-backed delay
//   - resume_on_loop : trampolines the coroutine to the loop thread
//   - fd_readable / fd_writable : one-shot Channel awaitable
//
#include <gtest/gtest.h>

#include <sys/eventfd.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

#include "coronet/coro/awaitable.hpp"
#include "coronet/coro/spawn.hpp"
#include "coronet/coro/task.hpp"
#include "coronet/event/event_loop.hpp"

using coronet::event::EventLoop;
using coronet::coro::Task;
using namespace std::chrono_literals;

namespace {

struct LoopFx {
    LoopFx() {
        thread = std::thread([this] {
            EventLoop l;
            {
                std::lock_guard<std::mutex> lk(m);
                loop = &l;
            }
            cv.notify_one();
            l.loop();
        });
        std::unique_lock<std::mutex> lk(m);
        cv.wait_for(lk, 2s, [&] { return loop != nullptr; });
    }
    ~LoopFx() {
        if (loop) loop->quit();
        if (thread.joinable()) thread.join();
    }
    EventLoop*              loop{nullptr};
    std::thread             thread;
    std::mutex              m;
    std::condition_variable cv;
};

}  // namespace

TEST(CoroSleepFor, ResumesAfterDelay) {
    LoopFx fx;
    ASSERT_NE(fx.loop, nullptr);

    std::atomic<bool> ok{false};
    const auto        t0 = std::chrono::steady_clock::now();

    coronet::coro::spawn_on_loop(*fx.loop, [](EventLoop* l, std::atomic<bool>* flag) -> Task<> {
        co_await coronet::coro::sleep_for(*l, 40ms);
        flag->store(true);
    }(fx.loop, &ok));

    std::this_thread::sleep_for(200ms);
    EXPECT_TRUE(ok.load());
    const auto elapsed = std::chrono::steady_clock::now() - t0;
    EXPECT_GE(elapsed, 30ms);
}

TEST(CoroResumeOnLoop, NoopWhenOnLoopThread) {
    LoopFx fx;
    ASSERT_NE(fx.loop, nullptr);

    std::atomic<std::thread::id> observed{};
    std::atomic<bool>            done{false};

    coronet::coro::spawn_on_loop(*fx.loop,
        [](EventLoop* l, std::atomic<std::thread::id>* out,
           std::atomic<bool>* done_flag) -> Task<> {
            co_await coronet::coro::resume_on_loop(*l);
            out->store(std::this_thread::get_id());
            done_flag->store(true);
        }(fx.loop, &observed, &done));

    for (int i = 0; i < 200 && !done.load(); ++i) std::this_thread::sleep_for(5ms);
    ASSERT_TRUE(done.load());
    EXPECT_NE(observed.load(), std::thread::id{});
    EXPECT_NE(observed.load(), std::this_thread::get_id());  // not main
}

TEST(CoroFdReadable, ResumesWhenEventFdSignalled) {
    LoopFx fx;
    ASSERT_NE(fx.loop, nullptr);

    const int efd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    ASSERT_GE(efd, 0);

    std::atomic<std::uint64_t> got{0};

    coronet::coro::spawn_on_loop(*fx.loop,
        [](EventLoop* l, int fd, std::atomic<std::uint64_t>* sink) -> Task<> {
            co_await coronet::coro::fd_readable(*l, fd);
            std::uint64_t v = 0;
            const auto n = ::read(fd, &v, sizeof(v));
            if (n == static_cast<ssize_t>(sizeof(v))) {
                sink->store(v);
            }
        }(fx.loop, efd, &got));

    std::this_thread::sleep_for(30ms);
    const std::uint64_t one = 42;
    const auto wn = ::write(efd, &one, sizeof(one));
    ASSERT_EQ(wn, static_cast<ssize_t>(sizeof(one)));

    std::this_thread::sleep_for(60ms);
    EXPECT_EQ(got.load(), 42u);
    ::close(efd);
}
