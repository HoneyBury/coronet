// SPDX-License-Identifier: MIT
//
// EventLoop-bound awaitables — the glue between C++20 coroutines and
// coronet's reactor.
//
// All awaitables resume on the target EventLoop's I/O thread. The
// typical consumer is a detached coroutine spawned via spawn_on_loop().
//
#pragma once

#include <chrono>
#include <coroutine>
#include <memory>
#include <utility>

#include "coronet/base/macros.hpp"
#include "coronet/base/types.hpp"
#include "coronet/event/channel.hpp"
#include "coronet/event/event_loop.hpp"

namespace coronet::coro {

// ---------------------------------------------------------------------
//  resume_on_loop(EventLoop&)
//
//  Ensures the continuation runs on the given loop's thread. If we are
//  already on the loop thread, this is a no-op (await_ready → true).
// ---------------------------------------------------------------------
class ResumeOnLoop {
public:
    explicit ResumeOnLoop(event::EventLoop& loop) noexcept : loop_{&loop} {}

    [[nodiscard]] bool await_ready() const noexcept {
        return loop_->is_in_loop_thread();
    }
    void await_suspend(std::coroutine_handle<> h) const {
        loop_->queue_in_loop([h] { h.resume(); });
    }
    void await_resume() const noexcept {}

private:
    event::EventLoop* loop_;
};

inline ResumeOnLoop resume_on_loop(event::EventLoop& loop) noexcept {
    return ResumeOnLoop{loop};
}

// ---------------------------------------------------------------------
//  sleep_for(EventLoop&, duration) / sleep_until(EventLoop&, timestamp)
//
//  Suspends the coroutine and resumes it on the loop thread after the
//  specified delay. Internally dispatches to TimerQueue.
// ---------------------------------------------------------------------
class SleepAwaitable {
public:
    SleepAwaitable(event::EventLoop& loop, Timestamp when) noexcept
        : loop_{&loop}, when_{when} {}

    [[nodiscard]] bool await_ready() const noexcept {
        return when_ <= Timestamp::now();
    }
    void await_suspend(std::coroutine_handle<> h) {
        loop_->run_at(when_, [h] { h.resume(); });
    }
    void await_resume() const noexcept {}

private:
    event::EventLoop* loop_;
    Timestamp         when_;
};

inline SleepAwaitable sleep_until(event::EventLoop& loop, Timestamp when) noexcept {
    return SleepAwaitable{loop, when};
}

template <class Rep, class Period>
inline SleepAwaitable sleep_for(event::EventLoop& loop,
                                std::chrono::duration<Rep, Period> d) noexcept {
    return SleepAwaitable{
        loop, Timestamp::now() + std::chrono::duration_cast<std::chrono::microseconds>(d)};
}

// ---------------------------------------------------------------------
//  fd_readable(EventLoop&, int fd) / fd_writable(...)
//
//  Installs a single-shot Channel on `fd` and resumes the coroutine on
//  the next I/O event. Destroying the channel is deferred via
//  queue_in_loop so that Channel::handle_event cannot be re-entered
//  while the coroutine is resuming.
// ---------------------------------------------------------------------
namespace detail {

template <bool WantRead>
class FdEventAwaitable {
public:
    FdEventAwaitable(event::EventLoop& loop, int fd) noexcept
        : loop_{&loop}, fd_{fd} {}

    FdEventAwaitable(const FdEventAwaitable&)            = delete;
    FdEventAwaitable& operator=(const FdEventAwaitable&) = delete;

    [[nodiscard]] bool await_ready() const noexcept { return false; }

    void await_suspend(std::coroutine_handle<> h) {
        loop_->assert_in_loop_thread();
        channel_ = std::make_unique<event::Channel>(loop_, fd_);

        // `fired_` guards against Channel::handle_event invoking several
        // callbacks (e.g. read_cb + close_cb) for the same revents cycle.
        auto fire = [this, h]() {
            if (fired_) return;
            fired_ = true;
            // Defer resume + channel teardown out of the current
            // handle_event() frame to keep lifetimes sane.
            loop_->queue_in_loop([this, h] {
                channel_->disable_all();
                channel_->remove();
                h.resume();
            });
        };

        // Install error/close callbacks too so the coroutine is resumed
        // on peer-close or socket errors instead of hanging forever.
        channel_->set_close_callback(fire);
        channel_->set_error_callback(fire);

        if constexpr (WantRead) {
            channel_->set_read_callback([fire](Timestamp) { fire(); });
            channel_->enable_reading();
        } else {
            channel_->set_write_callback(fire);
            channel_->enable_writing();
        }
    }

    void await_resume() const noexcept {}

private:
    event::EventLoop*                loop_;
    int                              fd_;
    bool                             fired_{false};
    std::unique_ptr<event::Channel>  channel_;
};

}  // namespace detail

using ReadAwaitable  = detail::FdEventAwaitable<true>;
using WriteAwaitable = detail::FdEventAwaitable<false>;

inline ReadAwaitable fd_readable(event::EventLoop& loop, int fd) noexcept {
    return ReadAwaitable{loop, fd};
}
inline WriteAwaitable fd_writable(event::EventLoop& loop, int fd) noexcept {
    return WriteAwaitable{loop, fd};
}

}  // namespace coronet::coro
