# 条件变量 (Condition Variable) 详解

## 引言

条件变量是多线程编程中的重要同步原语，用于协调线程间的通信。它允许线程在某个条件不满足时“等待”，并在条件满足时被“唤醒”。本文档面向初学者，详细解释条件变量的概念、使用方法和最佳实践。

## 什么是条件变量？

### 技术定义
条件变量是一种同步机制，允许线程在某个条件不满足时阻塞等待，并在条件改变时被其他线程唤醒。它必须与互斥锁配合使用，以避免竞态条件。

当条件不满足时，该线程/进程会被挂载到该条件变量的等待队列中，直到条件满足时，被唤醒。

## 为什么需要条件变量？

### 忙等待的缺点
没有条件变量时，线程可能使用“忙等待”：
```cpp
while (!condition) {
    // 什么都不做，只是循环检查
}
```
这浪费 CPU 资源，效率低下。

### 条件变量的优势
- **高效等待**：线程休眠，不消耗 CPU。
- **精确唤醒**：只在条件改变时唤醒。
- **避免竞态**：与锁配合，确保检查和等待的原子性。

## 基本用法

### 创建条件变量
```cpp
#include "ConditionVariable.h"
#include "Mutex.h"

using namespace rpc_gateway::common;

Mutex mutex;
ConditionVariable cv;
```

### 等待条件
```cpp
void wait_for_condition() {
    UniqueLock lock(mutex);
    cv.wait(lock, []() { return some_condition; });  // 等待条件满足
}
```

### 通知唤醒
```cpp
void notify_condition() {
    UniqueLock lock(mutex);
    some_condition = true;  // 修改条件
    cv.notify_one();        // 唤醒一个等待线程
    // 或 cv.notify_all();  // 唤醒所有等待线程
}
```

## API 详解

### 构造函数与析构函数
- `ConditionVariable()`：初始化条件变量。
- `~ConditionVariable()`：销毁条件变量。

### 核心方法
- `void notify_one() noexcept`：唤醒一个等待线程。
- `void notify_all() noexcept`：唤醒所有等待线程。
- `void wait(UniqueLock& lock)`：无限等待，直到被唤醒。
- `template <typename Predicate> void wait(UniqueLock& lock, Predicate pred)`：先检查谓词，不满足才等待。被唤醒后继续检查谓词，重复上面操作

### 超时等待
- `std::cv_status wait_for(UniqueLock& lock, const std::chrono::duration<Rep, Period>& rel_time)`：相对时间等待。
- `std::cv_status wait_until(UniqueLock& lock, const std::chrono::time_point<Clock, Duration>& abs_time)`：绝对时间等待。
- 返回 `std::cv_status::no_timeout` 或 `std::cv_status::timeout`。

### 带谓词的超时等待
- `bool wait_for(UniqueLock& lock, const std::chrono::duration<Rep, Period>& rel_time, Predicate pred)`：带谓词的相对时间等待。
- `bool wait_until(UniqueLock& lock, const std::chrono::time_point<Clock, Duration>& abs_time, Predicate pred)`：带谓词的绝对时间等待。

### 原生句柄
- `native_handle_type native_handle() noexcept`：返回 `pthread_cond_t*`，用于高级用法。

## 使用模式

### 1. 简单等待与通知
```cpp
#include <iostream>
#include <thread>

Mutex mutex;
ConditionVariable cv;
bool ready = false;

void worker() {
    UniqueLock lock(mutex);
    cv.wait(lock, []() { return ready; });
    std::cout << "Worker: Condition met!" << std::endl;
}

void main_thread() {
    std::this_thread::sleep_for(std::chrono::seconds(1));
    {
        UniqueLock lock(mutex);
        ready = true;
    }
    cv.notify_one();
}

int main() {
    std::thread t(worker);
    main_thread();
    t.join();
    return 0;
}
```

### 2. 生产者-消费者模式
```cpp
#include <queue>

Mutex mutex;
ConditionVariable not_empty, not_full;
std::queue<int> queue;
const size_t MAX_SIZE = 10;

void producer() {
    for (int i = 0; i < 20; ++i) {
        UniqueLock lock(mutex);
        not_full.wait(lock, []() { return queue.size() < MAX_SIZE; });
        queue.push(i);
        std::cout << "Produced: " << i << std::endl;
        not_empty.notify_one();
    }
}

void consumer() {
    for (int i = 0; i < 20; ++i) {
        UniqueLock lock(mutex);
        not_empty.wait(lock, []() { return !queue.empty(); });
        int item = queue.front();
        queue.pop();
        std::cout << "Consumed: " << item << std::endl;
        not_full.notify_one();
    }
}

int main() {
    std::thread t1(producer);
    std::thread t2(consumer);
    t1.join();
    t2.join();
    return 0;
}
```

### 3. 超时等待
```cpp
void timeout_wait() {
    UniqueLock lock(mutex);
    auto status = cv.wait_for(lock, std::chrono::seconds(5), []() { return ready; });
    if (status == std::cv_status::timeout) {
        std::cout << "Timeout!" << std::endl;
    } else {
        std::cout << "Condition met!" << std::endl;
    }
}
```

## 陷阱与最佳实践

### 常见陷阱
1. **忘记锁**：条件变量必须与锁配合，否则竞态条件。
2. **虚假唤醒**：即使没有通知，线程也可能醒来。总是用谓词检查条件。
3. **锁顺序**：获取锁 → 检查条件 → 等待。释放锁 → 修改条件 → 通知。
4. **死锁**：确保通知者在释放锁后通知，避免锁顺序错误。

### 最佳实践
- **总是用谓词**：`wait(lock, pred)` 而非裸 `wait(lock)`，避免虚假唤醒。
- **notify_one vs notify_all**：单消费者用 `notify_one`，多消费者或广播用 `notify_all`。
- **超时**：用 `wait_for` 避免无限等待。
- **异常安全**：在修改条件后，确保通知，即使异常发生。
- **调试**：用日志记录等待和通知，便于排查。

## 总结

条件变量是多线程同步的强大工具，通过“等待-唤醒”机制实现高效通信。记住：
- 与互斥锁配合。
- 用谓词避免虚假唤醒。
- 选择合适的通知方式。

掌握条件变量，你就能构建健壮的并发程序。更多示例见项目源码！

## 参考资料
- [C++ Reference: Condition Variables](https://en.cppreference.com/w/cpp/thread/condition_variable)
- [POSIX Threads: Condition Variables](https://man7.org/linux/man-pages/man3/pthread_cond_wait.3p.html)
- 《C++ Concurrency in Action》 - Anthony Williams
