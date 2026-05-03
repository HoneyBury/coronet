// SPDX-License-Identifier: MIT
#include <benchmark/benchmark.h>

#include <string>

#include "coronet/net/buffer.hpp"

using coronet::net::Buffer;

static void BM_BufferAppendSmall(benchmark::State& state) {
    const std::string payload(static_cast<std::size_t>(state.range(0)), 'x');
    for (auto _ : state) {
        Buffer b;
        b.append(payload);
        benchmark::DoNotOptimize(b.peek());
    }
    state.SetBytesProcessed(static_cast<int64_t>(state.iterations()) * state.range(0));
}
BENCHMARK(BM_BufferAppendSmall)->Arg(64)->Arg(1024)->Arg(16 * 1024);

static void BM_BufferAppendRetrieve(benchmark::State& state) {
    const std::string payload(static_cast<std::size_t>(state.range(0)), 'y');
    Buffer            b;
    for (auto _ : state) {
        b.append(payload);
        b.retrieve_all();
    }
    state.SetBytesProcessed(static_cast<int64_t>(state.iterations()) * state.range(0));
}
BENCHMARK(BM_BufferAppendRetrieve)->Arg(64)->Arg(1024)->Arg(16 * 1024)->Arg(256 * 1024);
