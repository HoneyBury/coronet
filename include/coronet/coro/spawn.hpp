// SPDX-License-Identifier: MIT
#pragma once

#include <coroutine>
#include <exception>
#include <memory>
#include <utility>

#include "coronet/coro/task.hpp"
#include "coronet/event/event_loop.hpp"
#include "coronet/log/logger.hpp"

namespace coronet::coro {

namespace detail {

/// A top-level coroutine whose frame owns itself: initial_suspend runs
/// eagerly and final_suspend destroys. Used as the "root" of detached
/// fire-and-forget coroutines scheduled onto an EventLoop.
struct detached_task {
    struct promise_type {
        detached_task get_return_object() noexcept { return {}; }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend()   noexcept { return {}; }
        void               return_void()     noexcept {}
        void unhandled_exception() noexcept {
            try {
                std::rethrow_exception(std::current_exception());
            } catch (const std::exception& e) {
                CORONET_ERROR("detached coroutine threw: {}", e.what());
            } catch (...) {
                CORONET_ERROR("detached coroutine threw unknown exception");
            }
        }
    };
};

/// Wraps a lazy Task<> so that co_await-ing it triggers `initial_suspend`
/// → resume, giving the task a place to run.
inline detached_task run_detached(Task<> task) {
    co_await std::move(task);
}

}  // namespace detail

/// Schedule `task` to run on `loop`. The task and its coroutine frame
/// are kept alive by the generated `detached_task` root until completion.
///
/// This is the primary way to hand a coroutine off to coronet's I/O
/// thread: it's safe from any thread because the handoff goes through
/// EventLoop::run_in_loop.
inline void spawn_on_loop(event::EventLoop& loop, Task<> task) {
    // Task<> is move-only; EventLoop::Functor is std::function which is
    // copy-constructible only, so wrap in shared_ptr for transport.
    auto holder = std::make_shared<Task<>>(std::move(task));
    loop.run_in_loop(
        [holder] { detail::run_detached(std::move(*holder)); });
}

}  // namespace coronet::coro
