// SPDX-License-Identifier: MIT
#include "coronet/event/event_loop.hpp"

#include <errno.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <cstring>

#include "coronet/event/channel.hpp"
#include "coronet/event/poller.hpp"
#include "coronet/log/logger.hpp"
#include "coronet/timer/timer_queue.hpp"

namespace coronet::event {

namespace {

thread_local EventLoop* t_loop_in_this_thread{nullptr};
constexpr int           kPollTimeoutMs = 10000;

int create_eventfd() {
    int fd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (fd < 0) {
        CORONET_CRITICAL("eventfd() failed: {}", std::strerror(errno));
    }
    return fd;
}

}  // namespace

EventLoop* EventLoop::current() { return t_loop_in_this_thread; }

EventLoop::EventLoop()
    : poller_{Poller::create_default(this)},
      timer_queue_{std::make_unique<timer::TimerQueue>(this)},
      wakeup_fd_{create_eventfd()},
      wakeup_channel_{std::make_unique<Channel>(this, wakeup_fd_)} {
    // Thread binding is deferred until loop() is called on the owner
    // thread. Before that, is_in_loop_thread() returns false for every
    // thread, which is safe because only queue_in_loop() — not
    // run_in_loop() — should be used during construction.
    wakeup_channel_->set_read_callback([this](Timestamp) { handle_wakeup_read(); });
    wakeup_channel_->enable_reading();
}

EventLoop::~EventLoop() {
    // The loop has stopped by the time we get here; poller, channels and
    // fds are all owned as unique_ptr / RAII members so we skip the
    // usual disable_all/remove dance (which would re-enter the Poller
    // from whatever thread runs the destructor).
    if (thread_id_ != std::thread::id{} &&
        std::this_thread::get_id() == thread_id_) {
        t_loop_in_this_thread = nullptr;
    }
    if (wakeup_fd_ >= 0) {
        ::close(wakeup_fd_);
        wakeup_fd_ = -1;
    }
}

bool EventLoop::is_in_loop_thread() const noexcept {
    // Before loop() is called thread_id_ is default-constructed and
    // compares unequal to every real thread id — this is intentional,
    // see constructor.
    return thread_id_ == std::this_thread::get_id();
}

void EventLoop::assert_in_loop_thread() const {
    // Before loop() has bound a thread we intentionally allow any thread
    // to manipulate the loop (e.g. the constructor does so to register
    // the wakeup channel). Once bound, foreign threads are rejected.
    if (thread_id_ == std::thread::id{}) {
        return;
    }
    if (!is_in_loop_thread()) {
        CORONET_CRITICAL("EventLoop called from foreign thread");
        std::abort();
    }
}

void EventLoop::loop() {
    // Bind the owner thread on first invocation. Subsequent invocations
    // must come from the same thread (caught by assert_in_loop_thread).
    if (thread_id_ == std::thread::id{}) {
        if (t_loop_in_this_thread != nullptr) {
            CORONET_CRITICAL("Another EventLoop already exists on this thread");
            std::abort();
        }
        thread_id_             = std::this_thread::get_id();
        t_loop_in_this_thread  = this;
    }
    assert_in_loop_thread();
    looping_ = true;
    quit_    = false;
    CORONET_INFO("EventLoop {} starts looping", static_cast<void*>(this));

    while (!quit_) {
        active_channels_.clear();
        poll_return_time_ = poller_->poll(kPollTimeoutMs, &active_channels_);

        event_handling_ = true;
        for (auto* ch : active_channels_) {
            current_channel_ = ch;
            ch->handle_event(poll_return_time_);
        }
        current_channel_ = nullptr;
        event_handling_  = false;

        do_pending_functors();
    }

    CORONET_INFO("EventLoop {} stopped", static_cast<void*>(this));
    looping_ = false;
}

void EventLoop::quit() {
    quit_ = true;
    if (!is_in_loop_thread()) {
        wakeup();
    }
}

void EventLoop::run_in_loop(Functor cb) {
    if (is_in_loop_thread()) {
        cb();
    } else {
        queue_in_loop(std::move(cb));
    }
}

void EventLoop::queue_in_loop(Functor cb) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_functors_.push_back(std::move(cb));
    }
    if (!is_in_loop_thread() || calling_pending_functors_) {
        wakeup();
    }
}

void EventLoop::update_channel(Channel* ch) {
    assert_in_loop_thread();
    poller_->update_channel(ch);
}

void EventLoop::remove_channel(Channel* ch) {
    assert_in_loop_thread();
    poller_->remove_channel(ch);
}

bool EventLoop::has_channel(Channel* ch) const {
    return poller_->has_channel(ch);
}

// ---------------- timer facade ----------------
timer::TimerId EventLoop::run_at(Timestamp when, TimerCallback cb) {
    return timer_queue_->add(std::move(cb), when, std::chrono::microseconds{0});
}

timer::TimerId EventLoop::run_after(std::chrono::microseconds delay, TimerCallback cb) {
    return run_at(Timestamp::now() + delay, std::move(cb));
}

timer::TimerId EventLoop::run_every(std::chrono::microseconds interval, TimerCallback cb) {
    return timer_queue_->add(std::move(cb), Timestamp::now() + interval, interval);
}

void EventLoop::cancel(timer::TimerId id) { timer_queue_->cancel(id); }

void EventLoop::wakeup() {
    uint64_t one = 1;
    const ssize_t n = ::write(wakeup_fd_, &one, sizeof(one));
    if (n != sizeof(one)) {
        CORONET_ERROR("EventLoop::wakeup() wrote {} bytes: {}", n, std::strerror(errno));
    }
}

void EventLoop::handle_wakeup_read() {
    uint64_t one = 0;
    const ssize_t n = ::read(wakeup_fd_, &one, sizeof(one));
    if (n != sizeof(one)) {
        CORONET_ERROR("EventLoop::handle_wakeup_read() read {} bytes: {}",
                      n, std::strerror(errno));
    }
}

void EventLoop::do_pending_functors() {
    std::vector<Functor> functors;
    calling_pending_functors_ = true;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        functors.swap(pending_functors_);
    }
    for (auto& f : functors) {
        f();
    }
    calling_pending_functors_ = false;
}

}  // namespace coronet::event
