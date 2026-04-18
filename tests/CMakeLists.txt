# 测试模块的 CMakeLists.txt

# 收集所有测试源文件（包括子目录，如 common/）
file(GLOB_RECURSE TEST_SOURCES "*.cpp")

# 为每个测试源文件创建独立的测试可执行文件
foreach(TEST_SOURCE ${TEST_SOURCES})
    # 获取文件名（不含扩展名）作为测试名称
    get_filename_component(TEST_NAME ${TEST_SOURCE} NAME_WE)

    # 创建可执行文件
    add_executable(${TEST_NAME} ${TEST_SOURCE}
            common/ConditionVariable_test.cpp)

    # 链接必要的库：gtest、gtest_main 和 pthread
    target_link_libraries(${TEST_NAME} gtest_main gtest pthread)

    # 添加测试到 CTest
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
endforeach()
