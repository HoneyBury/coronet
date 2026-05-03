// SPDX-License-Identifier: MIT
#include "coronet/event/epoll_poller.hpp"

#include <errno.h>
#include <sys/epoll.h>
#include <unistd.h>

#include <cassert>
#include <cstring>

#include "coronet/event/channel.hpp"
#include "coronet/log/logger.hpp"

namespace coronet::event {

namespace {
constexpr int kNew     = -1;  // channel never added
constexpr int kAdded   = 1;   // channel currently in epoll
constexpr int kDeleted = 2;   // channel previously removed but still cached
}  // namespace

// ---- Factory (from Poller) -------------------------------------------
std::unique_ptr<Poller> Poller::create_default(EventLoop* loop) {
    return std::make_unique<EpollPoller>(loop);
}

bool Poller::has_channel(Channel* channel) const {
    auto it = channels_.find(channel->fd());
    return it != channels_.end() && it->second == channel;
}

// ---- EpollPoller implementation --------------------------------------
EpollPoller::EpollPoller(EventLoop* loop)
    : Poller{loop},
      epoll_fd_{::epoll_create1(EPOLL_CLOEXEC)},
      events_(kInitialEventListSize) {
    if (epoll_fd_ < 0) {
        CORONET_CRITICAL("epoll_create1 failed: {}", std::strerror(errno));
    }
}

EpollPoller::~EpollPoller() {
    if (epoll_fd_ >= 0) ::close(epoll_fd_);
}

Timestamp EpollPoller::poll(int timeout_ms, ChannelList* active) {
    const int n = ::epoll_wait(epoll_fd_,
                               events_.data(),
                               static_cast<int>(events_.size()),
                               timeout_ms);
    const int saved_errno = errno;
    const auto when       = Timestamp::now();

    if (n > 0) {
        fill_active_channels(n, active);
        if (static_cast<std::size_t>(n) == events_.size()) {
            events_.resize(events_.size() * 2);
        }
    } else if (n < 0 && saved_errno != EINTR) {
        errno = saved_errno;
        CORONET_ERROR("epoll_wait failed: {}", std::strerror(errno));
    }
    return when;
}

void EpollPoller::fill_active_channels(int num_events, ChannelList* active) const {
    const auto n = static_cast<std::size_t>(num_events);
    for (std::size_t i = 0; i < n; ++i) {
        auto* ch = static_cast<Channel*>(events_[i].data.ptr);
        ch->set_revents(static_cast<int>(events_[i].events));
        active->push_back(ch);
    }
}

void EpollPoller::update_channel(Channel* channel) {
    const int index = channel->index();
    const int fd    = channel->fd();

    if (index == kNew || index == kDeleted) {
        if (index == kNew) {
            assert(channels_.find(fd) == channels_.end());
            channels_[fd] = channel;
        }
        channel->set_index(kAdded);
        update(EPOLL_CTL_ADD, channel);
    } else {
        assert(channels_.find(fd) != channels_.end());
        assert(channels_[fd] == channel);
        if (channel->is_none()) {
            update(EPOLL_CTL_DEL, channel);
            channel->set_index(kDeleted);
        } else {
            update(EPOLL_CTL_MOD, channel);
        }
    }
}

void EpollPoller::remove_channel(Channel* channel) {
    const int fd    = channel->fd();
    const int index = channel->index();
    assert(channels_.find(fd) != channels_.end());
    assert(channels_[fd] == channel);

    channels_.erase(fd);
    if (index == kAdded) {
        update(EPOLL_CTL_DEL, channel);
    }
    channel->set_index(kNew);
}

void EpollPoller::update(int operation, Channel* channel) {
    struct ::epoll_event ev{};
    ev.events   = static_cast<uint32_t>(channel->events());
    ev.data.ptr = channel;

    if (::epoll_ctl(epoll_fd_, operation, channel->fd(), &ev) < 0) {
        CORONET_ERROR("epoll_ctl op={} fd={} failed: {}",
                      operation, channel->fd(), std::strerror(errno));
    }
}

}  // namespace coronet::event
