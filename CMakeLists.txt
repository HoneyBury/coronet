# ======================================================================
#  coronet — modern C++20 high-performance network library
#  Root CMake entry point.
# ======================================================================
cmake_minimum_required(VERSION 3.22)

# ----- Read version from VERSION file ---------------------------------
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" CORONET_VERSION_RAW)
string(STRIP "${CORONET_VERSION_RAW}" CORONET_VERSION_RAW)

project(coronet
    VERSION       ${CORONET_VERSION_RAW}
    DESCRIPTION   "High-performance C++20 network library built on epoll and coroutines"
    HOMEPAGE_URL  "https://github.com/your-org/coronet"
    LANGUAGES     CXX
)

# ----- Platform guard -------------------------------------------------
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR
        "coronet currently supports Linux only (detected ${CMAKE_SYSTEM_NAME}). "
        "Windows/macOS ports are on the roadmap.")
endif()

# ----- Global settings ------------------------------------------------
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

set(CMAKE_CXX_STANDARD          20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS        OFF)

# Ensure compile_commands.json is emitted for clangd / clang-tidy.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default to Release if the user does not pick one.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo
        CACHE STRING "Choose the type of build" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        "Debug" "Release" "RelWithDebInfo" "MinSizeRel")
endif()

# Position-independent code so the static library can link into shared ones.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Put all binaries / libraries in predictable locations.
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

include(ProjectOptions)
include(CompilerWarnings)
include(Sanitizers)
include(StaticAnalyzers)
include(Coverage)
include(Dependencies)

# ----- Core library ---------------------------------------------------
add_subdirectory(src)

# ----- Optional components -------------------------------------------
if(CORONET_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(CORONET_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(CORONET_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

if(CORONET_BUILD_DOCS)
    include(Doxygen)
    coronet_enable_doxygen()
endif()

# ----- Install / export ----------------------------------------------
include(InstallHelpers)
coronet_generate_install_rules()

# ----- Summary --------------------------------------------------------
message(STATUS "")
message(STATUS "==== coronet ${PROJECT_VERSION} configuration ====")
message(STATUS "  C++ standard        : C++${CMAKE_CXX_STANDARD}")
message(STATUS "  Build type          : ${CMAKE_BUILD_TYPE}")
message(STATUS "  Compiler            : ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  Build tests         : ${CORONET_BUILD_TESTS}")
message(STATUS "  Build benchmarks    : ${CORONET_BUILD_BENCHMARKS}")
message(STATUS "  Build examples      : ${CORONET_BUILD_EXAMPLES}")
message(STATUS "  Build docs          : ${CORONET_BUILD_DOCS}")
message(STATUS "  Sanitizers          : ${CORONET_SANITIZER}")
message(STATUS "  Coverage            : ${CORONET_ENABLE_COVERAGE}")
message(STATUS "  clang-tidy          : ${CORONET_ENABLE_CLANG_TIDY}")
message(STATUS "  cppcheck            : ${CORONET_ENABLE_CPPCHECK}")
message(STATUS "  IPO / LTO           : ${CORONET_ENABLE_IPO}")
message(STATUS "==============================================")
message(STATUS "")
