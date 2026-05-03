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

TEST(Buffer, IntCodecRoundtrip) {
    Buffer b;
    b.append_int8(static_cast<coronet::i8>(0x12));
    b.append_int16(static_cast<coronet::i16>(0x3456));
    b.append_int32(0x789ABCDE);
    b.append_int64(static_cast<coronet::i64>(0x0102030405060708LL));

    EXPECT_EQ(b.read_int8(),  static_cast<coronet::i8>(0x12));
    EXPECT_EQ(b.read_int16(), static_cast<coronet::i16>(0x3456));
    EXPECT_EQ(b.read_int32(), 0x789ABCDE);
    EXPECT_EQ(b.read_int64(), static_cast<coronet::i64>(0x0102030405060708LL));
    EXPECT_EQ(b.readable_bytes(), 0u);
}

TEST(Buffer, PeekDoesNotAdvance) {
    Buffer b;
    const auto pattern = static_cast<coronet::i32>(0xCAFEBABEu);
    b.append_int32(pattern);
    EXPECT_EQ(static_cast<coronet::u32>(b.peek_int32()), 0xCAFEBABEu);
    EXPECT_EQ(b.readable_bytes(), 4u);
}

TEST(Buffer, PrependInt) {
    Buffer b;
    b.append("payload");
    b.prepend_int<coronet::i32>(7);
    EXPECT_EQ(b.read_int32(), 7);
    EXPECT_EQ(b.retrieve_all_as_string(), "payload");
}

TEST(Buffer, FindCrlf) {
    Buffer b;
    b.append("GET / HTTP/1.1\r\nHost: x\r\n");
    const auto* crlf = b.find_crlf();
    ASSERT_NE(crlf, nullptr);
    EXPECT_EQ(static_cast<std::size_t>(crlf - b.peek()),
              std::string_view("GET / HTTP/1.1").size());
}

TEST(Buffer, FindCrlfReturnsNullWhenAbsent) {
    Buffer b;
    b.append("no newline here");
    EXPECT_EQ(b.find_crlf(), nullptr);
}

TEST(Buffer, ShrinkReleasesMemory) {
    Buffer b;
    b.append(std::string(64 * 1024, 'x'));
    b.retrieve_all();
    EXPECT_GE(b.internal_capacity(), 64 * 1024u);
    b.shrink(0);
    EXPECT_LT(b.internal_capacity(), 64 * 1024u);
}
