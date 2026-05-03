// SPDX-License-Identifier: MIT
//
// echo_client — simple interactive echo client built on TcpClient.
//
//   usage: coronet_echo_client <host> [port]
//
#include <cstdlib>
#include <iostream>
#include <string>

#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"
#include "coronet/net/buffer.hpp"
#include "coronet/net/inet_address.hpp"
#include "coronet/tcp/tcp_client.hpp"
#include "coronet/tcp/tcp_connection.hpp"

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: " << argv[0] << " <host> [port]\n";
        return 1;
    }
    const std::string  host = argv[1];
    const std::uint16_t port = (argc >= 3)
        ? static_cast<std::uint16_t>(std::atoi(argv[2]))
        : 9981;

    coronet::log::init("echo-client", coronet::log::Level::info);

    coronet::event::EventLoop loop;
    coronet::net::InetAddress addr;
    if (!coronet::net::InetAddress::resolve(host, &addr)) {
        CORONET_ERROR("unable to resolve {}", host);
        return 1;
    }
    // Set port separately — resolve() returns a generic sockaddr.
    addr = coronet::net::InetAddress(addr.ip(), port);

    coronet::tcp::TcpClient client(&loop, addr, "EchoClient");
    client.enable_retry(true);

    client.set_connection_callback([&](const coronet::TcpConnectionPtr& c) {
        if (c->connected()) {
            CORONET_INFO("connected to {}", c->peer_addr().ip_port());
            c->send("hello from coronet\n");
        } else {
            CORONET_INFO("disconnected");
            loop.quit();
        }
    });
    client.set_message_callback(
        [](const coronet::TcpConnectionPtr& c, coronet::net::Buffer* buf,
           coronet::Timestamp) {
            std::cout << "<- " << buf->retrieve_all_as_string();
            c->shutdown();
        });

    client.connect();
    loop.loop();
    return 0;
}
