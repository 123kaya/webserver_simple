file(GLOB_RECURSE WEBSERVER_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/common/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/net/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/http/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/server/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/storage/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/monitor/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/config/*.cpp
)

find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(unofficial-mysql-connector-cpp CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)

add_library(webserver_lib STATIC ${WEBSERVER_SOURCES})

target_include_directories(webserver_lib
        PUBLIC
        ${PROJECT_SOURCE_DIR}/src
)

target_compile_definitions(webserver_lib PUBLIC WEBSERVER_WITH_MYSQLX=1)

target_link_libraries(webserver_lib
        PUBLIC
        pthread
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        unofficial::mysql-connector-cpp::connector
        OpenSSL::SSL
        OpenSSL::Crypto
        ZLIB::ZLIB
)

find_library(RESOLV_LIB resolv)
if(RESOLV_LIB)
    target_link_libraries(webserver_lib PUBLIC ${RESOLV_LIB})
endif()

add_executable(webserver main.cpp)
target_link_libraries(webserver PRIVATE webserver_lib pthread)

add_executable(echo_server echo_server_main.cpp)
target_link_libraries(echo_server PRIVATE webserver_lib pthread)
