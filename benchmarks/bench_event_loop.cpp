// SPDX-License-Identifier: MIT
#include <benchmark/benchmark.h>

#include <atomic>
#include <thread>

#include "coronet/event/event_loop.hpp"

using coronet::event::EventLoop;

static void BM_EventLoopWakeupRoundtrip(benchmark::State& state) {
    EventLoop         loop;
    std::atomic<bool> ready{false};
    std::thread       io([&] {
        ready = true;
        loop.loop();
    });
    while (!ready.load()) { std::this_thread::yield(); }

    for (auto _ : state) {
        std::atomic<bool> done{false};
        loop.queue_in_loop([&] { done = true; });
        while (!done.load()) { std::this_thread::yield(); }
    }

    loop.quit();
    io.join();
}
BENCHMARK(BM_EventLoopWakeupRoundtrip);
