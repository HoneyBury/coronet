// SPDX-License-Identifier: MIT
//
// coronet — umbrella header.
//
// Include this single header to pull in the public API of coronet.
// Note: prefer to include the specific sub-headers in production code
//       to keep your own compile times lean.
//
#pragma once

#include "coronet/version.hpp"

#include "coronet/base/macros.hpp"
#include "coronet/base/noncopyable.hpp"
#include "coronet/base/timestamp.hpp"
#include "coronet/base/types.hpp"

#include "coronet/log/logger.hpp"

#include "coronet/net/buffer.hpp"
#include "coronet/net/endian.hpp"
#include "coronet/net/inet_address.hpp"
#include "coronet/net/socket.hpp"

#include "coronet/event/channel.hpp"
#include "coronet/event/event_loop.hpp"
#include "coronet/event/poller.hpp"

#include "coronet/timer/timer.hpp"
#include "coronet/timer/timer_id.hpp"

#include "coronet/tcp/tcp_client.hpp"
#include "coronet/tcp/tcp_connection.hpp"
#include "coronet/tcp/tcp_server.hpp"

#include "coronet/coro/task.hpp"
