// SPDX-License-Identifier: MIT
//
// Translation unit placeholder so the `coro` module has a .cpp file
// visible to the build system. All current logic is header-only; the
// future scheduler-bridging code (EventLoop-backed awaitables) will
// land here.
//
#include "coronet/coro/task.hpp"

namespace coronet::coro {
// intentionally empty
}  // namespace coronet::coro
