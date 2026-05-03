// SPDX-License-Identifier: MIT
#include "coronet/tcp/tcp_server.hpp"

#include <sys/socket.h>

#include <cassert>

#include <fmt/format.h>

#include "coronet/event/event_loop.hpp"
#include "coronet/event/event_loop_thread_pool.hpp"
#include "coronet/log/logger.hpp"
#include "coronet/tcp/acceptor.hpp"
#include "coronet/tcp/tcp_connection.hpp"

namespace coronet::tcp {

namespace {

net::InetAddress get_local_addr(int sockfd) {
    sockaddr_storage ss{};
    socklen_t        len = sizeof(ss);
    if (::getsockname(sockfd, reinterpret_cast<sockaddr*>(&ss), &len) == 0) {
        if (ss.ss_family == AF_INET6) {
            return net::InetAddress{*reinterpret_cast<sockaddr_in6*>(&ss)};
        }
        return net::InetAddress{*reinterpret_cast<sockaddr_in*>(&ss)};
    }
    return net::InetAddress{};
}

}  // namespace

TcpServer::TcpServer(event::EventLoop* loop, const net::InetAddress& listen_addr,
                     std::string name, Option opt)
    : loop_{loop},
      listen_{listen_addr},
      name_{std::move(name)},
      acceptor_{std::make_unique<Acceptor>(loop, listen_addr, opt == Option::ReusePort)},
      thread_pool_{std::make_unique<event::EventLoopThreadPool>(loop, name_)} {
    acceptor_->set_new_connection_callback(
        [this](int fd, const net::InetAddress& peer) { new_connection(fd, peer); });
}

TcpServer::~TcpServer() {
    loop_->assert_in_loop_thread();
    CORONET_INFO("TcpServer[{}] destructing", name_);
    for (auto& [_, conn] : connections_) {
        auto c = conn;
        conn.reset();
        c->loop()->run_in_loop([c] { c->connect_destroyed(); });
    }
}

void TcpServer::set_thread_num(std::size_t num) {
    assert(!started_);
    thread_pool_->set_thread_num(num);
}

void TcpServer::start() {
    if (started_.exchange(true)) return;
    thread_pool_->start(thread_init_cb_);
    loop_->run_in_loop([this] { acceptor_->listen(); });
}

std::vector<event::EventLoop*> TcpServer::io_loops() const {
    auto loops = thread_pool_->all_loops();
    if (loops.empty()) {
        loops.push_back(loop_);
    }
    return loops;
}

void TcpServer::new_connection(int sockfd, const net::InetAddress& peer) {
    loop_->assert_in_loop_thread();

    event::EventLoop* io_loop   = thread_pool_->get_next_loop();
    const auto        conn_name = fmt::format("{}#{}", name_, next_conn_id_++);
    const auto        local     = get_local_addr(sockfd);

    auto conn = std::make_shared<TcpConnection>(io_loop, conn_name, sockfd, local, peer);
    connections_[conn_name] = conn;

    conn->set_connection_callback(connection_cb_);
    conn->set_message_callback(message_cb_);
    conn->set_write_complete_callback(write_cb_);
    conn->set_close_callback(
        [this](const TcpConnectionPtr& c) { remove_connection(c); });

    io_loop->run_in_loop([conn] { conn->connect_established(); });
}

void TcpServer::remove_connection(const TcpConnectionPtr& conn) {
    // Callback fires on conn's I/O loop; hop back to the acceptor loop
    // where `connections_` lives.
    loop_->run_in_loop(
        [this, conn] { remove_connection_in_loop(conn); });
}

void TcpServer::remove_connection_in_loop(const TcpConnectionPtr& conn) {
    loop_->assert_in_loop_thread();
    connections_.erase(conn->name());
    event::EventLoop* io_loop = conn->loop();
    io_loop->queue_in_loop([conn] { conn->connect_destroyed(); });
}

}  // namespace coronet::tcp
