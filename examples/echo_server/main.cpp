// SPDX-License-Identifier: MIT
//
// echo_server — a minimal TCP echo server built on coronet::tcp::TcpServer.
//
//   usage: coronet_echo_server [port]
//
#include <cstdlib>
#include <string>

#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"
#include "coronet/net/buffer.hpp"
#include "coronet/net/inet_address.hpp"
#include "coronet/tcp/tcp_connection.hpp"
#include "coronet/tcp/tcp_server.hpp"

int main(int argc, char** argv) {
    const std::uint16_t port = (argc >= 2)
        ? static_cast<std::uint16_t>(std::atoi(argv[1]))
        : 9981;
    const std::size_t thread_num = (argc >= 3)
        ? static_cast<std::size_t>(std::atoi(argv[2]))
        : 0;

    coronet::log::init("echo-server", coronet::log::Level::info);
    CORONET_INFO("starting echo server on port {} with {} io threads", port, thread_num);

    coronet::event::EventLoop loop;
    coronet::tcp::TcpServer   server(
        &loop, coronet::net::InetAddress(port), "EchoServer");

    server.set_connection_callback([](const coronet::TcpConnectionPtr& c) {
        CORONET_INFO("{} <-> {} {}",
                     c->local_addr().ip_port(), c->peer_addr().ip_port(),
                     c->connected() ? "UP" : "DOWN");
    });
    server.set_message_callback(
        [](const coronet::TcpConnectionPtr& c, coronet::net::Buffer* buf,
           coronet::Timestamp) {
            c->send(buf->retrieve_all_as_string());
        });
    server.set_thread_num(thread_num);

    server.start();
    loop.loop();
    return 0;
}
