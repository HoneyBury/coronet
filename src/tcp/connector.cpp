// SPDX-License-Identifier: MIT
//
// Skeleton: start/stop and non-blocking connect are wired. The full
// retry/back-off state machine is stubbed and tracked in
// docs/DEVELOPMENT_PLAN.md §"Milestone: TcpClient".
//
#include "coronet/tcp/connector.hpp"

#include <errno.h>
#include <unistd.h>

#include <cstring>

#include "coronet/event/channel.hpp"
#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"
#include "coronet/net/socket.hpp"

namespace coronet::tcp {

Connector::Connector(event::EventLoop* loop, const net::InetAddress& server_addr)
    : loop_{loop}, server_addr_{server_addr} {}

Connector::~Connector() = default;

void Connector::start()   { connect_ = true; loop_->run_in_loop([this] { start_in_loop(); }); }
void Connector::stop()    { connect_ = false; loop_->queue_in_loop([this] { stop_in_loop(); }); }
void Connector::restart() { loop_->assert_in_loop_thread(); set_state(State::Disconnected);
                            retry_delay_ms_ = 500; connect_ = true; start_in_loop(); }

void Connector::start_in_loop() {
    loop_->assert_in_loop_thread();
    if (connect_) connect();
}
void Connector::stop_in_loop() {
    loop_->assert_in_loop_thread();
    if (state_ == State::Connecting) {
        set_state(State::Disconnected);
        (void)remove_and_reset_channel();
    }
}

void Connector::connect() {
    auto sock = net::Socket::create_nonblocking_tcp(server_addr_.family() == AF_INET6);
    const bool ok = sock.connect(server_addr_);
    const int  saved_errno = ok ? 0 : errno;
    if (ok || saved_errno == EINPROGRESS) {
        connecting(sock.release());
    } else {
        CORONET_ERROR("connect failed: {}", std::strerror(saved_errno));
        if (connect_) retry(sock.release());
    }
}

void Connector::connecting(int sockfd) {
    set_state(State::Connecting);
    channel_ = std::make_unique<event::Channel>(loop_, sockfd);
    channel_->set_write_callback([this] { handle_write(); });
    channel_->set_error_callback([this] { handle_error(); });
    channel_->enable_writing();
}

int Connector::remove_and_reset_channel() {
    channel_->disable_all();
    channel_->remove();
    const int fd = channel_->fd();
    loop_->queue_in_loop([this] { reset_channel(); });
    return fd;
}

void Connector::reset_channel() { channel_.reset(); }

void Connector::handle_write() {
    if (state_ != State::Connecting) return;
    const int fd = remove_and_reset_channel();
    // The fd is now owned by the caller via the new-connection callback.
    if (new_connection_cb_) {
        new_connection_cb_(fd);
    } else {
        ::close(fd);
    }
    set_state(State::Connected);
}

void Connector::handle_error() {
    CORONET_ERROR("Connector::handle_error");
    if (state_ == State::Connecting) {
        const int fd = remove_and_reset_channel();
        if (connect_) retry(fd);
        else          ::close(fd);
    }
}

void Connector::retry(int sockfd) {
    ::close(sockfd);
    set_state(State::Disconnected);
    // TODO(coronet): schedule via TimerQueue with exponential backoff.
    retry_delay_ms_ = std::min(retry_delay_ms_ * 2, kMaxRetryDelayMs);
}

}  // namespace coronet::tcp
