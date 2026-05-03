// SPDX-License-Identifier: MIT
#pragma once

#include <functional>
#include <memory>

#include "coronet/base/macros.hpp"
#include "coronet/base/timestamp.hpp"
#include "coronet/base/types.hpp"

namespace coronet::event {

class EventLoop;

/// A Channel is an *event dispatcher* for a single file descriptor.
///
///  * Exactly one EventLoop owns the dispatch.
///  * The Channel does NOT own the fd — lifetimes are managed by the
///    enclosing Socket/TcpConnection/Acceptor/...
///  * Events (revents) are set by the Poller before handle_event() is called.
class Channel {
public:
    using EventCallback     = std::function<void()>;
    using ReadEventCallback = std::function<void(Timestamp)>;

    Channel(EventLoop* loop, int fd);
    ~Channel();

    CORONET_DISALLOW_COPY(Channel)

    // Callbacks — must be set before the Channel is enabled.
    void set_read_callback(ReadEventCallback cb)   { read_cb_  = std::move(cb); }
    void set_write_callback(EventCallback cb)      { write_cb_ = std::move(cb); }
    void set_close_callback(EventCallback cb)      { close_cb_ = std::move(cb); }
    void set_error_callback(EventCallback cb)      { error_cb_ = std::move(cb); }

    // Tie to an owning object — prevents dispatch after the owner is gone.
    void tie(const std::shared_ptr<void>& owner);

    // Fd / interest events.
    [[nodiscard]] int  fd()     const noexcept { return fd_; }
    [[nodiscard]] int  events() const noexcept { return events_; }
    void set_revents(int r)           noexcept { revents_ = r; }

    // Requested-event manipulation.
    void enable_reading() { events_ |= kReadEvent;  update(); }
    void disable_reading(){ events_ &= ~kReadEvent; update(); }
    void enable_writing() { events_ |= kWriteEvent; update(); }
    void disable_writing(){ events_ &= ~kWriteEvent;update(); }
    void disable_all()    { events_  = kNoneEvent;  update(); }

    [[nodiscard]] bool is_reading() const noexcept { return (events_ & kReadEvent)  != 0; }
    [[nodiscard]] bool is_writing() const noexcept { return (events_ & kWriteEvent) != 0; }
    [[nodiscard]] bool is_none()    const noexcept { return events_ == kNoneEvent;        }

    // Poller bookkeeping.
    [[nodiscard]] int  index()  const noexcept { return index_; }
    void               set_index(int idx) noexcept { index_ = idx; }

    [[nodiscard]] EventLoop* owner_loop() const noexcept { return loop_; }
    void                     remove();

    /// Fire the appropriate callback(s) based on revents_.
    void handle_event(Timestamp recv_time);

    // Event-flag constants are filled in by the implementation (EPOLLIN, ...).
    static const int kNoneEvent;
    static const int kReadEvent;
    static const int kWriteEvent;

private:
    void handle_event_guarded(Timestamp recv_time);
    void update();

    EventLoop* loop_{};
    int        fd_{-1};
    int        events_{0};   // interested  (mask we want)
    int        revents_{0};  // received    (mask Poller reports)
    int        index_{-1};   // Poller internal: state flag
    bool       added_to_loop_{false};

    std::weak_ptr<void> tie_;
    bool                tied_{false};

    ReadEventCallback read_cb_;
    EventCallback     write_cb_;
    EventCallback     close_cb_;
    EventCallback     error_cb_;
};

}  // namespace coronet::event
