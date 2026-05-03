// SPDX-License-Identifier: MIT
#pragma once

#include "coronet/base/macros.hpp"
#include "coronet/base/types.hpp"
#include "coronet/net/inet_address.hpp"

namespace coronet::net {

/// RAII wrapper around an OS file descriptor representing a socket.
///
/// `Socket` owns the fd; move-only. Users who want non-owning access should
/// take an int from `fd()`.
class Socket {
public:
    Socket() = default;
    explicit Socket(int fd) noexcept : fd_{fd} {}
    ~Socket();

    CORONET_DISALLOW_COPY(Socket)

    Socket(Socket&& other) noexcept : fd_{other.release()} {}
    Socket& operator=(Socket&& other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    [[nodiscard]] int  fd()    const noexcept { return fd_; }
    [[nodiscard]] bool valid() const noexcept { return fd_ >= 0; }

    /// Release ownership and return the raw fd.
    int release() noexcept {
        int tmp = fd_;
        fd_     = -1;
        return tmp;
    }
    /// Replace the owned fd (closing the old one if different).
    void reset(int new_fd = -1) noexcept;

    // --------------- factory helpers ---------------
    [[nodiscard]] static Socket create_tcp(bool ipv6 = false);
    [[nodiscard]] static Socket create_nonblocking_tcp(bool ipv6 = false);

    // --------------- high-level ops ----------------
    bool bind(const InetAddress& addr)  noexcept;
    bool listen(int backlog = 1024)     noexcept;
    int  accept(InetAddress* peer)      noexcept;  // returns new non-blocking fd
    bool connect(const InetAddress& to) noexcept;

    void set_tcp_nodelay(bool on)      noexcept;
    void set_reuse_addr(bool on)       noexcept;
    void set_reuse_port(bool on)       noexcept;
    void set_keep_alive(bool on)       noexcept;
    void set_nonblocking_cloexec()     noexcept;

    [[nodiscard]] int take_error() noexcept;  // SO_ERROR (and clear)

    void shutdown_write() noexcept;
    void close()          noexcept;

private:
    int fd_{-1};
};

}  // namespace coronet::net
