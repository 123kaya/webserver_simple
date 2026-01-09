# step1基础用法
```bash
cmake -S <dir> # 指定项目的根目录
cmake -B <dir> # 指定构建目录，如果不指定，则默认在当前目录下创建build目录
cmake --build <dir> # 在指定的构建目录中运行构建系统

# 核心格式：-S 源码目录  -B 构建目录（编译产物存放在构建目录，不污染源码）
cmake -S ./P0001 -B ./P0001_build
```
源码根目录（必须包含 CMakeLists.txt）

练习：
```bash
cmake -B build # 将当前目录下的CMakeLists.txt生成到build目录下
cmake --build build # 在build目录下运行构建系统
./build/hello_world # 运行程序
```

# 顶层配置
## 设置Cmake版本
CMakeLists.txt将存在于，我们希望CMake提供如何**处理**该目录或子目录的**本地文件**的任何目录中。每个目录都可能包含一个CMakeLists.txt文件，用于描述如何构建软件项目的某些信息。

根目录下的CMakeLists.txt文件是项目的**顶级**CMakeLists.txt文件。应当始终在文件顶部包含
```bash
cmake_minimum_required(VERSION 3.23) # 指定CMake的最低版本
project(hello_world VERSION 1.0 LANGUAGES CXX) # 指定项目名称，版本号和支持的语言
```
## 设置C/C++版本
```bash
set(CMAKE_C_STANDARD 11) # 指定C语言的标准版本
set(CMAKE_CXX_STANDARD 11) # 指定C++语言的标准版本

# 可选
set(CMAKE_CXX_STANDARD_REQUIRED ON) # 强制使用C++标准版本
set(CMAKE_CXX_EXTENSIONS OFF) # 关闭C++扩展
```

## 设置输出目录(可选)
```bash
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
```

## 添加子目录
```bash
add_subdirectory(src)
if(ENABLE_TESTS)
    add_subdirectory(tests)
endif()
```

## 配置选项(例)
```bash
option(ENABLE_TESTS "Enable tests" ON)
option(ENABLE_DOCS "Enable documentation" OFF)
```

# 源代码目录
## 添加源文件
```bash
# 收集当前目录下的所有源文件
file(GLOB_RECURSE SOURCES *.cpp *.c)
# 或显式列出
set(SOURCES 
    src/main.cpp
    src/hello.cpp
)
```
SOURCES 用户自己定义的变量，用于存储源文件列表
## 创建目标
```bash
# 创建可执行文件
add_executable(hello_world ${SOURCES})

# 或创建动、静库
add_library(${PROJECT_NAME} SHARED ${SOURCES})
add_library(${PROJECT_NAME} STATIC ${SOURCES})
```

## 包含头文件目录
```bash
target_include_directories(${PROJECT_NAME} PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_BINARY_DIR}/../include  # 如果有生成的头文件
)
```
PUBLIC 表示头文件可被其他目标使用
CMAKE_CURRENT_SOURCE_DIR 表示当前源文件目录
CMAKE_CURRENT_BINARY_DIR 表示当前构建目录

## 链接库
```bash
target_link_libraries(${PROJECT_NAME} PRIVATE
    some_library
)
```

# 测试目录
## 查找测试框架
```bash
find_package(GTest REQUIRED)

# 创建测试可执行文件
add_executable(test_${PROJECT_NAME} test_main.cpp)
target_link_libraries(test_${PROJECT_NAME} PRIVATE ${PROJECT_NAME} GTest::gtest GTest::gtest_main)

# 添加测试
add_test(NAME ${PROJECT_NAME}_test COMMAND test_${PROJECT_NAME})
```

