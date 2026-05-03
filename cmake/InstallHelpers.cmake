# ======================================================================
#  coronet — install / export rules (coronet::coronet target).
# ======================================================================
include_guard(GLOBAL)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

function(coronet_generate_install_rules)
    if(NOT CORONET_INSTALL)
        return()
    endif()

    install(TARGETS coronet
        EXPORT  coronetTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )

    install(DIRECTORY ${CMAKE_SOURCE_DIR}/include/coronet
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

    # Generate <install>/lib/cmake/coronet/coronetConfig.cmake
    install(EXPORT coronetTargets
        FILE        coronetTargets.cmake
        NAMESPACE   coronet::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/coronet
    )

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/coronetConfigVersion.cmake"
        VERSION        ${PROJECT_VERSION}
        COMPATIBILITY  SameMajorVersion
    )

    configure_package_config_file(
        "${CMAKE_SOURCE_DIR}/cmake/CoronetConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/coronetConfig.cmake"
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/coronet
    )

    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/coronetConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/coronetConfigVersion.cmake"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/coronet
    )
endfunction()
