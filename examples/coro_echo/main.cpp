// SPDX-License-Identifier: MIT
//
// Coroutine-style echo server demonstrating coronet's C++20 awaitable
// bridge. Each accepted connection is handled by its own lightweight
// coroutine that alternates fd_readable()/fd_writable() awaits.
//
// Main-body line count (excluding comments and blank lines): < 50.
//
#include <sys/socket.h>
#include <unistd.h>

#include <array>
#include <cstring>

#include <coronet/coro/awaitable.hpp>
#include <coronet/coro/spawn.hpp>
#include <coronet/coro/task.hpp>
#include <coronet/event/event_loop.hpp>
#include <coronet/log/logger.hpp>
#include <coronet/net/inet_address.hpp>
#include <coronet/net/socket.hpp>

using namespace coronet;

static coro::Task<> handle_client(event::EventLoop& loop, int fd) {
    std::array<char, 4096> buf{};
    for (;;) {
        co_await coro::fd_readable(loop, fd);
        const ssize_t n = ::recv(fd, buf.data(), buf.size(), 0);
        if (n <= 0) break;

        std::size_t off = 0;
        while (off < static_cast<std::size_t>(n)) {
            const ssize_t w = ::send(fd, buf.data() + off, static_cast<std::size_t>(n) - off, MSG_NOSIGNAL);
            if (w > 0) {
                off += static_cast<std::size_t>(w);
            } else if (w < 0 && errno == EAGAIN) {
                co_await coro::fd_writable(loop, fd);
            } else {
                goto done;
            }
        }
    }
done:
    ::close(fd);
    CORONET_INFO("coro-echo: connection {} closed", fd);
}

static coro::Task<> accept_loop(event::EventLoop& loop, int listen_fd) {
    for (;;) {
        co_await coro::fd_readable(loop, listen_fd);
        while (true) {
            const int fd = ::accept4(listen_fd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
            if (fd < 0) {
                if (errno == EAGAIN) break;
                CORONET_ERROR("accept4: {}", std::strerror(errno));
                break;
            }
            coronet::coro::spawn_on_loop(loop, handle_client(loop, fd));
        }
    }
}

int main(int argc, char* argv[]) {
    log::init("coro-echo", log::Level::info);
    const std::uint16_t port = argc > 1 ? static_cast<std::uint16_t>(std::atoi(argv[1])) : 10007;

    auto listener = net::Socket::create_nonblocking_tcp(/*v6=*/false);
    listener.set_reuse_addr(true);
    listener.bind(net::InetAddress(port, /*loopback*/ false));
    listener.listen();

    event::EventLoop loop;
    coronet::coro::spawn_on_loop(loop, accept_loop(loop, listener.fd()));
    CORONET_INFO("coro-echo listening on :{}", port);
    loop.loop();
    return 0;
}
