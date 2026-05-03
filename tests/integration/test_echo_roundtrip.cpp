// SPDX-License-Identifier: MIT
//
// Integration test — start a one-shot echo server on a loopback ephemeral
// port, connect with a raw socket, verify the payload is echoed back.
// Exercises TcpServer, Acceptor, EventLoop and Buffer together.
//
#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>

#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"
#include "coronet/net/buffer.hpp"
#include "coronet/net/inet_address.hpp"
#include "coronet/tcp/tcp_connection.hpp"
#include "coronet/tcp/tcp_server.hpp"

using coronet::event::EventLoop;
using coronet::net::InetAddress;
using coronet::tcp::TcpServer;

namespace {

int reserve_loopback_port() {
    const int s = ::socket(AF_INET, SOCK_STREAM, 0);
    EXPECT_GE(s, 0);
    sockaddr_in a{};
    a.sin_family      = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port        = 0;
    EXPECT_EQ(::bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)), 0);
    socklen_t len = sizeof(a);
    EXPECT_EQ(::getsockname(s, reinterpret_cast<sockaddr*>(&a), &len), 0);
    const int port = ntohs(a.sin_port);
    ::close(s);
    return port;
}

}  // namespace

TEST(EchoRoundtrip, SingleMessage) {
    const int port = reserve_loopback_port();

    std::atomic<EventLoop*> loop_ptr{nullptr};
    std::mutex              m;
    std::condition_variable cv;

    std::thread io([&] {
        EventLoop loop;
        TcpServer server(&loop,
                         InetAddress(static_cast<std::uint16_t>(port), true),
                         "EchoSrv");
        server.set_message_callback(
            [](const coronet::TcpConnectionPtr& c, coronet::net::Buffer* b,
               coronet::Timestamp) {
                c->send(b->retrieve_all_as_string());
            });
        server.start();

        {
            std::lock_guard<std::mutex> lk(m);
            loop_ptr.store(&loop);
        }
        cv.notify_one();
        loop.loop();
    });

    {
        std::unique_lock<std::mutex> lk(m);
        cv.wait_for(lk, std::chrono::seconds(2),
                    [&] { return loop_ptr.load() != nullptr; });
    }
    ASSERT_NE(loop_ptr.load(), nullptr);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    const int client = ::socket(AF_INET, SOCK_STREAM, 0);
    ASSERT_GE(client, 0);
    sockaddr_in a{};
    a.sin_family      = AF_INET;
    a.sin_port        = htons(static_cast<std::uint16_t>(port));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    ASSERT_EQ(::connect(client, reinterpret_cast<sockaddr*>(&a), sizeof(a)), 0)
        << "connect: " << std::strerror(errno);

    const char payload[] = "coronet-ping";
    ASSERT_EQ(::send(client, payload, sizeof(payload) - 1, 0),
              static_cast<ssize_t>(sizeof(payload) - 1));

    char         buf[64] = {};
    const ssize_t n = ::recv(client, buf, sizeof(buf) - 1, 0);
    EXPECT_GT(n, 0);
    EXPECT_STREQ(buf, "coronet-ping");
    ::close(client);

    loop_ptr.load()->quit();
    io.join();
}
