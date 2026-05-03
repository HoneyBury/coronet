// SPDX-License-Identifier: MIT
//
// Connector: non-blocking connect(2) with exponential-backoff retry.
//
// State machine:
//   Disconnected ── start_in_loop ──► Connecting
//   Connecting   ── handle_write ──► Connected    (socket passed out)
//   Connecting   ── handle_error ──► Disconnected ── retry (timer) ──► Connecting
//   Any          ── stop ──────────► Disconnected
//
// Retry uses EventLoop::run_after for proper timer-based scheduling;
// delay doubles each attempt up to kMaxRetryDelayMs.
//
#include "coronet/tcp/connector.hpp"

#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstring>

#include "coronet/event/channel.hpp"
#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"
#include "coronet/net/socket.hpp"

namespace coronet::tcp {

namespace {
constexpr int kInitialRetryDelayMs = 500;
}  // namespace

Connector::Connector(event::EventLoop* loop, const net::InetAddress& server_addr)
    : loop_{loop}, server_addr_{server_addr} {}

Connector::~Connector() = default;

// ---------- public API ----------
void Connector::start() {
    connect_ = true;
    loop_->run_in_loop([this] { start_in_loop(); });
}

void Connector::stop() {
    connect_ = false;
    loop_->queue_in_loop([this] { stop_in_loop(); });
}

void Connector::restart() {
    loop_->assert_in_loop_thread();
    set_state(State::Disconnected);
    retry_delay_ms_ = kInitialRetryDelayMs;
    connect_        = true;
    start_in_loop();
}

// ---------- loop-local helpers ----------
void Connector::start_in_loop() {
    loop_->assert_in_loop_thread();
    if (!connect_) return;
    if (state_ != State::Disconnected) return;  // already in-flight / connected
    connect();
}

void Connector::stop_in_loop() {
    loop_->assert_in_loop_thread();
    if (state_ == State::Connecting) {
        set_state(State::Disconnected);
        const int fd = remove_and_reset_channel();
        ::close(fd);
    }
}

void Connector::connect() {
    loop_->assert_in_loop_thread();
    auto sock = net::Socket::create_nonblocking_tcp(server_addr_.family() == AF_INET6);
    if (!sock.valid()) {
        CORONET_ERROR("Connector: failed to create socket");
        if (connect_) retry(-1);
        return;
    }

    const int rc          = ::connect(sock.fd(), server_addr_.sockaddr_ptr(),
                                      server_addr_.sockaddr_len());
    const int saved_errno = (rc == 0) ? 0 : errno;

    switch (saved_errno) {
        case 0:
        case EINPROGRESS:
        case EINTR:
        case EISCONN:
            connecting(sock.release());
            break;

        // Transient — worth retrying with back-off.
        case EAGAIN:
        case EADDRINUSE:
        case EADDRNOTAVAIL:
        case ECONNREFUSED:
        case ENETUNREACH:
            if (connect_) retry(sock.release());
            else          (void)sock.release();  // let ~Socket close()
            break;

        // Permanent — abort without retrying.
        case EACCES:
        case EPERM:
        case EAFNOSUPPORT:
        case EALREADY:
        case EBADF:
        case EFAULT:
        case ENOTSOCK:
            CORONET_ERROR("Connector: unrecoverable connect error: {}",
                          std::strerror(saved_errno));
            break;

        default:
            CORONET_ERROR("Connector: unexpected connect error: {}",
                          std::strerror(saved_errno));
            if (connect_) retry(sock.release());
            break;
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
    loop_->assert_in_loop_thread();
    channel_->disable_all();
    channel_->remove();
    const int fd = channel_->fd();
    // The channel_ unique_ptr cannot be destroyed here because we are
    // currently inside its own handle_event() stack; defer destruction.
    loop_->queue_in_loop([this] { reset_channel(); });
    return fd;
}

void Connector::reset_channel() { channel_.reset(); }

void Connector::handle_write() {
    loop_->assert_in_loop_thread();
    if (state_ != State::Connecting) return;

    const int fd = remove_and_reset_channel();

    // Drain any pending SO_ERROR — if non-zero the connect actually failed.
    int       err = 0;
    socklen_t len = sizeof(err);
    if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) < 0) {
        err = errno;
    }
    if (err != 0) {
        CORONET_ERROR("Connector::handle_write SO_ERROR: {}", std::strerror(err));
        if (connect_) retry(fd);
        else          ::close(fd);
        return;
    }

    set_state(State::Connected);
    retry_delay_ms_ = kInitialRetryDelayMs;
    if (new_connection_cb_) {
        new_connection_cb_(fd);
    } else {
        ::close(fd);
    }
}

void Connector::handle_error() {
    loop_->assert_in_loop_thread();
    CORONET_ERROR("Connector::handle_error state={}", static_cast<int>(state_.load()));
    if (state_ == State::Connecting) {
        const int fd = remove_and_reset_channel();
        if (connect_) retry(fd);
        else          ::close(fd);
    }
}

void Connector::retry(int sockfd) {
    loop_->assert_in_loop_thread();
    if (sockfd >= 0) ::close(sockfd);
    set_state(State::Disconnected);
    if (!connect_) return;

    CORONET_INFO("Connector: retrying {} in {} ms",
                 server_addr_.ip_port(), retry_delay_ms_);

    // Schedule start_in_loop() through the timer queue. Weak ownership so
    // that if Connector is destroyed before the timer fires we no-op.
    auto weak_self = weak_from_this();
    loop_->run_after(std::chrono::milliseconds(retry_delay_ms_),
                     [weak_self] {
                         if (auto self = weak_self.lock()) {
                             self->start_in_loop();
                         }
                     });

    retry_delay_ms_ = std::min(retry_delay_ms_ * 2, kMaxRetryDelayMs);
}

}  // namespace coronet::tcp
