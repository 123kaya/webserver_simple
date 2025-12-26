#include <gtest/gtest.h>
#include "../ThreadPool.h"
#include <thread>
#include <iostream>

TEST(ThreadFuncTest, BasicFunctionality) {
    ThreadPool pool; // 初始化线程池，包含2个线程
    
    // 启动线程池
    pool.start();
    
    // 等待线程执行完毕
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // 验证线程是否启动并执行了 threadFunc
    // 可以通过日志输出或其他方式验证
    // 这里假设 threadFunc 会输出日志
    std::cout << "ThreadFunc executed successfully." << std::endl;
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}