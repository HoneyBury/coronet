// SPDX-License-Identifier: MIT
//
// Multi-threaded integration test: TcpServer with 4 I/O worker loops
// handling 8 concurrent echo clients, each sending 128 messages.
// Verifies the EventLoopThreadPool round-robin dispatch and the full
// TcpConnection send/receive path.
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
#include <string>
#include <thread>
#include <vector>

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

// Synchronous client: send `n_msgs` messages of `payload`, receive each echo,
// verify content, return number of successful round-trips.
int run_client(std::uint16_t port, int n_msgs, const std::string& payload) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    EXPECT_GE(fd, 0);

    sockaddr_in a{};
    a.sin_family      = AF_INET;
    a.sin_port        = htons(port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0) {
        ADD_FAILURE() << "connect: " << std::strerror(errno);
        ::close(fd);
        return 0;
    }

    int ok = 0;
    for (int i = 0; i < n_msgs; ++i) {
        ssize_t sent = ::send(fd, payload.data(), payload.size(), 0);
        if (sent != static_cast<ssize_t>(payload.size())) break;

        std::string recv_buf;
        recv_buf.reserve(payload.size());
        while (recv_buf.size() < payload.size()) {
            char         tmp[512];
            const ssize_t n = ::recv(fd, tmp, sizeof(tmp), 0);
            if (n <= 0) break;
            recv_buf.append(tmp, static_cast<std::size_t>(n));
        }
        if (recv_buf == payload) ++ok;
    }
    ::close(fd);
    return ok;
}

}  // namespace

TEST(EchoMultithread, FourWorkersEightClients) {
    const int port = reserve_loopback_port();

    std::atomic<EventLoop*> loop_ptr{nullptr};
    std::atomic<int>        active_connections{0};
    std::mutex              m;
    std::condition_variable cv;

    std::thread io([&] {
        EventLoop loop;
        TcpServer server(&loop,
                         InetAddress(static_cast<std::uint16_t>(port), true),
                         "EchoMT");
        server.set_thread_num(4);

        server.set_connection_callback([&](const coronet::TcpConnectionPtr& c) {
            if (c->connected()) active_connections.fetch_add(1);
            else                active_connections.fetch_sub(1);
        });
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

    constexpr int kClients        = 8;
    constexpr int kMessagesPerCli = 128;
    const std::string payload(256, 'A');

    std::vector<std::thread> clients;
    std::atomic<int>         total_ok{0};
    clients.reserve(kClients);
    for (int i = 0; i < kClients; ++i) {
        clients.emplace_back([&] {
            total_ok.fetch_add(run_client(
                static_cast<std::uint16_t>(port), kMessagesPerCli, payload));
        });
    }
    for (auto& t : clients) t.join();

    EXPECT_EQ(total_ok.load(), kClients * kMessagesPerCli);

    loop_ptr.load()->quit();
    io.join();
}
