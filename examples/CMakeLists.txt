# ======================================================================
#  coronet — example programs.
# ======================================================================
function(coronet_add_example name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE coronet::coronet)
    target_compile_features(${name} PRIVATE cxx_std_20)
    coronet_add_warnings(${name} PRIVATE)
    set_target_properties(${name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/examples")
endfunction()

coronet_add_example(coronet_echo_server echo_server/main.cpp)
coronet_add_example(coronet_echo_client echo_client/main.cpp)
coronet_add_example(coronet_chat        chat/main.cpp)
coronet_add_example(coronet_coro_echo   coro_echo/main.cpp)
