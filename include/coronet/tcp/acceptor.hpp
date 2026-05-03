// SPDX-License-Identifier: MIT
#pragma once

#include <functional>
#include <memory>

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"
#include "coronet/net/inet_address.hpp"
#include "coronet/net/socket.hpp"

namespace coronet::event { class Channel; class EventLoop; }

namespace coronet::tcp {

/// Accept incoming TCP connections and forward them as (fd, peer-addr)
/// to the installed callback.
///
/// Owned by TcpServer; lives on its EventLoop thread.
class Acceptor : public base::Noncopyable {
public:
    using NewConnectionCallback =
        std::function<void(int sockfd, const net::InetAddress&)>;

    Acceptor(event::EventLoop* loop, const net::InetAddress& listen_addr,
             bool reuse_port);
    ~Acceptor();

    void set_new_connection_callback(NewConnectionCallback cb) {
        new_connection_cb_ = std::move(cb);
    }
    [[nodiscard]] bool listening() const noexcept { return listening_; }
    void                listen();

private:
    void handle_read();

    event::EventLoop*                loop_;
    net::Socket                      accept_socket_;
    std::unique_ptr<event::Channel>  accept_channel_;
    NewConnectionCallback            new_connection_cb_;
    bool                             listening_{false};
    int                              idle_fd_{-1};  // reserved for EMFILE recovery
};

}  // namespace coronet::tcp
