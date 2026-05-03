// SPDX-License-Identifier: MIT
//
// Benchmarks timer scheduling throughput. Since timers actually fire
// during the run, we cap the interval to something much larger than
// the benchmark duration so the timerfd stays quiet.
//
#include <benchmark/benchmark.h>

#include <atomic>
#include <chrono>
#include <thread>

#include "coronet/event/event_loop.hpp"

using coronet::event::EventLoop;

static void BM_TimerAddFromOtherThread(benchmark::State& state) {
    EventLoop         loop;
    std::atomic<bool> ready{false};
    std::thread       io([&] {
        ready = true;
        loop.loop();
    });
    while (!ready) std::this_thread::yield();

    for (auto _ : state) {
        auto id = loop.run_after(std::chrono::hours(1), [] {});
        loop.cancel(id);
    }

    loop.quit();
    io.join();
}
BENCHMARK(BM_TimerAddFromOtherThread);
