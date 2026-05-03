# ======================================================================
#  coronet — portable compiler warning flags.
# ======================================================================
include_guard(GLOBAL)

# Apply coronet's canonical warning flags directly to `target` as
# PRIVATE compile options — they do NOT propagate to consumers.
# Optional second argument selects the scope (default: PRIVATE).
function(coronet_add_warnings target)
    if(NOT TARGET ${target})
        message(FATAL_ERROR "coronet_add_warnings: target '${target}' does not exist")
    endif()

    set(_scope "PRIVATE")
    if(${ARGC} GREATER 1)
        set(_scope "${ARGV1}")
    endif()

    set(_gcc_clang_common
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wnon-virtual-dtor
        -Wcast-align
        -Wunused
        -Woverloaded-virtual
        -Wconversion
        -Wsign-conversion
        -Wnull-dereference
        -Wdouble-promotion
        -Wformat=2
        -Wimplicit-fallthrough
    )

    set(_gcc_only
        -Wmisleading-indentation
        -Wduplicated-cond
        -Wduplicated-branches
        -Wlogical-op
        -Wuseless-cast
    )

    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(${target} ${_scope}
            ${_gcc_clang_common} ${_gcc_only})
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} ${_scope}
            ${_gcc_clang_common})
    endif()

    if(CORONET_WARNINGS_AS_ERRORS)
        target_compile_options(${target} ${_scope} -Werror)
    endif()
endfunction()
