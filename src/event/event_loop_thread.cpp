// SPDX-License-Identifier: MIT
#include "coronet/event/event_loop_thread.hpp"

#include <pthread.h>

#include <utility>

#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"

namespace coronet::event {

EventLoopThread::EventLoopThread(ThreadInitCallback cb, std::string name)
    : init_cb_{std::move(cb)}, name_{std::move(name)} {}

EventLoopThread::~EventLoopThread() {
    exiting_ = true;
    if (loop_) {
        loop_->quit();
    }
    // std::jthread joins automatically in its destructor; explicit join is
    // only needed if we wanted to observe exceptions, which we don't.
}

EventLoop* EventLoopThread::start_loop() {
    thread_ = std::jthread([this] { thread_func(); });

    EventLoop* loop = nullptr;
    {
        std::unique_lock<std::mutex> lk(mutex_);
        cv_.wait(lk, [this] { return loop_ != nullptr; });
        loop = loop_;
    }
    return loop;
}

void EventLoopThread::thread_func() {
    ::pthread_setname_np(::pthread_self(), name_.substr(0, 15).c_str());

    EventLoop local_loop;
    if (init_cb_) {
        init_cb_(&local_loop);
    }
    {
        std::lock_guard<std::mutex> lk(mutex_);
        loop_ = &local_loop;
    }
    cv_.notify_one();

    local_loop.loop();

    std::lock_guard<std::mutex> lk(mutex_);
    loop_ = nullptr;
}

}  // namespace coronet::event
