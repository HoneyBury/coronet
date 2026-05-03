// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include <cstdint>

#include "coronet/net/endian.hpp"

using namespace coronet::net::endian;

TEST(Endian, Byteswap16) {
    EXPECT_EQ(byteswap<std::uint16_t>(0x1234), 0x3412);
}

TEST(Endian, Byteswap32) {
    EXPECT_EQ(byteswap<std::uint32_t>(0xDEADBEEFu), 0xEFBEADDEu);
}

TEST(Endian, Byteswap64) {
    EXPECT_EQ(byteswap<std::uint64_t>(0x0123456789ABCDEFull),
              0xEFCDAB8967452301ull);
}

TEST(Endian, HostNetworkRoundtrip) {
    const std::uint32_t x = 0xCAFEBABEu;
    EXPECT_EQ(network_to_host(host_to_network(x)), x);
}
