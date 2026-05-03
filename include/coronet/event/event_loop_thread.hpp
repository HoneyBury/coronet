// SPDX-License-Identifier: MIT
#pragma once

#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"

namespace coronet::event {

class EventLoop;

/// Owns one I/O thread and the EventLoop that runs on it.
///
/// The EventLoop object lives on the worker thread's stack — it is
/// constructed inside thread_func() and destroyed when loop() returns.
/// `start_loop()` blocks until the EventLoop has been constructed and
/// is returning a non-null pointer, which is guaranteed to remain valid
/// until this EventLoopThread object is destroyed.
class EventLoopThread : public base::Noncopyable {
public:
    using ThreadInitCallback = std::function<void(EventLoop*)>;

    explicit EventLoopThread(ThreadInitCallback cb = {}, std::string name = "io");
    ~EventLoopThread();

    /// Start the worker thread, wait until its EventLoop is ready, and
    /// return a non-owning pointer. Calling twice is undefined behaviour.
    EventLoop* start_loop();

    [[nodiscard]] const std::string& name() const noexcept { return name_; }

private:
    void thread_func();

    EventLoop*              loop_{nullptr};
    bool                    exiting_{false};
    std::jthread            thread_;
    std::mutex              mutex_;
    std::condition_variable cv_;
    ThreadInitCallback      init_cb_;
    std::string             name_;
};

}  // namespace coronet::event
