# ======================================================================
#  coronet — third-party dependencies via FetchContent.
#
#  Strategy:
#    1. Prefer a system-installed copy (find_package).
#    2. Fall back to FetchContent for reproducible builds.
#
#  Dependencies:
#    * fmt         : header-only-ish formatting
#    * spdlog      : fast, header-only logging (uses fmt)
#    * GoogleTest  : unit/integration tests (gtest + gmock)
#    * Benchmark   : google/benchmark for micro-benchmarks
# ======================================================================
include_guard(GLOBAL)
include(FetchContent)

set(FETCHCONTENT_QUIET FALSE)
# Allow users to pre-populate _deps via CORONET_DEPS_SOURCE_DIR.
if(DEFINED CORONET_DEPS_SOURCE_DIR)
    set(FETCHCONTENT_SOURCE_DIR_FMT       "${CORONET_DEPS_SOURCE_DIR}/fmt"        CACHE PATH "")
    set(FETCHCONTENT_SOURCE_DIR_SPDLOG    "${CORONET_DEPS_SOURCE_DIR}/spdlog"     CACHE PATH "")
    set(FETCHCONTENT_SOURCE_DIR_GOOGLETEST "${CORONET_DEPS_SOURCE_DIR}/googletest" CACHE PATH "")
    set(FETCHCONTENT_SOURCE_DIR_BENCHMARK "${CORONET_DEPS_SOURCE_DIR}/benchmark"  CACHE PATH "")
endif()

# ---- fmt -------------------------------------------------------------
find_package(fmt 9.1 QUIET)
if(NOT fmt_FOUND)
    FetchContent_Declare(
        fmt
        GIT_REPOSITORY https://github.com/fmtlib/fmt.git
        GIT_TAG        10.2.1
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(fmt)
endif()

# ---- spdlog ----------------------------------------------------------
find_package(spdlog 1.12 QUIET)
if(NOT spdlog_FOUND)
    set(SPDLOG_FMT_EXTERNAL ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
        spdlog
        GIT_REPOSITORY https://github.com/gabime/spdlog.git
        GIT_TAG        v1.13.0
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(spdlog)
endif()

# ---- GoogleTest (only when tests are on) -----------------------------
if(CORONET_BUILD_TESTS)
    find_package(GTest 1.14 QUIET)
    if(NOT GTest_FOUND)
        set(BUILD_GMOCK   ON  CACHE BOOL "" FORCE)
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG        v1.14.0
            GIT_SHALLOW    TRUE)
        FetchContent_MakeAvailable(googletest)
    endif()
endif()

# ---- Google Benchmark (only when benchmarks are on) ------------------
if(CORONET_BUILD_BENCHMARKS)
    find_package(benchmark 1.8 QUIET)
    if(NOT benchmark_FOUND)
        set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
        set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            benchmark
            GIT_REPOSITORY https://github.com/google/benchmark.git
            GIT_TAG        v1.8.3
            GIT_SHALLOW    TRUE)
        FetchContent_MakeAvailable(benchmark)
    endif()
endif()

# Threads are used pervasively.
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
