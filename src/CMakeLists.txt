# ======================================================================
#  coronet — core library target definition.
# ======================================================================

# Generate version.hpp from template.
configure_file(
    "${CMAKE_SOURCE_DIR}/include/coronet/version.hpp.in"
    "${CMAKE_BINARY_DIR}/generated/coronet/version.hpp"
    @ONLY
)

# ---- Sources ---------------------------------------------------------
set(CORONET_SOURCES
    base/timestamp.cpp
    base/thread_pool.cpp

    log/logger.cpp

    net/socket.cpp
    net/inet_address.cpp
    net/buffer.cpp

    event/channel.cpp
    event/epoll_poller.cpp
    event/event_loop.cpp
    event/event_loop_thread.cpp
    event/event_loop_thread_pool.cpp

    timer/timer.cpp
    timer/timer_queue.cpp

    tcp/acceptor.cpp
    tcp/connector.cpp
    tcp/tcp_connection.cpp
    tcp/tcp_server.cpp
    tcp/tcp_client.cpp

    coro/task.cpp
)

add_library(coronet STATIC ${CORONET_SOURCES})
add_library(coronet::coronet ALIAS coronet)

set_target_properties(coronet PROPERTIES
    VERSION       ${PROJECT_VERSION}
    SOVERSION     ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME   coronet
)

target_include_directories(coronet
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/generated>
        $<INSTALL_INTERFACE:include>
)

target_compile_features(coronet PUBLIC cxx_std_20)

target_link_libraries(coronet
    PUBLIC
        Threads::Threads
        fmt::fmt
        spdlog::spdlog
)

# ---- Warnings / Sanitizers / Coverage -------------------------------
# Apply warnings directly (PRIVATE) so external users don't inherit our
# personal preferences — see CompilerWarnings.cmake.
coronet_add_warnings(coronet PRIVATE)

coronet_apply_sanitizers(coronet)
coronet_apply_coverage(coronet)

if(CORONET_ENABLE_IPO)
    set_property(TARGET coronet PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
endif()
