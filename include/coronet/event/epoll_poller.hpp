// SPDX-License-Identifier: MIT
#pragma once

#include <sys/epoll.h>

#include <vector>

#include "coronet/event/poller.hpp"

namespace coronet::event {

/// Linux epoll-based Poller implementation (level-triggered).
class EpollPoller final : public Poller {
public:
    explicit EpollPoller(EventLoop* loop);
    ~EpollPoller() override;

    Timestamp poll(int timeout_ms, ChannelList* active) override;
    void      update_channel(Channel* channel)           override;
    void      remove_channel(Channel* channel)           override;

private:
    static constexpr int kInitialEventListSize = 16;

    void fill_active_channels(int num_events, ChannelList* active) const;
    void update(int operation, Channel* channel);

    int                            epoll_fd_{-1};
    std::vector<struct ::epoll_event> events_;
};

}  // namespace coronet::event
