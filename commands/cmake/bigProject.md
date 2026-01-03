# 大项目结构
```
my_large_project/
├── CMakeLists.txt          # 根目录CMake（全局配置）
├── cmake/                  # 自定义CMake配置脚本
│   ├── Config.cmake        # 编译选项、宏定义
│   ├── Dependencies.cmake  # 第三方依赖管理
│   └── Platform.cmake      # 跨平台适配
├── src/                    # 核心源码
│   ├── CMakeLists.txt      # 源码总入口
│   ├── module_a/           # 模块A（静态库）
│   │   ├── CMakeLists.txt
│   │   ├── include/module_a/  # 模块A对外头文件
│   │   │   └── a_api.h
│   │   └── src/               # 模块A实现
│   │       └── a_impl.cpp
│   ├── module_b/           # 模块B（动态库）
│   │   ├── CMakeLists.txt
│   │   ├── include/module_b/
│   │   │   └── b_api.h
│   │   └── src/
│   │       └── b_impl.cpp
│   └── app/                # 可执行程序（依赖module_a/module_b）
│       ├── CMakeLists.txt
│       └── src/
│           └── main.cpp
├── 3rd_party/              # 内置第三方库（如无法通过find_package获取）
│   └── json/
│       ├── CMakeLists.txt
│       └── src/
├── test/                   # 单元测试（如GoogleTest）
│   ├── CMakeLists.txt
│   └── test_module_a.cpp
├── docs/                   # 文档（可选）
└── install/                # 安装输出目录（可选）
```

## 1.顶层CMakeLists.txt
```bash
# 1. 最低CMake版本要求（根据项目需求调整，建议3.15+）
cmake_minimum_required(VERSION 3.15 FATAL_ERROR)

# 2. 项目信息（名称、版本、语言）
project(
    MyLargeProject
    VERSION 1.0.0
    DESCRIPTION "A large-scale C++ project template"
    LANGUAGES C CXX
)

# 3. 全局配置：禁止在源码目录构建（避免污染）
if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not allowed! Use -B to specify a build directory.")
endif()

# 4. 引入自定义配置脚本
include(cmake/Config.cmake)    # 编译选项
include(cmake/Platform.cmake)  # 跨平台适配
include(cmake/Dependencies.cmake)  # 第三方依赖

# 5. 设置输出目录（统一二进制/库/头文件输出路径）
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)  # 可执行文件
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/lib)  # 动态库
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/lib)  # 静态库

# 6. 构建核心模块
add_subdirectory(3rd_party)   # 内置第三方库
add_subdirectory(src)         # 核心源码

# 7. 可选：构建测试（需开启测试开关）
if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(test)
endif()

# 8. 可选：安装规则（make install 时的文件拷贝）
include(GNUInstallDirs)  # 引入标准安装目录变量
install(
    DIRECTORY src/module_a/include/ src/module_b/include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    FILES_MATCHING PATTERN "*.h"
)
```

## 2.cmake/Config.cmake（编译选项配置）
```bash
# 1. 设置C++标准（强制，不依赖系统默认）
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)  # 禁用编译器扩展（如GNU扩展）

# 2. 编译开关（通过-D传递，如cmake -DBUILD_TESTING=ON）
option(BUILD_TESTING "Build unit tests" OFF)
option(BUILD_SHARED_LIBS "Build shared libraries (instead of static)" ON)
option(ENABLE_WARNINGS "Enable strict compiler warnings" ON)
option(ENABLE_ASAN "Enable AddressSanitizer (debug only)" OFF)

# 3. 编译器警告（严格模式，便于发现问题）
if(ENABLE_WARNINGS)
    if(MSVC)  # Visual Studio
        add_compile_options(/W4 /WX)  # W4=最高警告级别，WX=警告视为错误
    else()    # GCC/Clang
        add_compile_options(-Wall -Wextra -Wpedantic -Werror)
    endif()
endif()

# 4. 调试模式优化（Debug不优化，Release-O3）
set(CMAKE_BUILD_TYPE_DEBUG "Debug")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -O0 -g")
set(CMAKE_BUILD_TYPE_RELEASE "Release")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -DNDEBUG")

# 5. 内存检测（仅Debug模式）
if(ENABLE_ASAN AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    if(MSVC)
        add_compile_options(/fsanitize=address)
    else()
        add_compile_options(-fsanitize=address)
        add_link_options(-fsanitize=address)
    endif()
endif()

# 6. 全局宏定义
add_compile_definitions(
    $<$<CONFIG:Debug>:MY_PROJECT_DEBUG>  # Debug模式定义宏
    $<$<CONFIG:Release>:MY_PROJECT_RELEASE>
)
```

