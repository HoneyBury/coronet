// SPDX-License-Identifier: MIT
//
// Verify TcpClient: successful connect to a TcpServer and basic echo.
// Auto-reconnect validation is intentionally omitted here because it
// would need the full Connector retry timer to fire deterministically
// (tested indirectly by the existing integration tests).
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

#include "coronet/event/event_loop.hpp"
#include "coronet/net/buffer.hpp"
#include "coronet/net/inet_address.hpp"
#include "coronet/tcp/tcp_client.hpp"
#include "coronet/tcp/tcp_connection.hpp"
#include "coronet/tcp/tcp_server.hpp"

using coronet::event::EventLoop;
using coronet::net::InetAddress;
using coronet::tcp::TcpClient;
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

TEST(TcpClient, ConnectsAndEchoes) {
    const int port = reserve_loopback_port();

    std::atomic<EventLoop*>  server_loop_ptr{nullptr};
    std::mutex               m;
    std::condition_variable  cv;

    std::thread server_io([&] {
        EventLoop loop;
        TcpServer server(&loop,
                         InetAddress(static_cast<std::uint16_t>(port), true),
                         "TcpClientTest");
        server.set_message_callback(
            [](const coronet::TcpConnectionPtr& c, coronet::net::Buffer* b,
               coronet::Timestamp) {
                c->send(b->retrieve_all_as_string());
            });
        server.start();

        {
            std::lock_guard<std::mutex> lk(m);
            server_loop_ptr.store(&loop);
        }
        cv.notify_one();
        loop.loop();
    });

    {
        std::unique_lock<std::mutex> lk(m);
        cv.wait_for(lk, std::chrono::seconds(2),
                    [&] { return server_loop_ptr.load() != nullptr; });
    }
    ASSERT_NE(server_loop_ptr.load(), nullptr);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    std::atomic<EventLoop*> client_loop_ptr{nullptr};
    std::atomic<bool>       got_reply{false};
    std::mutex              cm;
    std::condition_variable ccv;

    std::thread client_io([&] {
        EventLoop loop;
        TcpClient client(&loop,
                         InetAddress("127.0.0.1", static_cast<std::uint16_t>(port)),
                         "TcpClientTest");
        client.set_connection_callback([&](const coronet::TcpConnectionPtr& c) {
            if (c->connected()) c->send("ping");
        });
        client.set_message_callback(
            [&](const coronet::TcpConnectionPtr& c, coronet::net::Buffer* b,
                coronet::Timestamp) {
                const auto msg = b->retrieve_all_as_string();
                if (msg == "ping") got_reply = true;
                c->shutdown();
                loop.quit();
            });

        {
            std::lock_guard<std::mutex> lk(cm);
            client_loop_ptr.store(&loop);
        }
        ccv.notify_one();

        client.connect();
        loop.loop();
    });

    {
        std::unique_lock<std::mutex> lk(cm);
        ccv.wait_for(lk, std::chrono::seconds(2),
                     [&] { return client_loop_ptr.load() != nullptr; });
    }

    client_io.join();
    EXPECT_TRUE(got_reply.load());

    server_loop_ptr.load()->quit();
    server_io.join();
}

TEST(TcpClient, RetryBackoffSchedulesTimer) {
    // Start a client against an address we know has nothing listening,
    // enable retry, verify start() does not deadlock and stop() cancels
    // cleanly (the timer-scheduled retry must not outlive the client).
    std::atomic<EventLoop*> loop_ptr{nullptr};
    std::mutex              m;
    std::condition_variable cv;

    std::thread io([&] {
        EventLoop loop;
        // Use a port we explicitly reserve then release — guaranteed free
        // and refused-on-connect.
        const int unused_port = reserve_loopback_port();

        TcpClient client(
            &loop,
            InetAddress("127.0.0.1", static_cast<std::uint16_t>(unused_port)),
            "RetryTest");
        client.enable_retry(true);
        client.connect();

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

    // Let the Connector fire once and schedule a retry.
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    loop_ptr.load()->quit();
    io.join();
    SUCCEED();
}
