cmake_minimum_required(VERSION 3.25)

set(HierarchyStateMachineCore_VERSION 0.1.0)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(HierarchyStateMachineCore VERSION ${HierarchyStateMachineCore_VERSION} LANGUAGES CXX)
    include(CTest)
endif()

set(CMAKE_CXX_EXTENSIONS OFF)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
if(NOT TARGET SimpleStateMachine::SimpleStateMachine)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../SimpleStateMachine"
                     "${CMAKE_CURRENT_BINARY_DIR}/SimpleStateMachine")
endif()

add_library(HierarchyStateMachineCore INTERFACE)
add_library(HierarchyStateMachineCore::HierarchyStateMachineCore ALIAS HierarchyStateMachineCore)
target_compile_features(HierarchyStateMachineCore INTERFACE cxx_std_20)
target_include_directories(HierarchyStateMachineCore INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_link_libraries(HierarchyStateMachineCore INTERFACE SimpleStateMachine::SimpleStateMachine)

set(HierarchyStateMachineCore_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/HierarchyStateMachineCore")
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/HierarchyStateMachineCoreConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/HierarchyStateMachineCoreConfig.cmake"
    INSTALL_DESTINATION "${HierarchyStateMachineCore_INSTALL_CMAKEDIR}"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/HierarchyStateMachineCoreConfigVersion.cmake"
    VERSION "${HierarchyStateMachineCore_VERSION}" COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT
)
install(TARGETS HierarchyStateMachineCore EXPORT HierarchyStateMachineCoreTargets)
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../LICENSE"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/HierarchyStateMachineCore")
install(EXPORT HierarchyStateMachineCoreTargets NAMESPACE HierarchyStateMachineCore::
        DESTINATION "${HierarchyStateMachineCore_INSTALL_CMAKEDIR}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/HierarchyStateMachineCoreConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/HierarchyStateMachineCoreConfigVersion.cmake"
        DESTINATION "${HierarchyStateMachineCore_INSTALL_CMAKEDIR}")

add_subdirectory(examples)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
