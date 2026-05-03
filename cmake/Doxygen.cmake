# ======================================================================
#  coronet — Doxygen integration
# ======================================================================
include_guard(GLOBAL)

function(coronet_enable_doxygen)
    find_package(Doxygen COMPONENTS dot)
    if(NOT DOXYGEN_FOUND)
        message(WARNING "Doxygen not found; docs target disabled")
        return()
    endif()

    set(DOXYGEN_PROJECT_NAME        "coronet")
    set(DOXYGEN_PROJECT_NUMBER      "${PROJECT_VERSION}")
    set(DOXYGEN_PROJECT_BRIEF       "${PROJECT_DESCRIPTION}")
    set(DOXYGEN_OUTPUT_DIRECTORY    "${CMAKE_BINARY_DIR}/docs")
    set(DOXYGEN_EXTRACT_ALL         YES)
    set(DOXYGEN_EXTRACT_PRIVATE     NO)
    set(DOXYGEN_EXTRACT_STATIC      YES)
    set(DOXYGEN_QUIET               YES)
    set(DOXYGEN_WARN_AS_ERROR       NO)
    set(DOXYGEN_BUILTIN_STL_SUPPORT YES)
    set(DOXYGEN_GENERATE_HTML       YES)
    set(DOXYGEN_GENERATE_LATEX      NO)
    set(DOXYGEN_USE_MATHJAX         YES)
    set(DOXYGEN_HAVE_DOT            YES)
    set(DOXYGEN_CALL_GRAPH          YES)
    set(DOXYGEN_CALLER_GRAPH        YES)
    set(DOXYGEN_SOURCE_BROWSER      YES)
    set(DOXYGEN_STRIP_FROM_PATH     "${CMAKE_SOURCE_DIR}")
    set(DOXYGEN_EXCLUDE_PATTERNS
        "*/build/*" "*/_deps/*" "*/tests/*" "*/benchmarks/*" "*/examples/*")

    doxygen_add_docs(docs
        "${CMAKE_SOURCE_DIR}/include"
        "${CMAKE_SOURCE_DIR}/src"
        "${CMAKE_SOURCE_DIR}/docs"
        ALL
        COMMENT "Generating API documentation with Doxygen"
    )
endfunction()
