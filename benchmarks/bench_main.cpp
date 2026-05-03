// SPDX-License-Identifier: MIT
#include <benchmark/benchmark.h>

#include "coronet/log/logger.hpp"

int main(int argc, char** argv) {
    coronet::log::init("coronet-bench", coronet::log::Level::off);
    ::benchmark::Initialize(&argc, argv);
    if (::benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;
    ::benchmark::RunSpecifiedBenchmarks();
    ::benchmark::Shutdown();
    return 0;
}
