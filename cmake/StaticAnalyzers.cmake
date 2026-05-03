# ======================================================================
#  coronet — clang-tidy & cppcheck integration.
# ======================================================================
include_guard(GLOBAL)

if(CORONET_ENABLE_CLANG_TIDY)
    find_program(CORONET_CLANG_TIDY NAMES clang-tidy)
    if(CORONET_CLANG_TIDY)
        set(CMAKE_CXX_CLANG_TIDY
            ${CORONET_CLANG_TIDY}
            --quiet
            --extra-arg=-Wno-unknown-warning-option
            --use-color)
        message(STATUS "coronet: clang-tidy enabled (${CORONET_CLANG_TIDY})")
    else()
        message(WARNING "coronet: clang-tidy requested but not found")
    endif()
endif()

if(CORONET_ENABLE_CPPCHECK)
    find_program(CORONET_CPPCHECK NAMES cppcheck)
    if(CORONET_CPPCHECK)
        set(CMAKE_CXX_CPPCHECK
            ${CORONET_CPPCHECK}
            --enable=warning,performance,portability,style
            --inline-suppr
            --suppress=missingIncludeSystem
            --suppress=unusedFunction
            --std=c++20
            --language=c++
            --error-exitcode=1
            --quiet)
        message(STATUS "coronet: cppcheck enabled (${CORONET_CPPCHECK})")
    else()
        message(WARNING "coronet: cppcheck requested but not found")
    endif()
endif()
