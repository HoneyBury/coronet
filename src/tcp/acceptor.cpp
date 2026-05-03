// SPDX-License-Identifier: MIT
#include "coronet/tcp/acceptor.hpp"

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include <cstring>

#include "coronet/event/channel.hpp"
#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"

namespace coronet::tcp {

Acceptor::Acceptor(event::EventLoop* loop, const net::InetAddress& listen_addr,
                   bool reuse_port)
    : loop_{loop},
      accept_socket_{net::Socket::create_nonblocking_tcp(listen_addr.family() == AF_INET6)},
      accept_channel_{std::make_unique<event::Channel>(loop, accept_socket_.fd())},
      idle_fd_{::open("/dev/null", O_RDONLY | O_CLOEXEC)} {
    accept_socket_.set_reuse_addr(true);
    accept_socket_.set_reuse_port(reuse_port);
    accept_socket_.bind(listen_addr);
    accept_channel_->set_read_callback([this](Timestamp) { handle_read(); });
}

Acceptor::~Acceptor() {
    accept_channel_->disable_all();
    accept_channel_->remove();
    if (idle_fd_ >= 0) ::close(idle_fd_);
}

void Acceptor::listen() {
    loop_->assert_in_loop_thread();
    listening_ = true;
    accept_socket_.listen();
    accept_channel_->enable_reading();
}

void Acceptor::handle_read() {
    loop_->assert_in_loop_thread();
    net::InetAddress peer;
    const int connfd = accept_socket_.accept(&peer);
    if (connfd >= 0) {
        if (new_connection_cb_) {
            new_connection_cb_(connfd, peer);
        } else {
            ::close(connfd);
        }
    } else if (errno == EMFILE) {
        // Graceful EMFILE handling (the "idle fd" trick).
        ::close(idle_fd_);
        idle_fd_ = ::accept(accept_socket_.fd(), nullptr, nullptr);
        ::close(idle_fd_);
        idle_fd_ = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
    }
}

}  // namespace coronet::tcp
