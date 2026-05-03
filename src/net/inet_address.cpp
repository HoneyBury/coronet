// SPDX-License-Identifier: MIT
#include "coronet/net/inet_address.hpp"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>

#include <array>
#include <cstring>

#include <fmt/format.h>

#include "coronet/net/endian.hpp"

namespace coronet::net {

namespace {

void fill_v4(sockaddr_in& a, u32 ip_net, u16 port) {
    std::memset(&a, 0, sizeof(a));
    a.sin_family      = AF_INET;
    a.sin_port        = endian::host_to_network(port);
    a.sin_addr.s_addr = ip_net;
}

void fill_v6(sockaddr_in6& a, const in6_addr& ip, u16 port) {
    std::memset(&a, 0, sizeof(a));
    a.sin6_family = AF_INET6;
    a.sin6_port   = endian::host_to_network(port);
    a.sin6_addr   = ip;
}

}  // namespace

InetAddress::InetAddress(u16 port, bool loopback_only, bool ipv6) {
    if (ipv6) {
        sockaddr_in6 a{};
        const in6_addr ip = loopback_only ? in6addr_loopback : in6addr_any;
        fill_v6(a, ip, port);
        std::memcpy(&storage_, &a, sizeof(a));
    } else {
        sockaddr_in a{};
        const u32   ip_net = endian::host_to_network(
            loopback_only ? INADDR_LOOPBACK : INADDR_ANY);
        fill_v4(a, ip_net, port);
        std::memcpy(&storage_, &a, sizeof(a));
    }
}

InetAddress::InetAddress(std::string_view ip, u16 port, bool ipv6) {
    if (ipv6) {
        sockaddr_in6 a{};
        a.sin6_family = AF_INET6;
        a.sin6_port   = endian::host_to_network(port);
        const std::string ip_s(ip);
        if (::inet_pton(AF_INET6, ip_s.c_str(), &a.sin6_addr) != 1) {
            // Leave as zero; caller can check family later.
        }
        std::memcpy(&storage_, &a, sizeof(a));
    } else {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port   = endian::host_to_network(port);
        const std::string ip_s(ip);
        if (::inet_pton(AF_INET, ip_s.c_str(), &a.sin_addr) != 1) {
            // Leave as zero.
        }
        std::memcpy(&storage_, &a, sizeof(a));
    }
}

InetAddress::InetAddress(const sockaddr_in& addr) noexcept {
    std::memcpy(&storage_, &addr, sizeof(addr));
}

InetAddress::InetAddress(const sockaddr_in6& addr) noexcept {
    std::memcpy(&storage_, &addr, sizeof(addr));
}

socklen_t InetAddress::sockaddr_len() const noexcept {
    return family() == AF_INET6 ? sizeof(sockaddr_in6) : sizeof(sockaddr_in);
}

std::string InetAddress::ip() const {
    std::array<char, INET6_ADDRSTRLEN> buf{};
    if (family() == AF_INET) {
        const auto* v4 = reinterpret_cast<const sockaddr_in*>(&storage_);
        ::inet_ntop(AF_INET, &v4->sin_addr, buf.data(), buf.size());
    } else {
        const auto* v6 = reinterpret_cast<const sockaddr_in6*>(&storage_);
        ::inet_ntop(AF_INET6, &v6->sin6_addr, buf.data(), buf.size());
    }
    return {buf.data()};
}

u16 InetAddress::port() const noexcept {
    const auto* v4 = reinterpret_cast<const sockaddr_in*>(&storage_);
    return endian::network_to_host(v4->sin_port);
}

u32 InetAddress::ipv4_net() const noexcept {
    const auto* v4 = reinterpret_cast<const sockaddr_in*>(&storage_);
    return v4->sin_addr.s_addr;
}

std::string InetAddress::ip_port() const {
    if (family() == AF_INET6) {
        return fmt::format("[{}]:{}", ip(), port());
    }
    return fmt::format("{}:{}", ip(), port());
}

bool InetAddress::resolve(std::string_view hostname, InetAddress* out) {
    if (out == nullptr) {
        return false;
    }
    addrinfo  hints{};
    addrinfo* result = nullptr;
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    const std::string host_s(hostname);
    if (::getaddrinfo(host_s.c_str(), nullptr, &hints, &result) != 0 || result == nullptr) {
        return false;
    }

    const auto* ai = result;
    if (ai->ai_family == AF_INET) {
        *out = InetAddress{*reinterpret_cast<const sockaddr_in*>(ai->ai_addr)};
    } else {
        *out = InetAddress{*reinterpret_cast<const sockaddr_in6*>(ai->ai_addr)};
    }
    ::freeaddrinfo(result);
    return true;
}

}  // namespace coronet::net
