// SPDX-License-Identifier: MIT
#pragma once

#include <coroutine>
#include <exception>
#include <type_traits>
#include <utility>

namespace coronet::coro {

// ---------------------------------------------------------------------
//  Task<T>
//
//  Minimal lazy-started coroutine type that returns a single value T
//  (or void). Intended as a starting point for higher-level primitives
//  (TcpConnection::read_awaitable(), sleep_for(), when_all(), ...).
//
//  This is not a scheduler — bridging `co_await` to EventLoop is done
//  by custom awaitables implemented on top of coronet::event::Channel.
// ---------------------------------------------------------------------

namespace detail {

template <class T>
struct promise_value {
    T            value{};
    void         return_value(T v) { value = std::move(v); }
    T            result() && { return std::move(value); }
};

template <>
struct promise_value<void> {
    void return_void() {}
    void result() {}
};

template <class T>
struct task_promise : promise_value<T> {
    std::exception_ptr      exception;
    std::coroutine_handle<> continuation{};

    struct final_awaitable {
        bool await_ready() const noexcept { return false; }
        template <class P>
        std::coroutine_handle<> await_suspend(std::coroutine_handle<P> h) noexcept {
            auto cont = h.promise().continuation;
            return cont ? cont : std::noop_coroutine();
        }
        void await_resume() noexcept {}
    };

    auto get_return_object();
    std::suspend_always initial_suspend() noexcept { return {}; }
    final_awaitable     final_suspend()   noexcept { return {}; }
    void                unhandled_exception() { exception = std::current_exception(); }
};

}  // namespace detail

template <class T = void>
class [[nodiscard]] Task {
public:
    using promise_type = detail::task_promise<T>;
    using handle_type  = std::coroutine_handle<promise_type>;

    Task() = default;
    explicit Task(handle_type h) noexcept : handle_{h} {}

    Task(Task&& other) noexcept : handle_{std::exchange(other.handle_, {})} {}
    Task& operator=(Task&& other) noexcept {
        if (this != &other) {
            if (handle_) handle_.destroy();
            handle_ = std::exchange(other.handle_, {});
        }
        return *this;
    }
    Task(const Task&)            = delete;
    Task& operator=(const Task&) = delete;

    ~Task() { if (handle_) handle_.destroy(); }

    bool done() const noexcept { return !handle_ || handle_.done(); }

    struct awaiter {
        handle_type h;
        bool        await_ready() const noexcept { return !h || h.done(); }
        std::coroutine_handle<> await_suspend(std::coroutine_handle<> cont) noexcept {
            h.promise().continuation = cont;
            return h;
        }
        decltype(auto) await_resume() {
            if (h.promise().exception) std::rethrow_exception(h.promise().exception);
            if constexpr (std::is_void_v<T>) {
                h.promise().result();
            } else {
                return std::move(h.promise()).result();
            }
        }
    };

    awaiter operator co_await() const& noexcept { return awaiter{handle_}; }
    awaiter operator co_await() &&     noexcept { return awaiter{handle_}; }

    handle_type handle() const noexcept { return handle_; }

private:
    handle_type handle_{};
};

namespace detail {
template <class T>
auto task_promise<T>::get_return_object() {
    return Task<T>{Task<T>::handle_type::from_promise(*this)};
}
}  // namespace detail

}  // namespace coronet::coro
