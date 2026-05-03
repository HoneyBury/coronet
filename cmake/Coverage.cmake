# ======================================================================
#  coronet — code coverage (gcov / lcov)
# ======================================================================
include_guard(GLOBAL)

function(coronet_apply_coverage target)
    if(NOT CORONET_ENABLE_COVERAGE)
        return()
    endif()

    if(NOT (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR
            CMAKE_CXX_COMPILER_ID MATCHES "Clang"))
        message(WARNING "Coverage only supported on GCC/Clang; request ignored")
        return()
    endif()

    target_compile_options(${target} PUBLIC
        --coverage -O0 -g -fno-inline -fno-inline-small-functions -fno-default-inline)
    target_link_options(${target} PUBLIC --coverage)
    message(STATUS "coronet: coverage instrumentation active for '${target}'")
endfunction()

# ---------------------------------------------------------------------
# High-level custom target: `coverage` runs ctest then generates reports.
# ---------------------------------------------------------------------
if(CORONET_ENABLE_COVERAGE)
    find_program(CORONET_LCOV     lcov)
    find_program(CORONET_GENHTML  genhtml)
    find_program(CORONET_GCOVR    gcovr)

    if(CORONET_LCOV AND CORONET_GENHTML)
        add_custom_target(coverage
            COMMAND ${CORONET_LCOV}     --directory . --zerocounters
            COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
            COMMAND ${CORONET_LCOV}     --directory . --capture --output-file coverage.info
                                        --ignore-errors inconsistent,mismatch,unsupported
            COMMAND ${CORONET_LCOV}     --remove coverage.info
                                        '/usr/*'
                                        '*/_deps/*'
                                        '*/tests/*'
                                        '*/benchmarks/*'
                                        '*/examples/*'
                                        --output-file coverage.filtered.info
                                        --ignore-errors inconsistent,mismatch,unsupported
            COMMAND ${CORONET_GENHTML}  coverage.filtered.info
                                        --output-directory coverage_report
                                        --demangle-cpp
                                        --legend
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Generating lcov HTML report -> ${CMAKE_BINARY_DIR}/coverage_report"
            VERBATIM
        )
    elseif(CORONET_GCOVR)
        add_custom_target(coverage
            COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
            COMMAND ${CORONET_GCOVR} --root ${CMAKE_SOURCE_DIR}
                                     --exclude '.*/_deps/.*'
                                     --exclude '.*/tests/.*'
                                     --exclude '.*/benchmarks/.*'
                                     --html --html-details
                                     -o coverage_report/index.html
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Generating gcovr HTML report -> ${CMAKE_BINARY_DIR}/coverage_report"
            VERBATIM
        )
    else()
        message(WARNING
            "coronet: coverage requested but neither lcov+genhtml nor gcovr is available")
    endif()
endif()
