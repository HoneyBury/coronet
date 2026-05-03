// SPDX-License-Identifier: MIT
//
// Skeleton implementation — timerfd_create(2) is wired up; the full
// insert/expire bookkeeping is left as follow-up work (see TODO in
// docs/DEVELOPMENT_PLAN.md §"Milestone: Timers"). The current stubs keep
// the library linkable and preserve the public API surface.
//
#include "coronet/timer/timer_queue.hpp"

#include <errno.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <cstring>

#include "coronet/event/channel.hpp"
#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"

namespace coronet::timer {

namespace {

int create_timerfd() {
    const int fd = ::timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (fd < 0) {
        CORONET_CRITICAL("timerfd_create() failed: {}", std::strerror(errno));
    }
    return fd;
}

}  // namespace

TimerQueue::TimerQueue(event::EventLoop* loop)
    : loop_{loop},
      timerfd_{create_timerfd()},
      timerfd_channel_{std::make_unique<event::Channel>(loop, timerfd_)} {
    timerfd_channel_->set_read_callback([this](Timestamp) { handle_read(); });
    timerfd_channel_->enable_reading();
}

TimerQueue::~TimerQueue() {
    timerfd_channel_->disable_all();
    timerfd_channel_->remove();
    if (timerfd_ >= 0) ::close(timerfd_);
    for (const auto& [_, t] : timers_) delete t;
}

TimerId TimerQueue::add(TimerCallback cb, Timestamp when, Timer::Interval interval) {
    auto* timer = new Timer(std::move(cb), when, interval);
    loop_->run_in_loop([this, timer] { add_in_loop(timer); });
    return {timer, timer->sequence()};
}

void TimerQueue::cancel(TimerId id) {
    loop_->run_in_loop([this, id] { cancel_in_loop(id); });
}

void TimerQueue::add_in_loop(Timer* timer) {
    loop_->assert_in_loop_thread();
    // Full implementation will call insert() and, if necessary,
    // reset_timerfd() to advance the kernel-side expiration.
    (void)insert(timer);
}

void TimerQueue::cancel_in_loop(TimerId /*id*/) {
    loop_->assert_in_loop_thread();
    // TODO(coronet): wire up active_timers_ / cancelling_ bookkeeping.
}

void TimerQueue::handle_read() {
    loop_->assert_in_loop_thread();
    std::uint64_t exp = 0;
    const ssize_t n   = ::read(timerfd_, &exp, sizeof(exp));
    if (n != sizeof(exp)) {
        CORONET_ERROR("timerfd read returned {} bytes: {}", n, std::strerror(errno));
    }
    // TODO(coronet): dispatch expired() timers here.
}

std::vector<TimerQueue::Entry> TimerQueue::expired(Timestamp /*now*/) { return {}; }
void TimerQueue::reset(const std::vector<Entry>& /*expired*/, Timestamp /*now*/) {}
bool TimerQueue::insert(Timer* /*timer*/) { return false; }

}  // namespace coronet::timer
