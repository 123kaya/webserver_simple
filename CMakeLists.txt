cmake_minimum_required(VERSION 3.16)
project(rpc-gateway LANGUAGES C CXX)

# ====================== 全局配置 ======================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 输出目录（全部集中在 build 里，干净）
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# 让所有模块能找到 src 下的头文件
include_directories(${PROJECT_SOURCE_DIR}/src)

# 添加gtest模块
add_subdirectory(third_party/googletest)

# 启用测试
enable_testing()

# 添加测试模块
add_subdirectory(tests)
