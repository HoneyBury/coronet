// SPDX-License-Identifier: MIT
#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "coronet/base/macros.hpp"
#include "coronet/base/timestamp.hpp"

namespace coronet::event {

class Channel;
class EventLoop;

/// Abstract I/O multiplexer interface. A concrete implementation
/// (e.g. EpollPoller) plugs in below. All operations MUST run on
/// the owning EventLoop's thread.
class Poller {
public:
    using ChannelList = std::vector<Channel*>;

    explicit Poller(EventLoop* loop) : owner_loop_{loop} {}
    virtual ~Poller() = default;

    CORONET_DISALLOW_COPY(Poller)

    /// Block up to `timeout_ms` waiting for events; returns timestamp when
    /// the wait returned. `active` is filled with ready channels.
    virtual Timestamp poll(int timeout_ms, ChannelList* active) = 0;

    /// Register / modify the set of monitored events of @p channel.
    virtual void update_channel(Channel* channel) = 0;

    /// Stop monitoring @p channel.
    virtual void remove_channel(Channel* channel) = 0;

    /// Whether @p channel is registered with this poller.
    [[nodiscard]] virtual bool has_channel(Channel* channel) const;

    /// Factory: create the best poller for the current platform.
    [[nodiscard]] static std::unique_ptr<Poller> create_default(EventLoop* loop);

protected:
    using ChannelMap = std::unordered_map<int, Channel*>;
    ChannelMap channels_;
    EventLoop* owner_loop_;
};

}  // namespace coronet::event
