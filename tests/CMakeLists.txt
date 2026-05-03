# ======================================================================
#  coronet — test target.
# ======================================================================
include(GoogleTest)

set(CORONET_TEST_SOURCES
    test_main.cpp

    base/test_timestamp.cpp
    base/test_thread_pool.cpp

    net/test_buffer.cpp
    net/test_inet_address.cpp
    net/test_endian.cpp
    net/test_socket.cpp

    event/test_event_loop.cpp

    timer/test_timer_queue.cpp

    tcp/test_tcp_connection_lifecycle.cpp
    tcp/test_tcp_client.cpp

    coro/test_awaitable.cpp

    integration/test_echo_roundtrip.cpp
    integration/test_echo_multithread.cpp
)

add_executable(coronet_tests ${CORONET_TEST_SOURCES})

target_link_libraries(coronet_tests
    PRIVATE
        coronet::coronet
        GTest::gtest
        GTest::gmock
)

target_compile_features(coronet_tests PRIVATE cxx_std_20)
coronet_add_warnings(coronet_tests PRIVATE)

# Same sanitizer / coverage flags as the library itself.
coronet_apply_sanitizers(coronet_tests)
coronet_apply_coverage(coronet_tests)

# Automatically register each TEST(...)/TEST_F(...) with CTest.
gtest_discover_tests(coronet_tests
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    PROPERTIES        TIMEOUT 60
    DISCOVERY_TIMEOUT 30
)
