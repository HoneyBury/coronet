# ======================================================================
#  coronet — Sanitizer integration (-fsanitize=*)
# ======================================================================
include_guard(GLOBAL)

function(coronet_apply_sanitizers target)
    if(NOT CORONET_SANITIZER)
        return()
    endif()

    if(NOT (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR
            CMAKE_CXX_COMPILER_ID MATCHES "Clang"))
        message(WARNING "Sanitizers are only supported on GCC/Clang; request ignored")
        return()
    endif()

    set(_sanitizer_list "")
    foreach(_s IN LISTS CORONET_SANITIZER)
        if(_s STREQUAL "address" OR _s STREQUAL "thread" OR
           _s STREQUAL "memory"  OR _s STREQUAL "undefined" OR
           _s STREQUAL "leak")
            list(APPEND _sanitizer_list "${_s}")
        else()
            message(FATAL_ERROR "Unknown sanitizer: ${_s}")
        endif()
    endforeach()

    if(_sanitizer_list STREQUAL "")
        return()
    endif()

    # thread vs. address/memory are mutually exclusive.
    if("thread" IN_LIST _sanitizer_list AND
       ("address" IN_LIST _sanitizer_list OR "memory" IN_LIST _sanitizer_list))
        message(FATAL_ERROR "ThreadSanitizer cannot be combined with ASan/MSan")
    endif()

    string(REPLACE ";" "," _flag "${_sanitizer_list}")
    set(_flags -fsanitize=${_flag} -fno-omit-frame-pointer -g)

    target_compile_options(${target} PUBLIC ${_flags})
    target_link_options(${target}    PUBLIC ${_flags})

    message(STATUS "coronet: sanitizers active for '${target}' -> ${_flag}")
endfunction()
