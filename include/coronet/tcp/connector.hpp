// SPDX-License-Identifier: MIT
#pragma once

#include <atomic>
#include <functional>
#include <memory>

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"
#include "coronet/net/inet_address.hpp"

namespace coronet::event { class Channel; class EventLoop; }

namespace coronet::tcp {

/// Performs a non-blocking TCP connect(2) and notifies the caller when
/// the connection becomes writable (== "connected") or definitively
/// fails (with retry/back-off).
class Connector : public base::Noncopyable,
                  public std::enable_shared_from_this<Connector> {
public:
    using NewConnectionCallback = std::function<void(int sockfd)>;

    Connector(event::EventLoop* loop, const net::InetAddress& server_addr);
    ~Connector();

    void set_new_connection_callback(NewConnectionCallback cb) {
        new_connection_cb_ = std::move(cb);
    }

    void start();    // can be called from any thread
    void restart();  // must be called from loop thread
    void stop();

    [[nodiscard]] const net::InetAddress& server_address() const noexcept {
        return server_addr_;
    }

private:
    enum class State { Disconnected, Connecting, Connected };

    void set_state(State s) noexcept { state_ = s; }
    void start_in_loop();
    void stop_in_loop();
    void connect();
    void connecting(int sockfd);
    void retry(int sockfd);
    void handle_write();
    void handle_error();
    int  remove_and_reset_channel();
    void reset_channel();

    event::EventLoop*                loop_;
    net::InetAddress                 server_addr_;
    std::atomic<bool>                connect_{false};
    std::atomic<State>               state_{State::Disconnected};
    std::unique_ptr<event::Channel>  channel_;
    NewConnectionCallback            new_connection_cb_;
    int                              retry_delay_ms_{500};
    static constexpr int             kMaxRetryDelayMs = 30'000;
};

}  // namespace coronet::tcp
