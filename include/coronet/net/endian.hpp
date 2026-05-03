// SPDX-License-Identifier: MIT
#pragma once

#include <bit>
#include <concepts>
#include <cstdint>

namespace coronet::net::endian {

/// Byte-swap any integral type (compile-time when possible).
template <std::integral T>
[[nodiscard]] constexpr T byteswap(T v) noexcept {
    if constexpr (sizeof(T) == 1) {
        return v;
    } else if constexpr (sizeof(T) == 2) {
        return static_cast<T>(__builtin_bswap16(static_cast<std::uint16_t>(v)));
    } else if constexpr (sizeof(T) == 4) {
        return static_cast<T>(__builtin_bswap32(static_cast<std::uint32_t>(v)));
    } else if constexpr (sizeof(T) == 8) {
        return static_cast<T>(__builtin_bswap64(static_cast<std::uint64_t>(v)));
    } else {
        static_assert(sizeof(T) <= 8, "unsupported integer width for byteswap");
        return v;
    }
}

template <std::integral T>
[[nodiscard]] constexpr T host_to_network(T v) noexcept {
    if constexpr (std::endian::native == std::endian::little) {
        return byteswap(v);
    } else {
        return v;
    }
}

template <std::integral T>
[[nodiscard]] constexpr T network_to_host(T v) noexcept {
    return host_to_network(v);  // symmetric
}

}  // namespace coronet::net::endian
