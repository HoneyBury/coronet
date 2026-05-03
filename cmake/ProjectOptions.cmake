# ======================================================================
#  coronet — user-configurable build options.
# ======================================================================
include_guard(GLOBAL)
include(CMakeDependentOption)

option(CORONET_BUILD_TESTS         "Build unit & integration tests"           ON)
option(CORONET_BUILD_EXAMPLES      "Build example programs"                   ON)
option(CORONET_BUILD_BENCHMARKS    "Build micro benchmarks"                   OFF)
option(CORONET_BUILD_DOCS          "Generate Doxygen documentation"           OFF)

option(CORONET_ENABLE_COVERAGE     "Enable code coverage instrumentation"     OFF)
option(CORONET_ENABLE_CLANG_TIDY   "Run clang-tidy as part of the build"      OFF)
option(CORONET_ENABLE_CPPCHECK     "Run cppcheck as part of the build"        OFF)
option(CORONET_ENABLE_IPO          "Enable interprocedural optimisation (LTO)" OFF)
option(CORONET_WARNINGS_AS_ERRORS  "Treat compiler warnings as errors"        ON)

set(CORONET_SANITIZER "" CACHE STRING
    "Semicolon-separated sanitizers to enable (address, thread, memory, undefined, leak)")
set_property(CACHE CORONET_SANITIZER PROPERTY STRINGS
    "" "address" "thread" "memory" "undefined" "leak" "address;undefined")

# Install-related.
# Default OFF: when using FetchContent-provided fmt/spdlog as PUBLIC deps,
# exporting coronet's install rules without also installing those deps is
# invalid. Turn ON only when fmt/spdlog are system-installed via find_package.
option(CORONET_INSTALL             "Generate install rules for coronet"       OFF)

# LTO only works on Release-like builds; disable in Debug builds automatically.
if(CORONET_ENABLE_IPO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT CORONET_IPO_OK OUTPUT CORONET_IPO_ERR)
    if(NOT CORONET_IPO_OK)
        message(WARNING "IPO/LTO requested but not supported: ${CORONET_IPO_ERR}")
        set(CORONET_ENABLE_IPO OFF)
    endif()
endif()
