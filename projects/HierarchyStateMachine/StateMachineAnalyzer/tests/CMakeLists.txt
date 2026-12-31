add_executable(StateMachineAnalyzerTests test_main.cpp)
target_link_libraries(StateMachineAnalyzerTests PRIVATE StateMachineAnalyzer::StateMachineAnalyzer)
if(MSVC)
    target_compile_options(StateMachineAnalyzerTests PRIVATE /W4 /utf-8)
else()
    target_compile_options(StateMachineAnalyzerTests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME StateMachineAnalyzerTests COMMAND StateMachineAnalyzerTests)

add_executable(StateMachineAnalyzerHierarchyTests hierarchy_test_main.cpp)
target_link_libraries(StateMachineAnalyzerHierarchyTests PRIVATE StateMachineAnalyzer::Hierarchy)
if(MSVC)
    target_compile_options(StateMachineAnalyzerHierarchyTests PRIVATE /W4 /utf-8)
else()
    target_compile_options(StateMachineAnalyzerHierarchyTests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME StateMachineAnalyzerHierarchyTests COMMAND StateMachineAnalyzerHierarchyTests)

add_test(NAME StateMachineAnalyzerPackageTests
    COMMAND "${CMAKE_COMMAND}"
        "-DLIBRARY_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.."
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/package-test"
        "-DCONSUMER_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/package"
        "-DTEST_CONFIG=$<CONFIG>"
        "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
        "-DTEST_GENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DTEST_GENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
        "-DTEST_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
        "-DTEST_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/package/test_install.cmake")
