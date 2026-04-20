# ThreadPool 线程池实现

## 概述

`ThreadPool` 是一个基于 POSIX 线程 (pthread) 的高可用线程池实现，专为高并发场景设计。它提供了任务提交、等待完成和优雅关闭等功能，支持复合型任务和异常处理。该实现使用自定义的 `Mutex`、`ConditionVariable` 和 `UniqueLock` 类进行线程同步，确保线程安全。

### 主要特性
- **高效同步**：使用两个条件变量 (`not_empty_` 和 `not_full_`) 实现经典生产者-消费者模式，支持容量限制。
- **任务灵活性**：支持任意 `std::function<void()>` 任务，包括 lambda、函数指针和绑定对象。
- **等待机制**：`wait()` 方法阻塞直到所有任务完成，这里使用`completion_cv_`实现阻塞和等待。
- **异常安全**：任务异常不会影响线程池运行。
- **优雅关闭**：`shutdown()` 方法停止所有线程并等待完成。
- **内存安全**：使用 RAII 和智能指针，避免资源泄漏。

## 架构设计

### 类结构
```cpp
namespace rpc_gateway::common {
class ThreadPool final {
 public:
  explicit ThreadPool(size_t num_threads, size_t max_tasks = 1000);
  ~ThreadPool() noexcept;
  void submit(std::function<void()> task);
  void wait();
  void shutdown();
 private:
  static void* worker(void* arg);
  // 成员变量
};
}
```

### 关键成员
- **`threads_`**：`std::vector<pthread_t>`，存储工作线程。
- **`tasks_`**：`std::queue<std::function<void()>>`，任务队列。
- **`mutex_`**：`Mutex`，保护共享数据。
- **`not_empty_`**：`ConditionVariable`，用于工作线程等待任务。
- **`not_full_`**：`ConditionVariable`，用于 `submit` 等待队列不满。
- **`completion_cv_`**：`ConditionVariable`，用于 `wait()` 等待任务完成。
- **`pending_tasks_`**：`std::atomic<size_t>`，已提交尚未执行完毕的任务数（在 `submit` 中递增，在 `worker` 完成任务后递减）。
- **`max_tasks_`**：`size_t`，队列最大容量。

## 使用指南

### 基本用法
```cpp
#include "common/ThreadPool.h"

using namespace rpc_gateway::common;

int main() {
  ThreadPool pool(4);  // 创建 4 个线程的线程池

  // 提交任务
  pool.submit([]() { std::cout << "Task 1" << std::endl; });
  pool.submit([]() { std::cout << "Task 2" << std::endl; });

  // 等待所有任务完成
  pool.wait();

  return 0;
}
```

### 复合型任务
```cpp
class Print {
 public:
  void print(char c) const { std::cout << prefix_ << c << std::endl; }
 private:
  std::string prefix_ = "Task: ";
};

ThreadPool pool(2);
Print printer;

pool.submit([&printer]() { printer.print('A'); });
pool.submit([&printer]() { printer.print('B'); });

pool.wait();
```

### 等待和关闭
```cpp
ThreadPool pool(4);

// 提交任务
for (int i = 0; i < 10; ++i) {
  pool.submit([i]() { /* 任务逻辑 */ });
}

// 等待完成
pool.wait();

// 手动关闭（析构时自动调用）
pool.shutdown();
```

## 实现细节

### 同步机制
- **生产者-消费者模式**：
  - `submit`：生产者，等待 `not_full_`，添加任务，通知 `not_empty_`。
  - `worker`：消费者，等待 `not_empty_`，取任务，通知 `not_full_`。
- **等待完成**：`wait()` 在 `completion_cv_` 上等待 `pending_tasks_ == 0`。
- **关闭**：设置 `stop_` 标志，通知所有条件变量，`pthread_join` 等待线程退出。

### 异常处理
- 任务执行在 `try-catch` 中，异常被忽略，确保线程继续运行。
- 构造函数失败抛出 `std::system_error`。

### 线程安全
- 所有共享数据访问在 `mutex_` 保护下。
- 使用 `std::atomic` 避免锁竞争。

## 测试

### 运行测试
```bash
cd cmake-build-debug
make ThreadPool_test
./bin/ThreadPool_test
```

### 测试用例
- **BasicSubmit**：基本提交和执行。
- **MultipleTasks**：多任务并发。
- **TaskExecutionOrder**：顺序执行验证。
- **Shutdown**：关闭行为。
- **ExceptionHandling**：异常处理。

## 性能考虑

### 优势
- **低延迟**：预创建线程，避免频繁创建/销毁。
- **可扩展**：支持任意任务类型和数量。
- **资源控制**：容量限制防止内存溢出。

### 限制
- **固定线程数**：不支持动态调整（可扩展）。
- **单队列**：不支持优先级队列。
- **依赖 pthread**：Linux/Unix 平台。

### 优化建议
- 增加线程动态调整。
- 支持任务优先级。
- 添加监控指标（如任务数、执行时间）。

## 贡献

欢迎贡献！请遵循以下步骤：
1. Fork 项目。
2. 创建特性分支。
3. 提交更改。
4. 发起 Pull Request。

### 开发环境
- C++17
- CMake 3.10+
- Google Test

### 许可证
MIT License - 详见 LICENSE 文件。

## 参考
- [POSIX Threads Programming](https://computing.llnl.gov/tutorials/pthreads/)
- [C++ Concurrency in Action](https://www.manning.com/books/c-plus-plus-concurrency-in-action)