## 3.cmake/Platform.cmake（跨平台适配）
```bash
# 1. 识别操作系统
if(WIN32)
    add_compile_definitions(MY_PROJECT_WINDOWS)
    # Windows特有的编译选项（如UTF-8编码）
    add_compile_options(/utf-8)
elseif(UNIX AND NOT APPLE)
    add_compile_definitions(MY_PROJECT_LINUX)
    # Linux特有的链接选项
    add_link_options(-lpthread)
elseif(APPLE)
    add_compile_definitions(MY_PROJECT_MACOS)
    # macOS特有的配置（如最低系统版本）
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
endif()

# 2. 处理编译器差异
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    add_compile_options(-fdiagnostics-color=always)  # GCC彩色输出
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-fcolor-diagnostics)  # Clang彩色输出
endif()
```

## 4.cmake/Dependencies.cmake（第三方依赖管理）
```bash
# 1. 查找系统依赖（如Boost）
find_package(Boost 1.70 REQUIRED COMPONENTS filesystem thread)
if(Boost_FOUND)
    include_directories(${Boost_INCLUDE_DIRS})
    link_directories(${Boost_LIBRARY_DIRS})
endif()

# 2. 远程下载依赖（如GoogleTest，通过FetchContent）
if(BUILD_TESTING)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.14.0
    )
    # 禁用GTest的安装和示例
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

# 3. 本地内置依赖（如3rd_party/json，在3rd_party/CMakeLists.txt中构建）
# （注：3rd_party/CMakeLists.txt需单独编写，示例见下文）
```

## 5.3rd_party/CMakeLists.txt（内置第三方库）
以内置 json 库为例：
```bash
# 构建内置json库（静态库）
add_library(json STATIC
    json/src/json.cpp
)
# 设置头文件目录（供其他模块引用）
target_include_directories(json
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/json/include
)
# 继承全局C++标准
set_target_properties(json PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)
```

## 6.src/CMakeLists.txt（核心源码）
```bash
# 构建子模块
add_subdirectory(module_a)
add_subdirectory(module_b)
add_subdirectory(app)
```

## 7.src/module_a/CMakeLists.txt（静态库模块）
```bash
# 1. 定义静态库
add_library(module_a STATIC
    src/a_impl.cpp
)

# 2. 头文件目录（PUBLIC供外部引用，PRIVATE仅内部使用）
target_include_directories(module_a
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include  # 对外头文件
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src     # 内部头文件
)

# 3. 链接依赖（如内置json库）
target_link_libraries(module_a
    PRIVATE json  # PRIVATE：仅module_a内部使用，不传递给依赖module_a的模块
)

# 4. 库属性（可选，如版本、SOVERSION）
set_target_properties(module_a PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}  # 动态库版本（Linux）
    OUTPUT_NAME "myproj_module_a"       # 库文件名前缀
)
```

## 8.src/module_b/CMakeLists.txt（动态库模块）
```bash
# 1. 定义动态库
add_library(module_b SHARED
    src/b_impl.cpp
)

# 2. 头文件目录
target_include_directories(module_b
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# 3. 链接依赖（如Boost）
target_link_libraries(module_b
    PUBLIC Boost::filesystem Boost::thread  # PUBLIC：传递给依赖module_b的模块
    PRIVATE module_a  # 依赖module_a
)

# 4. 动态库导出（Windows特有：生成导出头文件）
if(WIN32)
    include(GenerateExportHeader)
    generate_export_header(module_b
        EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/module_b_export.h
    )
    target_include_directories(module_b
        PUBLIC ${CMAKE_CURRENT_BINARY_DIR}  # 让外部能引用导出头文件
    )
endif()
```

## 9.src/app/CMakeLists.txt（可执行程序）
```bash
# 1. 定义可执行程序
add_executable(my_app src/main.cpp)

# 2. 链接依赖（module_a/module_b）
target_link_libraries(my_app
    PRIVATE module_a module_b
)

# 3. 安装可执行程序（可选）
install(TARGETS my_app
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
```

## 10.test/CMakeLists.txt（单元测试）
```bash
# 1. 测试可执行程序
add_executable(test_module_a test_module_a.cpp)

# 2. 链接依赖（GTest+module_a）
target_link_libraries(test_module_a
    PRIVATE GTest::gtest_main module_a
)

# 3. 注册测试（make test 时执行）
include(GoogleTest)
gtest_discover_tests(test_module_a)
```
