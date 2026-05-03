# ======================================================================
#  coronet — micro benchmarks.
# ======================================================================
add_executable(coronet_bench
    bench_main.cpp
    bench_buffer.cpp
    bench_event_loop.cpp
    bench_timer.cpp
)

target_link_libraries(coronet_bench
    PRIVATE
        coronet::coronet
        benchmark::benchmark
)

target_compile_features(coronet_bench PRIVATE cxx_std_20)
coronet_add_warnings(coronet_bench PRIVATE)
