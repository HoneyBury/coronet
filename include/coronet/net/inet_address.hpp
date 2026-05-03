// SPDX-License-Identifier: MIT
#pragma once

#include <netinet/in.h>
#include <sys/socket.h>

#include <string>
#include <string_view>

#include "coronet/base/types.hpp"

namespace coronet::net {

/// Thin wrapper around ::sockaddr_in / ::sockaddr_in6 with convenience
/// helpers for formatting and host/network byte-order handling.
class InetAddress {
public:
    /// Zero-initialised address (family = 0). Primarily for containers
    /// and OUT-parameter patterns.
    InetAddress() = default;

    /// Construct a wildcard (INADDR_ANY) address bound to @p port.
    explicit InetAddress(u16 port, bool loopback_only = false, bool ipv6 = false);

    /// Parse the given textual IPv4/IPv6 address "a.b.c.d" or "::1".
    InetAddress(std::string_view ip, u16 port, bool ipv6 = false);

    /// Wrap an existing ::sockaddr_in/6.
    explicit InetAddress(const sockaddr_in&  addr) noexcept;
    explicit InetAddress(const sockaddr_in6& addr) noexcept;

    [[nodiscard]] sa_family_t family() const noexcept {
        return reinterpret_cast<const sockaddr*>(&storage_)->sa_family;
    }
    [[nodiscard]] const sockaddr* sockaddr_ptr() const noexcept {
        return reinterpret_cast<const sockaddr*>(&storage_);
    }
    [[nodiscard]] sockaddr* sockaddr_ptr() noexcept {
        return reinterpret_cast<sockaddr*>(&storage_);
    }
    [[nodiscard]] socklen_t sockaddr_len() const noexcept;

    [[nodiscard]] std::string ip()         const;
    [[nodiscard]] std::string ip_port()    const;
    [[nodiscard]] u16         port()       const noexcept;
    [[nodiscard]] u32         ipv4_net()   const noexcept;  // network byte order

    /// Resolve @p hostname synchronously; returns true on success.
    [[nodiscard]] static bool resolve(std::string_view hostname, InetAddress* out);

private:
    sockaddr_storage storage_{};
};

}  // namespace coronet::net
