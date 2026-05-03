// SPDX-License-Identifier: MIT
#include "coronet/net/socket.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>

#include "coronet/log/logger.hpp"

namespace coronet::net {

Socket::~Socket() { close(); }

void Socket::reset(int new_fd) noexcept {
    if (fd_ >= 0 && fd_ != new_fd) {
        ::close(fd_);
    }
    fd_ = new_fd;
}

void Socket::close() noexcept {
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

Socket Socket::create_tcp(bool ipv6) {
    const int family = ipv6 ? AF_INET6 : AF_INET;
    const int fd     = ::socket(family, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) {
        CORONET_ERROR("socket() failed: {}", std::strerror(errno));
    }
    return Socket{fd};
}

Socket Socket::create_nonblocking_tcp(bool ipv6) {
    const int family = ipv6 ? AF_INET6 : AF_INET;
    const int fd     = ::socket(family, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
                                IPPROTO_TCP);
    if (fd < 0) {
        CORONET_ERROR("socket() failed: {}", std::strerror(errno));
    }
    return Socket{fd};
}

bool Socket::bind(const InetAddress& addr) noexcept {
    if (::bind(fd_, addr.sockaddr_ptr(), addr.sockaddr_len()) == 0) {
        return true;
    }
    CORONET_ERROR("bind({}) failed: {}", addr.ip_port(), std::strerror(errno));
    return false;
}

bool Socket::listen(int backlog) noexcept {
    if (::listen(fd_, backlog) == 0) {
        return true;
    }
    CORONET_ERROR("listen() failed: {}", std::strerror(errno));
    return false;
}

int Socket::accept(InetAddress* peer) noexcept {
    sockaddr_storage storage{};
    socklen_t        len   = sizeof(storage);
    const int        connfd = ::accept4(
        fd_, reinterpret_cast<sockaddr*>(&storage), &len,
        SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (connfd < 0) {
        if (errno != EAGAIN && errno != EINTR) {  // EAGAIN == EWOULDBLOCK on Linux
            CORONET_ERROR("accept4() failed: {}", std::strerror(errno));
        }
        return -1;
    }
    if (peer != nullptr) {
        if (storage.ss_family == AF_INET6) {
            *peer = InetAddress{*reinterpret_cast<const sockaddr_in6*>(&storage)};
        } else {
            *peer = InetAddress{*reinterpret_cast<const sockaddr_in*>(&storage)};
        }
    }
    return connfd;
}

bool Socket::connect(const InetAddress& to) noexcept {
    return ::connect(fd_, to.sockaddr_ptr(), to.sockaddr_len()) == 0 || errno == EINPROGRESS;
}

void Socket::set_tcp_nodelay(bool on) noexcept {
    const int v = on ? 1 : 0;
    ::setsockopt(fd_, IPPROTO_TCP, TCP_NODELAY, &v, sizeof(v));
}
void Socket::set_reuse_addr(bool on) noexcept {
    const int v = on ? 1 : 0;
    ::setsockopt(fd_, SOL_SOCKET, SO_REUSEADDR, &v, sizeof(v));
}
void Socket::set_reuse_port(bool on) noexcept {
    const int v = on ? 1 : 0;
    ::setsockopt(fd_, SOL_SOCKET, SO_REUSEPORT, &v, sizeof(v));
}
void Socket::set_keep_alive(bool on) noexcept {
    const int v = on ? 1 : 0;
    ::setsockopt(fd_, SOL_SOCKET, SO_KEEPALIVE, &v, sizeof(v));
}

void Socket::set_nonblocking_cloexec() noexcept {
    int flags = ::fcntl(fd_, F_GETFL, 0);
    ::fcntl(fd_, F_SETFL, flags | O_NONBLOCK);
    flags = ::fcntl(fd_, F_GETFD, 0);
    ::fcntl(fd_, F_SETFD, flags | FD_CLOEXEC);
}

int Socket::take_error() noexcept {
    int       err = 0;
    socklen_t len = sizeof(err);
    if (::getsockopt(fd_, SOL_SOCKET, SO_ERROR, &err, &len) < 0) {
        return errno;
    }
    return err;
}

void Socket::shutdown_write() noexcept {
    if (::shutdown(fd_, SHUT_WR) < 0) {
        CORONET_ERROR("shutdown(SHUT_WR) failed: {}", std::strerror(errno));
    }
}

}  // namespace coronet::net
