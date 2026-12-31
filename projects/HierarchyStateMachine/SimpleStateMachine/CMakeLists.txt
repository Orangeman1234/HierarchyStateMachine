cmake_minimum_required(VERSION 3.25)

set(SimpleStateMachine_VERSION 0.1.0)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(SimpleStateMachine VERSION ${SimpleStateMachine_VERSION} LANGUAGES CXX)
    include(CTest)
endif()

set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(SimpleStateMachine INTERFACE)
add_library(SimpleStateMachine::SimpleStateMachine ALIAS SimpleStateMachine)
target_compile_features(SimpleStateMachine INTERFACE cxx_std_20)
target_include_directories(SimpleStateMachine INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)
target_link_libraries(SimpleStateMachine INTERFACE Threads::Threads)

set(SimpleStateMachine_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/SimpleStateMachine")
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/SimpleStateMachineConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/SimpleStateMachineConfig.cmake"
    INSTALL_DESTINATION "${SimpleStateMachine_INSTALL_CMAKEDIR}"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/SimpleStateMachineConfigVersion.cmake"
    VERSION "${SimpleStateMachine_VERSION}" COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT
)
install(TARGETS SimpleStateMachine EXPORT SimpleStateMachineTargets)
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../LICENSE"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/SimpleStateMachine")
install(EXPORT SimpleStateMachineTargets NAMESPACE SimpleStateMachine::
        DESTINATION "${SimpleStateMachine_INSTALL_CMAKEDIR}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/SimpleStateMachineConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/SimpleStateMachineConfigVersion.cmake"
        DESTINATION "${SimpleStateMachine_INSTALL_CMAKEDIR}")

add_subdirectory(examples)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
