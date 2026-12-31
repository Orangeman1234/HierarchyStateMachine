cmake_minimum_required(VERSION 3.25)

project(HierarchyStateMachine
    VERSION 1.0.0
    LANGUAGES CXX
)

include(CTest)
add_subdirectory(SimpleStateMachine)
add_subdirectory(HierarchyStateMachineCore)
add_subdirectory(StateMachineAnalyzer)

# C++標準
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 共通設定
set(COMMON_CMAKE_DIR
    "/mnt/c/WSL_dev/toolchain/cmake"
)

include("${COMMON_CMAKE_DIR}/ProjectSetup.cmake")

# 実行ファイル
add_executable(HierarchyStateMachine
    src/main.cpp
)

# 共通設定の適用
project_enable_warnings(HierarchyStateMachine)
project_enable_static_analysis(HierarchyStateMachine)
project_enable_documentation(HierarchyStateMachine)


# Stop remote gdbserver before build
add_custom_target(StopRemoteGdbserver
    COMMAND ssh db@192.168.0.17
        "pkill -x gdbserver || true"
    COMMENT "=== Stopping remote gdbserver ==="
    VERBATIM
)

# HierarchyStateMachineのビルド前に停止処理を実行
add_dependencies(HierarchyStateMachine StopRemoteGdbserver)

# Deploy to target Debian after build
add_custom_command(TARGET HierarchyStateMachine POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "=== Deploying to Debian ==="
    COMMAND scp
        "$<TARGET_FILE:HierarchyStateMachine>"
        db@192.168.0.17:/home/db/apps/HierarchyStateMachine/
    COMMAND ${CMAKE_COMMAND} -E echo "=== Deployment completed ==="
    VERBATIM
)
