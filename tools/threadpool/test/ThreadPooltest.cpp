#include "../ThreadPool.h"
#include <iostream>
#include <thread>
#include <chrono>

// 自定义任务类
class MyTask : public Task {
public:
    MyTask(int id) : id_(id) {}

    void run() override {
        std::cout << "Task " << id_ << " is running on thread " << std::this_thread::get_id() << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(1)); // 模拟任务执行时间
        std::cout << "Task " << id_ << " completed." << std::endl;
    }

private:
    int id_;
};

int main() {
    // 创建线程池
    ThreadPool pool;

    // 设置线程池模式和任务队列阈值
    pool.setMode(PoolMode::MODE_FIXED); // 固定数量线程
    pool.setTaskQueMaxThreshold(10);   // 任务队列最大阈值为10

    // 启动线程池，初始化线程数量为4
    pool.start(4);

    // 提交任务到线程池
    for (int i = 0; i < 20; ++i) {
        std::shared_ptr<Task> task = std::make_shared<MyTask>(i);
        pool.submitTask(task);
    }

    // 等待一段时间，让所有任务完成
    std::this_thread::sleep_for(std::chrono::seconds(5));

    std::cout << "All tasks submitted. Exiting main thread." << std::endl;

    return 0;
}