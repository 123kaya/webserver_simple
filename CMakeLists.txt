cmake_minimum_required(VERSION 3.16)
project(webserver LANGUAGES C CXX)

# C++17 标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 输出目录
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# vcpkg 集成
include(/home/djw/vcpkg/scripts/buildsystems/vcpkg.cmake)

# 加载子模块
# add_subdirectory(src)
include_directories(${PROJECT_SOURCE_DIR}/src)

enable_testing()
add_subdirectory(tests)

