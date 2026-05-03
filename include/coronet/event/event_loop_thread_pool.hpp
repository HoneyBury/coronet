// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"
#include "coronet/event/event_loop_thread.hpp"

namespace coronet::event {

class EventLoop;

/// Round-robin pool of EventLoopThread workers.
///
/// Typical usage:
///   EventLoopThreadPool pool(base_loop, "srv");
///   pool.set_thread_num(4);
///   pool.start();                 // spawn 4 threads, each running a loop
///   EventLoop* ioloop = pool.get_next_loop();
///   // dispatch a new connection to `ioloop` via run_in_loop()
class EventLoopThreadPool : public base::Noncopyable {
public:
    using ThreadInitCallback = EventLoopThread::ThreadInitCallback;

    EventLoopThreadPool(EventLoop* base_loop, std::string name);
    ~EventLoopThreadPool();

    /// Number of I/O worker threads. 0 (default) means "single-threaded —
    /// use the base EventLoop for everything".
    void set_thread_num(std::size_t n) { num_threads_ = n; }

    /// Spawn the worker threads. Must be called exactly once on the base
    /// loop's thread. @p init_cb is invoked on each worker loop before it
    /// starts spinning, useful for allocating thread-local resources.
    void start(const ThreadInitCallback& init_cb = {});

    /// Return the next I/O loop (round-robin). Falls back to base_loop_ if
    /// the pool is empty (num_threads == 0).
    EventLoop* get_next_loop();

    /// Deterministic routing by hash (useful for sticky hashing of
    /// connections to loops).
    EventLoop* get_loop_for_hash(std::size_t hash);

    /// All I/O loops (excluding base_loop_), in construction order.
    [[nodiscard]] std::vector<EventLoop*> all_loops() const { return loops_; }

    [[nodiscard]] bool        started()      const noexcept { return started_; }
    [[nodiscard]] std::size_t thread_num()   const noexcept { return num_threads_; }
    [[nodiscard]] const std::string& name()  const noexcept { return name_; }

private:
    EventLoop*                                    base_loop_;
    std::string                                   name_;
    bool                                          started_{false};
    std::size_t                                   num_threads_{0};
    std::size_t                                   next_{0};
    std::vector<std::unique_ptr<EventLoopThread>> threads_;
    std::vector<EventLoop*>                       loops_;
};

}  // namespace coronet::event
