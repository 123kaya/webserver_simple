cmake_minimum_required(VERSION 3.16)

# 依赖由 vcpkg manifest 管理，但默认不在配置阶段自动执行安装（避免只读环境锁文件失败）。
if(NOT DEFINED VCPKG_MANIFEST_INSTALL)
    set(VCPKG_MANIFEST_INSTALL OFF CACHE BOOL "Disable auto vcpkg install in configure step")
endif()

project(webserver LANGUAGES C CXX)

# C++17 标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 输出目录
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
# 设置CMAKE_TOOLCHAIN_FILE
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")

option(WEBSERVER_ENABLE_VCPKG "Enable vcpkg manifest integration" ON)
if(WEBSERVER_ENABLE_VCPKG)
    if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
        if(DEFINED ENV{VCPKG_ROOT} AND EXISTS "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
            set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE STRING "vcpkg toolchain file")
        else()
            message(FATAL_ERROR "vcpkg manifest mode requires CMAKE_TOOLCHAIN_FILE or VCPKG_ROOT. Example: -DCMAKE_TOOLCHAIN_FILE=/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake")
        endif()
    endif()
endif()

if(EXISTS "${PROJECT_SOURCE_DIR}/vcpkg_installed/x64-linux")
    list(APPEND CMAKE_PREFIX_PATH "${PROJECT_SOURCE_DIR}/vcpkg_installed/x64-linux")
endif()


# 加载子模块
add_subdirectory(src)
include_directories(${PROJECT_SOURCE_DIR}/src)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
