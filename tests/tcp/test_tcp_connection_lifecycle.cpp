// SPDX-License-Identifier: MIT
//
// Narrow smoke test: start & stop a TcpServer on a loopback ephemeral
// port without opening a real connection. Full round-trip testing lives
// in tests/integration/.
//
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "coronet/event/event_loop.hpp"
#include "coronet/net/inet_address.hpp"
#include "coronet/tcp/tcp_server.hpp"

using coronet::event::EventLoop;
using coronet::net::InetAddress;
using coronet::tcp::TcpServer;

TEST(TcpServer, StartAndQuitWithoutConnections) {
    std::atomic<EventLoop*> loop_ptr{nullptr};
    std::mutex              m;
    std::condition_variable cv;

    std::thread io([&] {
        EventLoop   loop;
        InetAddress addr(0, /*loopback*/ true);
        TcpServer   server(&loop, addr, "LifecycleSrv");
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
        cv.wait_for(lk, std::chrono::seconds(1),
                    [&] { return loop_ptr.load() != nullptr; });
    }
    ASSERT_NE(loop_ptr.load(), nullptr);

    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    loop_ptr.load()->quit();
    io.join();
    SUCCEED();
}
