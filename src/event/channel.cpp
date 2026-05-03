// SPDX-License-Identifier: MIT
#include "coronet/event/channel.hpp"

#include <sys/epoll.h>

#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"

namespace coronet::event {

const int Channel::kNoneEvent  = 0;
const int Channel::kReadEvent  = EPOLLIN | EPOLLPRI;
const int Channel::kWriteEvent = EPOLLOUT;

Channel::Channel(EventLoop* loop, int fd) : loop_{loop}, fd_{fd} {}
Channel::~Channel() = default;

void Channel::tie(const std::shared_ptr<void>& owner) {
    tie_  = owner;
    tied_ = true;
}

void Channel::update() {
    added_to_loop_ = true;
    loop_->update_channel(this);
}

void Channel::remove() {
    added_to_loop_ = false;
    loop_->remove_channel(this);
}

void Channel::handle_event(Timestamp recv_time) {
    if (tied_) {
        auto guard = tie_.lock();
        if (guard) {
            handle_event_guarded(recv_time);
        }
    } else {
        handle_event_guarded(recv_time);
    }
}

void Channel::handle_event_guarded(Timestamp recv_time) {
    if ((revents_ & EPOLLHUP) != 0 && (revents_ & EPOLLIN) == 0) {
        CORONET_WARN("Channel fd={} EPOLLHUP", fd_);
        if (close_cb_) close_cb_();
    }

    if ((revents_ & EPOLLERR) != 0) {
        if (error_cb_) error_cb_();
    }

    if ((revents_ & (EPOLLIN | EPOLLPRI | EPOLLRDHUP)) != 0) {
        if (read_cb_) read_cb_(recv_time);
    }

    if ((revents_ & EPOLLOUT) != 0) {
        if (write_cb_) write_cb_();
    }
}

}  // namespace coronet::event
