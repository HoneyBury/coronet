// SPDX-License-Identifier: MIT
#pragma once

#include <memory>
#include <set>
#include <utility>
#include <vector>

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"
#include "coronet/base/timestamp.hpp"
#include "coronet/timer/timer.hpp"
#include "coronet/timer/timer_id.hpp"

namespace coronet::event { class Channel; class EventLoop; }

namespace coronet::timer {

/// Single-loop timer manager backed by timerfd(7).
///
/// All public methods are thread-safe in the sense that they may be called
/// from foreign threads — internally they hop back onto the owning
/// EventLoop via run_in_loop().
class TimerQueue : public base::Noncopyable {
public:
    explicit TimerQueue(event::EventLoop* loop);
    ~TimerQueue();

    /// Add a new timer. Returns an opaque id suitable for cancel().
    TimerId add(TimerCallback cb, Timestamp when, Timer::Interval interval);

    /// Cancel a previously added timer (no-op if already fired).
    void cancel(TimerId id);

private:
    using Entry        = std::pair<Timestamp, Timer*>;
    using TimerSet     = std::set<Entry>;
    using ActiveEntry  = std::pair<Timer*, std::int64_t>;
    using ActiveSet    = std::set<ActiveEntry>;

    void add_in_loop(Timer* timer);
    void cancel_in_loop(TimerId id);
    void handle_read();

    std::vector<Entry> expired(Timestamp now);
    void               reset(const std::vector<Entry>& expired, Timestamp now);
    bool               insert(Timer* timer);

    event::EventLoop*                loop_;
    int                              timerfd_{-1};
    std::unique_ptr<event::Channel>  timerfd_channel_;
    TimerSet                         timers_;
    ActiveSet                        active_timers_;
    ActiveSet                        cancelling_;
    bool                             calling_expired_timers_{false};
};

}  // namespace coronet::timer
