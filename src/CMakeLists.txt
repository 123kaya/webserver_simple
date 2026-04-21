# 自动收集源码
file(GLOB_RECURSE WEBSERVER_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/common/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/net/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/http/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/server/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/storage/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/monitor/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/config/*.cpp
)

# 静态库
add_library(webserver_lib STATIC ${WEBSERVER_SOURCES})

# 头文件目录
target_include_directories(webserver_lib
        PUBLIC
        ${PROJECT_SOURCE_DIR}/src
)

# ======================
# vcpkg 依赖（正确写法）
# ======================
find_package(nlohmann_json REQUIRED)
find_package(spdlog REQUIRED)
find_package(unofficial-mysql-connector-cpp REQUIRED)  # 这里修复了！
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)

# 统一链接所有依赖
target_link_libraries(webserver_lib
        PUBLIC
        pthread
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        unofficial::mysql-connector-cpp::connector  # 这里也修复了！
        OpenSSL::SSL
        OpenSSL::Crypto
        ZLIB::ZLIB
)

# resolv 库
find_library(RESOLV_LIB resolv)
if(RESOLV_LIB)
    target_link_libraries(webserver_lib PUBLIC ${RESOLV_LIB})
endif()

# 主程序
add_executable(webserver main.cpp)
target_link_libraries(webserver PRIVATE webserver_lib)

# echo 测试服务器
add_executable(echo_server echo_server_main.cpp)
target_link_libraries(echo_server PRIVATE webserver_lib)