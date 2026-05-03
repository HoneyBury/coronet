// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace coronet {

// ----- Common integer aliases ---------------------------------------
using u8  = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i8  = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

using usize = std::size_t;
using ssize = std::ptrdiff_t;

class Timestamp;

}  // namespace coronet

// ----- Forward declarations -----------------------------------------
namespace coronet::tcp   { class TcpConnection; class TcpServer; class TcpClient; }
namespace coronet::net   { class Buffer; }
namespace coronet::event { class EventLoop; }

namespace coronet {

using TcpConnection    = tcp::TcpConnection;
using TcpConnectionPtr = std::shared_ptr<tcp::TcpConnection>;

// ----- Public callback signatures ------------------------------------
using ConnectionCallback    = std::function<void(const TcpConnectionPtr&)>;
using CloseCallback         = std::function<void(const TcpConnectionPtr&)>;
using WriteCompleteCallback = std::function<void(const TcpConnectionPtr&)>;
using HighWaterMarkCallback = std::function<void(const TcpConnectionPtr&, usize)>;
using MessageCallback       =
    std::function<void(const TcpConnectionPtr&, net::Buffer*, Timestamp)>;
using TimerCallback         = std::function<void()>;

}  // namespace coronet
