// SPDX-License-Identifier: MIT
#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "coronet/base/noncopyable.hpp"

namespace coronet::base {

/// Fixed-size worker pool. Tasks queued via submit() are executed by one
/// of the `n` threads constructed in the pool. Thread-safe.
///
/// This is **not** the primary I/O engine of coronet (that is EventLoop);
/// it is intended for offloading blocking/CPU-bound work.
class ThreadPool : Noncopyable {
public:
    explicit ThreadPool(std::string name = "coronet-pool");
    ~ThreadPool();

    /// Start `threads` worker threads. Must be called exactly once.
    void start(std::size_t threads);

    /// Signal workers to stop after draining queued tasks and join.
    void stop() noexcept;

    /// Submit a zero-argument callable; returns a future to its result.
    template <class F, class... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<F, Args...>>;

    [[nodiscard]] std::size_t size() const noexcept { return workers_.size(); }
    [[nodiscard]] const std::string& name() const noexcept { return name_; }

private:
    using Task = std::function<void()>;

    void run_worker(std::size_t index);

    std::string               name_;
    std::vector<std::jthread> workers_;
    std::deque<Task>          tasks_;
    mutable std::mutex        mutex_;
    std::condition_variable   cv_;
    bool                      running_{false};
};

// -----------------------------------------------------------------------
// Implementation (template)
// -----------------------------------------------------------------------
template <class F, class... Args>
auto ThreadPool::submit(F&& f, Args&&... args)
    -> std::future<std::invoke_result_t<F, Args...>> {
    using R = std::invoke_result_t<F, Args...>;

    auto task = std::make_shared<std::packaged_task<R()>>(
        [fn = std::forward<F>(f),
         tup = std::make_tuple(std::forward<Args>(args)...)]() mutable -> R {
            return std::apply(std::move(fn), std::move(tup));
        });

    std::future<R> fut = task->get_future();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.emplace_back([task] { (*task)(); });
    }
    cv_.notify_one();
    return fut;
}

}  // namespace coronet::base
