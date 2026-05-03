// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include <utility>

#include "coronet/net/inet_address.hpp"
#include "coronet/net/socket.hpp"

using coronet::net::InetAddress;
using coronet::net::Socket;

TEST(Socket, CreateNonblockingIsValid) {
    auto s = Socket::create_nonblocking_tcp();
    EXPECT_TRUE(s.valid());
    EXPECT_GE(s.fd(), 0);
}

TEST(Socket, MoveTransfersOwnership) {
    auto s1 = Socket::create_nonblocking_tcp();
    const int fd = s1.fd();
    Socket s2 = std::move(s1);
    EXPECT_FALSE(s1.valid());  // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(s2.fd(), fd);
}

TEST(Socket, BindListenEphemeral) {
    auto s = Socket::create_nonblocking_tcp();
    s.set_reuse_addr(true);
    InetAddress addr(0, /*loopback*/ true);
    EXPECT_TRUE(s.bind(addr));
    EXPECT_TRUE(s.listen());
}
