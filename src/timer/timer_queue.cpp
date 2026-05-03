// SPDX-License-Identifier: MIT
//
// Full TimerQueue implementation — timerfd(7) + ordered set.
//
// Invariants maintained on the owning EventLoop's thread:
//   * timers_         : (expiration, Timer*)             keyed by expiration
//   * active_timers_  : (Timer*, sequence)               keyed by pointer identity
//   * cancelling_     : subset of active_timers_ cancelled **during** callback
//                       dispatch (so restart() on a repeating timer is skipped).
//
// Ownership: Timer objects are owned by the queue. They are deleted either
// in expired()->reset() when a one-shot fires, or in cancel_in_loop().
//
#include "coronet/timer/timer_queue.hpp"

#include <errno.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iterator>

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

/// Compute "relative" itimerspec (`0` interval, `it_value` = when - now).
/// timerfd_settime with flags=0 treats it_value as a relative delay.
struct ::itimerspec how_much_time_from_now(Timestamp when) {
    auto micros = when.micros_since_epoch() - Timestamp::now().micros_since_epoch();
    if (micros < 100) {
        // Guarantee a non-zero tv_nsec; 0 would disarm the timer.
        micros = 100;
    }
    struct ::itimerspec its{};
    its.it_value.tv_sec  = micros / 1'000'000;
    its.it_value.tv_nsec = (micros % 1'000'000) * 1'000;
    return its;
}

void reset_timerfd(int fd, Timestamp when) {
    struct ::itimerspec new_val = how_much_time_from_now(when);
    struct ::itimerspec old_val{};
    if (::timerfd_settime(fd, /*flags*/ 0, &new_val, &old_val) < 0) {
        CORONET_ERROR("timerfd_settime: {}", std::strerror(errno));
    }
}

void read_timerfd(int fd) {
    std::uint64_t exp = 0;
    const ssize_t n   = ::read(fd, &exp, sizeof(exp));
    if (n != sizeof(exp)) {
        CORONET_WARN("timerfd read returned {} bytes: {}", n,
                     n < 0 ? std::strerror(errno) : "short read");
    }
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
    // The owning EventLoop has already quit; channel bookkeeping would
    // re-enter the Poller on whatever thread runs this destructor, which
    // may not be the loop's thread. Skip it — the Channel's destructor is
    // default and the Poller is being destroyed next in the owning loop's
    // teardown sequence.
    if (timerfd_ >= 0) {
        ::close(timerfd_);
        timerfd_ = -1;
    }
    for (const auto& [_, t] : timers_) delete t;
    timers_.clear();
    active_timers_.clear();
}

TimerId TimerQueue::add(TimerCallback cb, Timestamp when, Timer::Interval interval) {
    auto* timer = new Timer(std::move(cb), when, interval);
    // Snapshot the sequence BEFORE publishing the Timer* to the loop
    // thread — once the functor is queued, the loop may fire & delete
    // the timer at any moment, so reading `timer->sequence()` afterwards
    // is a use-after-free / data race (TSan confirms).
    const auto seq = timer->sequence();
    loop_->run_in_loop([this, timer] { add_in_loop(timer); });
    return {timer, seq};
}

void TimerQueue::cancel(TimerId id) {
    loop_->run_in_loop([this, id] { cancel_in_loop(id); });
}

void TimerQueue::add_in_loop(Timer* timer) {
    loop_->assert_in_loop_thread();
    const bool earliest_changed = insert(timer);
    if (earliest_changed) {
        reset_timerfd(timerfd_, timer->expiration());
    }
}

bool TimerQueue::insert(Timer* timer) {
    loop_->assert_in_loop_thread();
    bool            earliest_changed = false;
    const Timestamp when             = timer->expiration();

    if (auto it = timers_.begin(); it == timers_.end() || when < it->first) {
        earliest_changed = true;
    }

    timers_.emplace(when, timer);
    active_timers_.emplace(timer, timer->sequence());
    return earliest_changed;
}

std::vector<TimerQueue::Entry> TimerQueue::expired(Timestamp now) {
    loop_->assert_in_loop_thread();
    std::vector<Entry> fired;

    // Sentinel: (now, highest-possible pointer) — strictly greater than any
    // legitimate entry with the same expiration, so lower_bound points to
    // the first non-expired entry.
    const Entry sentinel{now, reinterpret_cast<Timer*>(UINTPTR_MAX)};
    const auto  end_it = timers_.lower_bound(sentinel);

    std::copy(timers_.begin(), end_it, std::back_inserter(fired));
    timers_.erase(timers_.begin(), end_it);

    for (const auto& e : fired) {
        active_timers_.erase({e.second, e.second->sequence()});
    }
    return fired;
}

void TimerQueue::handle_read() {
    loop_->assert_in_loop_thread();
    const auto now = Timestamp::now();
    read_timerfd(timerfd_);

    auto fired = expired(now);

    calling_expired_timers_ = true;
    cancelling_.clear();
    for (const auto& e : fired) {
        e.second->run();
    }
    calling_expired_timers_ = false;

    reset(fired, now);
}

void TimerQueue::reset(const std::vector<Entry>& fired, Timestamp now) {
    loop_->assert_in_loop_thread();

    for (const auto& e : fired) {
        const ActiveEntry ae{e.second, e.second->sequence()};
        if (e.second->repeat() && cancelling_.find(ae) == cancelling_.end()) {
            e.second->restart(now);
            insert(e.second);
        } else {
            delete e.second;
        }
    }

    Timestamp next_expire;
    if (!timers_.empty()) {
        next_expire = timers_.begin()->second->expiration();
    }
    if (next_expire.valid()) {
        reset_timerfd(timerfd_, next_expire);
    }
}

void TimerQueue::cancel_in_loop(TimerId id) {
    loop_->assert_in_loop_thread();
    const ActiveEntry ae{id.timer(), id.sequence()};
    if (auto it = active_timers_.find(ae); it != active_timers_.end()) {
        // Found among pending timers: erase from both indices and delete.
        timers_.erase({it->first->expiration(), it->first});
        delete it->first;
        active_timers_.erase(it);
    } else if (calling_expired_timers_) {
        // Timer is currently executing its callback — mark it so reset()
        // knows not to re-insert a repeating timer.
        cancelling_.insert(ae);
    }
    // else: already fired and not repeating; nothing to do.
}

}  // namespace coronet::timer
