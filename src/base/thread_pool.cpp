// SPDX-License-Identifier: MIT
#include "coronet/base/thread_pool.hpp"

#include <cassert>
#include <utility>

#include <pthread.h>

namespace coronet::base {

ThreadPool::ThreadPool(std::string name) : name_{std::move(name)} {}

ThreadPool::~ThreadPool() { stop(); }

void ThreadPool::start(std::size_t threads) {
    assert(workers_.empty());
    running_ = true;
    workers_.reserve(threads);
    for (std::size_t i = 0; i < threads; ++i) {
        workers_.emplace_back([this, i] { run_worker(i); });
    }
}

void ThreadPool::stop() noexcept {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) {
            return;
        }
        running_ = false;
    }
    cv_.notify_all();
    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
    workers_.clear();
}

void ThreadPool::run_worker(std::size_t index) {
    const auto thread_name = name_ + "#" + std::to_string(index);
    ::pthread_setname_np(::pthread_self(), thread_name.substr(0, 15).c_str());

    for (;;) {
        Task task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return !running_ || !tasks_.empty(); });
            if (!running_ && tasks_.empty()) {
                return;
            }
            task = std::move(tasks_.front());
            tasks_.pop_front();
        }
        task();
    }
}

}  // namespace coronet::base
