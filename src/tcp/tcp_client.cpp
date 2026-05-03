// SPDX-License-Identifier: MIT
#include "coronet/tcp/tcp_client.hpp"

#include <sys/socket.h>

#include <fmt/format.h>

#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"
#include "coronet/tcp/connector.hpp"
#include "coronet/tcp/tcp_connection.hpp"

namespace coronet::tcp {

namespace {

net::InetAddress local_addr_of(int fd) {
    sockaddr_storage ss{};
    socklen_t        len = sizeof(ss);
    if (::getsockname(fd, reinterpret_cast<sockaddr*>(&ss), &len) == 0) {
        if (ss.ss_family == AF_INET6) return net::InetAddress{*reinterpret_cast<sockaddr_in6*>(&ss)};
        return net::InetAddress{*reinterpret_cast<sockaddr_in*>(&ss)};
    }
    return {};
}
net::InetAddress peer_addr_of(int fd) {
    sockaddr_storage ss{};
    socklen_t        len = sizeof(ss);
    if (::getpeername(fd, reinterpret_cast<sockaddr*>(&ss), &len) == 0) {
        if (ss.ss_family == AF_INET6) return net::InetAddress{*reinterpret_cast<sockaddr_in6*>(&ss)};
        return net::InetAddress{*reinterpret_cast<sockaddr_in*>(&ss)};
    }
    return {};
}

}  // namespace

TcpClient::TcpClient(event::EventLoop* loop, const net::InetAddress& server_addr,
                     std::string name)
    : loop_{loop},
      connector_{std::make_shared<Connector>(loop, server_addr)},
      name_{std::move(name)} {
    connector_->set_new_connection_callback([this](int fd) { new_connection(fd); });
}

TcpClient::~TcpClient() {
    TcpConnectionPtr conn;
    bool             unique = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        unique = connection_.use_count() == 1;
        conn   = connection_;
    }
    if (conn) {
        auto cb = [this](const TcpConnectionPtr& c) { remove_connection(c); };
        loop_->run_in_loop([conn, cb = std::move(cb)] { conn->set_close_callback(cb); });
        if (unique) conn->force_close();
    } else {
        connector_->stop();
    }
}

void TcpClient::connect() {
    connect_ = true;
    connector_->start();
}
void TcpClient::disconnect() {
    connect_ = false;
    std::lock_guard<std::mutex> lock(mutex_);
    if (connection_) connection_->shutdown();
}
void TcpClient::stop() {
    connect_ = false;
    connector_->stop();
}

TcpConnectionPtr TcpClient::connection() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return connection_;
}

void TcpClient::new_connection(int sockfd) {
    loop_->assert_in_loop_thread();
    const auto name = fmt::format("{}#{}", name_, next_conn_id_++);
    auto       conn = std::make_shared<TcpConnection>(
        loop_, name, sockfd, local_addr_of(sockfd), peer_addr_of(sockfd));
    conn->set_connection_callback(connection_cb_);
    conn->set_message_callback(message_cb_);
    conn->set_write_complete_callback(write_cb_);
    conn->set_close_callback([this](const TcpConnectionPtr& c) { remove_connection(c); });
    {
        std::lock_guard<std::mutex> lock(mutex_);
        connection_ = conn;
    }
    conn->connect_established();
}

void TcpClient::remove_connection(const TcpConnectionPtr& conn) {
    loop_->assert_in_loop_thread();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        connection_.reset();
    }
    loop_->queue_in_loop([conn] { conn->connect_destroyed(); });
    if (retry_ && connect_) connector_->restart();
}

}  // namespace coronet::tcp
