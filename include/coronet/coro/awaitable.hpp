// SPDX-License-Identifier: MIT
#pragma once

#include <coroutine>

#include "coronet/base/types.hpp"

namespace coronet::coro {

// Placeholder for future EventLoop-backed awaitables
// (read_awaitable, write_awaitable, sleep_awaitable ...).
// See docs/DEVELOPMENT_PLAN.md §"Milestone: Coroutines".

struct suspend_never_resume_on_loop {
    bool await_ready() const noexcept { return false; }
    void await_suspend(std::coroutine_handle<>) const noexcept {}
    void await_resume() const noexcept {}
};

}  // namespace coronet::coro
