find_program(CLANG_TIDY_EXECUTABLE
    NAMES clang-tidy
)

set(CLANG_TIDY_CONFIG_FILE
    "${CMAKE_CURRENT_LIST_DIR}/../clang-tidy/.clang-tidy"
)

function(project_enable_static_analysis target)

    if(NOT CLANG_TIDY_EXECUTABLE)
        message(WARNING "clang-tidy was not found.")
        return()
    endif()

    if(NOT EXISTS "${CLANG_TIDY_CONFIG_FILE}")
        message(WARNING ".clang-tidy configuration file was not found.")
        return()
    endif()

    set_target_properties(${target} PROPERTIES
        CXX_CLANG_TIDY
        "${CLANG_TIDY_EXECUTABLE};--config-file=${CLANG_TIDY_CONFIG_FILE}"
    )

endfunction()
