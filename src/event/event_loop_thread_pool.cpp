// SPDX-License-Identifier: MIT
#include "coronet/event/event_loop_thread_pool.hpp"

#include <cassert>
#include <utility>

#include <fmt/format.h>

#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"

namespace coronet::event {

EventLoopThreadPool::EventLoopThreadPool(EventLoop* base_loop, std::string name)
    : base_loop_{base_loop}, name_{std::move(name)} {}

EventLoopThreadPool::~EventLoopThreadPool() = default;

void EventLoopThreadPool::start(const ThreadInitCallback& init_cb) {
    base_loop_->assert_in_loop_thread();
    assert(!started_);
    started_ = true;

    threads_.reserve(num_threads_);
    loops_.reserve(num_threads_);
    for (std::size_t i = 0; i < num_threads_; ++i) {
        auto thread_name = fmt::format("{}#{}", name_, i);
        auto t           = std::make_unique<EventLoopThread>(init_cb,
                                                             std::move(thread_name));
        loops_.push_back(t->start_loop());
        threads_.push_back(std::move(t));
    }

    if (num_threads_ == 0 && init_cb) {
        init_cb(base_loop_);
    }
}

EventLoop* EventLoopThreadPool::get_next_loop() {
    base_loop_->assert_in_loop_thread();
    assert(started_);
    if (loops_.empty()) {
        return base_loop_;
    }
    EventLoop* loop = loops_[next_];
    next_           = (next_ + 1) % loops_.size();
    return loop;
}

EventLoop* EventLoopThreadPool::get_loop_for_hash(std::size_t hash) {
    base_loop_->assert_in_loop_thread();
    assert(started_);
    if (loops_.empty()) {
        return base_loop_;
    }
    return loops_[hash % loops_.size()];
}

}  // namespace coronet::event
