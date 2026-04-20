find_package(GTest CONFIG REQUIRED)

# 收集所有测试文件
file(GLOB_RECURSE TEST_SOURCES "*.cpp")

foreach(TEST_SOURCE ${TEST_SOURCES})
    get_filename_component(TEST_NAME ${TEST_SOURCE} NAME_WE)
    add_executable(${TEST_NAME} ${TEST_SOURCE})

    # 链接核心库
    target_link_libraries(${TEST_NAME}
            PRIVATE
            # webserver_lib
            GTest::gtest_main
            GTest::gtest
            pthread
    )

    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
endforeach()