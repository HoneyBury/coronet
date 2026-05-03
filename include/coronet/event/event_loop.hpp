// SPDX-License-Identifier: MIT
#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"
#include "coronet/base/timestamp.hpp"
#include "coronet/base/types.hpp"
#include "coronet/timer/timer_id.hpp"

namespace coronet::timer { class TimerQueue; }

namespace coronet::event {

class Channel;
class Poller;

/// The heart of coronet. Exactly one EventLoop per thread; each loop owns:
///   * a Poller (epoll)
///   * a wakeup eventfd for cross-thread task dispatch
///   * a pending-functor queue (thread-safe)
///
/// Users typically don't construct EventLoop directly — use EventLoopThread
/// or EventLoopThreadPool.
class EventLoop : public base::Noncopyable {
public:
    using Functor = std::function<void()>;

    EventLoop();
    ~EventLoop();

    /// Run the loop on the calling thread; returns when quit() is called.
    void loop();

    /// Signal the loop to exit. Safe from any thread.
    void quit();

    /// Run @p cb immediately if on loop's thread, otherwise enqueue it.
    void run_in_loop(Functor cb);

    /// Enqueue @p cb to be run on loop's thread (never synchronous).
    void queue_in_loop(Functor cb);

    /// Returns true if the current thread is this loop's I/O thread.
    [[nodiscard]] bool is_in_loop_thread() const noexcept;

    /// Assert the current thread owns this loop (fatal on mismatch).
    void assert_in_loop_thread() const;

    // ---------- timers ----------
    /// Run @p cb once at absolute @p when.
    timer::TimerId run_at(Timestamp when, TimerCallback cb);

    /// Run @p cb once after @p delay. Thin wrapper over run_at().
    timer::TimerId run_after(std::chrono::microseconds delay, TimerCallback cb);

    /// Run @p cb periodically every @p interval until cancelled.
    timer::TimerId run_every(std::chrono::microseconds interval, TimerCallback cb);

    /// Cancel a previously added timer (no-op if already fired or cancelled).
    void cancel(timer::TimerId id);

    /// Poller callbacks — invoked by Channel.
    void update_channel(Channel* ch);
    void remove_channel(Channel* ch);
    [[nodiscard]] bool has_channel(Channel* ch) const;

    [[nodiscard]] Timestamp poll_return_time() const noexcept { return poll_return_time_; }
    [[nodiscard]] bool      event_handling()   const noexcept { return event_handling_;   }

    /// Returns the EventLoop running on *this* thread (or nullptr).
    static EventLoop* current();

private:
    void wakeup();
    void handle_wakeup_read();
    void do_pending_functors();

    std::atomic<bool> looping_{false};
    std::atomic<bool> quit_{false};
    std::atomic<bool> event_handling_{false};
    std::atomic<bool> calling_pending_functors_{false};

    std::thread::id thread_id_{};
    Timestamp       poll_return_time_{};

    std::unique_ptr<Poller>              poller_;
    std::unique_ptr<timer::TimerQueue>   timer_queue_;
    std::vector<Channel*>                active_channels_;
    Channel*                             current_channel_{nullptr};

    int                                  wakeup_fd_{-1};
    std::unique_ptr<Channel>             wakeup_channel_;

    mutable std::mutex        mutex_;
    std::vector<Functor>      pending_functors_;
};

}  // namespace coronet::event
