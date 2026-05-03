// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include <string>

#include "coronet/net/buffer.hpp"

using coronet::net::Buffer;

TEST(Buffer, StartsEmpty) {
    Buffer b;
    EXPECT_EQ(b.readable_bytes(), 0u);
    EXPECT_EQ(b.writable_bytes(), Buffer::kInitialSize);
    EXPECT_EQ(b.prependable_bytes(), Buffer::kPrependSize);
}

TEST(Buffer, AppendAndRetrieve) {
    Buffer b;
    b.append("hello", 5);
    EXPECT_EQ(b.readable_bytes(), 5u);
    EXPECT_EQ(b.retrieve_as_string(5), "hello");
    EXPECT_EQ(b.readable_bytes(), 0u);
}

TEST(Buffer, GrowsForLargeAppend) {
    Buffer b(64);
    const std::string big(10 * 1024, 'x');
    b.append(big);
    EXPECT_EQ(b.readable_bytes(), big.size());
    EXPECT_EQ(b.retrieve_all_as_string(), big);
}

TEST(Buffer, PrependLeavesReadableIntact) {
    Buffer b;
    b.append("World", 5);
    const char prefix[] = "Hello ";
    b.prepend(prefix, sizeof(prefix) - 1);
    EXPECT_EQ(b.retrieve_all_as_string(), "Hello World");
}

TEST(Buffer, ViewReflectsReadableBytes) {
    Buffer b;
    b.append("abcdef");
    EXPECT_EQ(b.view(), "abcdef");
    b.retrieve(3);
    EXPECT_EQ(b.view(), "def");
}
