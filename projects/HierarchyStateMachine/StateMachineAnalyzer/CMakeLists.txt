cmake_minimum_required(VERSION 3.25)

set(StateMachineAnalyzer_VERSION 0.1.0)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(StateMachineAnalyzer VERSION ${StateMachineAnalyzer_VERSION} LANGUAGES CXX)
    include(CTest)
endif()

set(CMAKE_CXX_EXTENSIONS OFF)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

if(NOT TARGET SimpleStateMachine::SimpleStateMachine)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../SimpleStateMachine"
                     "${CMAKE_CURRENT_BINARY_DIR}/SimpleStateMachine")
endif()

if(NOT TARGET HierarchyStateMachineCore::HierarchyStateMachineCore)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../HierarchyStateMachineCore"
                     "${CMAKE_CURRENT_BINARY_DIR}/HierarchyStateMachineCore")
endif()

add_library(StateMachineAnalyzer INTERFACE)
add_library(StateMachineAnalyzer::StateMachineAnalyzer ALIAS StateMachineAnalyzer)
target_compile_features(StateMachineAnalyzer INTERFACE cxx_std_20)
target_include_directories(StateMachineAnalyzer INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)
target_link_libraries(StateMachineAnalyzer INTERFACE SimpleStateMachine::SimpleStateMachine)

add_library(StateMachineAnalyzerHierarchy INTERFACE)
add_library(StateMachineAnalyzer::Hierarchy ALIAS StateMachineAnalyzerHierarchy)
set_target_properties(StateMachineAnalyzerHierarchy PROPERTIES EXPORT_NAME Hierarchy)
target_link_libraries(StateMachineAnalyzerHierarchy INTERFACE
    StateMachineAnalyzer::StateMachineAnalyzer
    HierarchyStateMachineCore::HierarchyStateMachineCore)

set(StateMachineAnalyzer_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/StateMachineAnalyzer")
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StateMachineAnalyzerConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/StateMachineAnalyzerConfig.cmake"
    INSTALL_DESTINATION "${StateMachineAnalyzer_INSTALL_CMAKEDIR}"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/StateMachineAnalyzerConfigVersion.cmake"
    VERSION "${StateMachineAnalyzer_VERSION}" COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT
)
install(TARGETS StateMachineAnalyzer StateMachineAnalyzerHierarchy EXPORT StateMachineAnalyzerTargets)
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../LICENSE"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/StateMachineAnalyzer")
install(EXPORT StateMachineAnalyzerTargets NAMESPACE StateMachineAnalyzer::
        DESTINATION "${StateMachineAnalyzer_INSTALL_CMAKEDIR}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/StateMachineAnalyzerConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/StateMachineAnalyzerConfigVersion.cmake"
        DESTINATION "${StateMachineAnalyzer_INSTALL_CMAKEDIR}")

add_subdirectory(examples)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
