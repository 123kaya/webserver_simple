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

# ======================
# ✅ 关闭 nlohmann json 隐式转换（安全规范）
# ======================
#set(nlohmann-json_IMPLICIT_CONVERSIONS OFF CACHE BOOL "Disable implicit conversions")

# 链接 vcpkg 依赖
#find_package(nlohmann_json CONFIG REQUIRED)
#find_package(spdlog CONFIG REQUIRED)
#find_package(unofficial-mysql-connector-cpp CONFIG REQUIRED)

target_link_libraries(webserver_lib
        PUBLIC
        #nlohmann_json::nlohmann_json
        #spdlog::spdlog
        #unofficial::mysql-connector-cpp::connector
        pthread
)