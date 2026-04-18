cmake_minimum_required(VERSION 3.16)
project(rpc-gateway LANGUAGES C CXX)

# ====================== 全局配置 ======================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 输出目录（干净整洁）
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# 现代 CMake 不再推荐 include_directories，用这个更安全
add_compile_options(-I${PROJECT_SOURCE_DIR}/src)

# vcpkg 集成（自动寻找vcpkg管理的三方依赖）
include(/home/djw/vcpkg/scripts/buildsystems/vcpkg.cmake)

# 查找依赖（自动从 vcpkg.json 读取）
find_package(GTest REQUIRED)

# 测试
enable_testing()
add_subdirectory(tests)