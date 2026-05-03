// SPDX-License-Identifier: MIT
//
// chat — broadcast-to-all chat server demonstrating TcpConnection bookkeeping.
//
//   usage: coronet_chat [port]
//
#include <cstdlib>
#include <memory>
#include <set>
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
        : 9982;

    coronet::log::init("chat", coronet::log::Level::info);
    coronet::event::EventLoop loop;
    coronet::tcp::TcpServer   server(
        &loop, coronet::net::InetAddress(port), "ChatServer");

    auto peers = std::make_shared<std::set<coronet::TcpConnectionPtr>>();

    server.set_connection_callback([peers](const coronet::TcpConnectionPtr& c) {
        if (c->connected()) {
            peers->insert(c);
        } else {
            peers->erase(c);
        }
    });
    server.set_message_callback(
        [peers](const coronet::TcpConnectionPtr& sender, coronet::net::Buffer* buf,
                coronet::Timestamp) {
            const std::string line = buf->retrieve_all_as_string();
            for (const auto& p : *peers) {
                if (p != sender) p->send(line);
            }
        });

    server.start();
    CORONET_INFO("chat server listening on :{}", port);
    loop.loop();
    return 0;
}
