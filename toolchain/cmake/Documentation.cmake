find_package(Doxygen QUIET)

function(project_enable_documentation target)

    if(NOT DOXYGEN_FOUND)
        message(WARNING "Doxygen was not found.")
        return()
    endif()

    set(DOXYGEN_CONFIG_FILE
        "${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile"
    )

    if(NOT EXISTS "${DOXYGEN_CONFIG_FILE}")
        message(STATUS "Doxyfile not found. Documentation disabled.")
        return()
    endif()

    add_custom_target(${target}_docs
        COMMAND
            ${DOXYGEN_EXECUTABLE}
            "${DOXYGEN_CONFIG_FILE}"
        WORKING_DIRECTORY
            "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT
            "Generating API documentation"
        VERBATIM
    )

endfunction()

