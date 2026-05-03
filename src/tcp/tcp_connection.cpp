// SPDX-License-Identifier: MIT
#include "coronet/tcp/tcp_connection.hpp"

#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>

#include "coronet/event/channel.hpp"
#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"

namespace coronet::tcp {

TcpConnection::TcpConnection(event::EventLoop* loop, std::string name, int sockfd,
                             const net::InetAddress& local, const net::InetAddress& peer)
    : loop_{loop},
      name_{std::move(name)},
      socket_{sockfd},
      channel_{std::make_unique<event::Channel>(loop, sockfd)},
      local_{local},
      peer_{peer} {
    channel_->set_read_callback ([this](Timestamp ts) { handle_read(ts); });
    channel_->set_write_callback([this] { handle_write(); });
    channel_->set_close_callback([this] { handle_close(); });
    channel_->set_error_callback([this] { handle_error(); });
    socket_.set_keep_alive(true);
}

TcpConnection::~TcpConnection() = default;

void TcpConnection::set_tcp_no_delay(bool on) { socket_.set_tcp_nodelay(on); }

void TcpConnection::connect_established() {
    loop_->assert_in_loop_thread();
    state_ = State::Connected;
    channel_->tie(shared_from_this());
    channel_->enable_reading();
    if (connection_cb_) connection_cb_(shared_from_this());
}

void TcpConnection::connect_destroyed() {
    loop_->assert_in_loop_thread();
    if (state_ == State::Connected) {
        state_ = State::Disconnected;
        channel_->disable_all();
        if (connection_cb_) connection_cb_(shared_from_this());
    }
    channel_->remove();
}

void TcpConnection::handle_read(Timestamp recv_time) {
    int      saved_errno = 0;
    const auto n = input_.read_from_fd(socket_.fd(), &saved_errno);
    if (n > 0) {
        if (message_cb_) message_cb_(shared_from_this(), &input_, recv_time);
    } else if (n == 0) {
        handle_close();
    } else {
        errno = saved_errno;
        CORONET_ERROR("TcpConnection::handle_read error: {}", std::strerror(errno));
        handle_error();
    }
}

void TcpConnection::handle_write() {
    loop_->assert_in_loop_thread();
    if (!channel_->is_writing()) return;
    const auto n = ::write(socket_.fd(), output_.peek(), output_.readable_bytes());
    if (n > 0) {
        output_.retrieve(static_cast<usize>(n));
        if (output_.readable_bytes() == 0) {
            channel_->disable_writing();
            if (write_cb_) loop_->queue_in_loop([self = shared_from_this(), this] {
                write_cb_(self);
            });
            if (state_ == State::Disconnecting) shutdown_in_loop();
        }
    } else {
        CORONET_ERROR("TcpConnection::handle_write error: {}", std::strerror(errno));
    }
}

void TcpConnection::handle_close() {
    loop_->assert_in_loop_thread();
    state_ = State::Disconnected;
    channel_->disable_all();
    auto guard = shared_from_this();
    if (connection_cb_) connection_cb_(guard);
    if (close_cb_)      close_cb_(guard);
}

void TcpConnection::handle_error() {
    const int err = socket_.take_error();
    CORONET_ERROR("TcpConnection[{}] error: {}", name_, std::strerror(err));
}

void TcpConnection::send(std::string_view msg) {
    if (state_ != State::Connected) return;
    if (loop_->is_in_loop_thread()) {
        send_in_loop(msg.data(), msg.size());
    } else {
        loop_->run_in_loop([self = shared_from_this(), this, s = std::string(msg)] {
            send_in_loop(s.data(), s.size());
        });
    }
}

void TcpConnection::send(net::Buffer* buf) {
    if (state_ != State::Connected || buf == nullptr) return;
    if (loop_->is_in_loop_thread()) {
        send_in_loop(buf->peek(), buf->readable_bytes());
        buf->retrieve_all();
    } else {
        auto payload = buf->retrieve_all_as_string();
        loop_->run_in_loop([self = shared_from_this(), this, p = std::move(payload)] {
            send_in_loop(p.data(), p.size());
        });
    }
}

void TcpConnection::send_in_loop(const void* data, usize len) {
    loop_->assert_in_loop_thread();
    ssize_t nwrote  = 0;
    usize   remain  = len;
    bool    fault   = false;

    if (!channel_->is_writing() && output_.readable_bytes() == 0) {
        nwrote = ::write(socket_.fd(), data, len);
        if (nwrote >= 0) {
            remain = len - static_cast<usize>(nwrote);
            if (remain == 0 && write_cb_) {
                loop_->queue_in_loop([self = shared_from_this(), this] {
                    write_cb_(self);
                });
            }
        } else {
            nwrote = 0;
            if (errno != EAGAIN) {  // EAGAIN == EWOULDBLOCK on Linux
                fault = (errno == EPIPE || errno == ECONNRESET);
            }
        }
    }

    if (!fault && remain > 0) {
        const auto old = output_.readable_bytes();
        if (old + remain >= high_water_ && old < high_water_ && high_water_cb_) {
            loop_->queue_in_loop(
                [self = shared_from_this(), this, total = old + remain] {
                    high_water_cb_(self, total);
                });
        }
        output_.append(static_cast<const char*>(data) + nwrote, remain);
        if (!channel_->is_writing()) channel_->enable_writing();
    }
}

void TcpConnection::shutdown() {
    if (state_ == State::Connected) {
        state_ = State::Disconnecting;
        loop_->run_in_loop([self = shared_from_this(), this] { shutdown_in_loop(); });
    }
}
void TcpConnection::shutdown_in_loop() {
    loop_->assert_in_loop_thread();
    if (!channel_->is_writing()) socket_.shutdown_write();
}
void TcpConnection::force_close() {
    if (state_ == State::Connected || state_ == State::Disconnecting) {
        loop_->queue_in_loop([self = shared_from_this(), this] { force_close_in_loop(); });
    }
}
void TcpConnection::force_close_in_loop() {
    loop_->assert_in_loop_thread();
    if (state_ == State::Connected || state_ == State::Disconnecting) handle_close();
}

}  // namespace coronet::tcp
