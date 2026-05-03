// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include "coronet/net/inet_address.hpp"

using coronet::net::InetAddress;

TEST(InetAddress, WildcardIPv4) {
    InetAddress a(9981);
    EXPECT_EQ(a.family(), AF_INET);
    EXPECT_EQ(a.port(), 9981);
    EXPECT_EQ(a.ip(), "0.0.0.0");
    EXPECT_EQ(a.ip_port(), "0.0.0.0:9981");
}

TEST(InetAddress, LoopbackIPv4) {
    InetAddress a(8080, /*loopback*/ true);
    EXPECT_EQ(a.ip(), "127.0.0.1");
    EXPECT_EQ(a.ip_port(), "127.0.0.1:8080");
}

TEST(InetAddress, ParseStringIPv4) {
    InetAddress a("203.0.113.7", 80);
    EXPECT_EQ(a.ip(), "203.0.113.7");
    EXPECT_EQ(a.port(), 80);
    EXPECT_EQ(a.ip_port(), "203.0.113.7:80");
}

TEST(InetAddress, WildcardIPv6) {
    InetAddress a(1234, false, /*ipv6*/ true);
    EXPECT_EQ(a.family(), AF_INET6);
    EXPECT_EQ(a.port(), 1234);
}
