# 自动收集【未来会添加的】所有 .cpp 源文件
# 现在没有 cpp → 自动为空，不报错
file(GLOB_RECURSE WEBSERVER_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/base/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/net/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/http/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/db/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/log/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/config/*.cpp
)

# 编译为静态库（未来加 cpp 自动生效）
add_library(webserver_lib STATIC ${WEBSERVER_SOURCES})

# 现代 CMake：头文件路径（仅当前库私有）
target_include_directories(webserver_lib
        PUBLIC
        ${PROJECT_SOURCE_DIR}/src
)

# 链接 vcpkg 依赖
find_package(nlohmann_json REQUIRED)
find_package(spdlog REQUIRED)
find_package(mysql-connector-cpp REQUIRED)

target_link_libraries(webserver_lib
        PUBLIC
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        mysql-connector-cpp
        pthread
)