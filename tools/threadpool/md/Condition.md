# 条件变量
用于实现线程通信，协调线程执行顺序，实现线程同步。

## A 与 B
若A需要等待B执行完一段代码后才能继续执行，则可以使用条件变量来实现。

A 线程调用 `wait()` 函数，进入等待状态，直到B线程调用 `notify()` 函数，A线程才会被唤醒，继续执行。

## pthread_cond_wait
```c++
void ConditionVariable::wait(UniqueLock& lock) {
    if (!lock.owns_lock()) {
        throw std::system_error(EPERM, std::system_category(),
                               "UniqueLock does not own the mutex");
    }
    
    int ret = pthread_cond_wait(&cond_, lock.mutex()->get_mutex());
    if (ret != 0) {
        throw std::system_error(ret, std::system_category(),
                               "pthread_cond_wait failed");
    }
}
```
行为如下：
1. **解锁互斥锁**：调用 pthread_cond_wait 的线程首先会释放（解锁）它当前持有的互斥锁。这一步是必要的，因为条件变量通常与互斥锁一起使用，以确保对共享数据的访问是同步的。解锁互斥锁允许其他线程获取该锁，从而可以安全地修改共享数据。
2. **加入等待队列**：在解锁互斥锁之后，调用 pthread_cond_wait 的线程会将自己添加到与该条件变量相关联的等待队列中。此时，线程进入阻塞状态，等待被唤醒。
3. **阻塞并等待信号**：线程在等待队列中保持阻塞状态，直到它收到一个针对该条件变量的信号（通过 pthread_cond_signal 或 pthread_cond_broadcast 发出）。需要注意的是，仅仅因为线程在等待队列中并不意味着它会立即收到信号；它必须等待直到有其他线程显式地发出信号。
4. **重新获取互斥锁**：当线程收到信号并准备从 pthread_cond_wait 返回时，它首先会尝试重新获取之前释放的互斥锁。如果此时锁被其他线程持有，那么该线程会阻塞在互斥锁的等待队列中，直到获得锁为止。这一步确保了线程在继续执行之前能够重新获得对共享数据的独占访问权。
5. **检查条件**：一旦线程成功获取到互斥锁，它会再次检查导致它调用 pthread_cond_wait 的条件是否现在满足。虽然通常认为在收到信号时条件已经满足，但这是一个编程错误的常见来源。正确的做法是在每次从 pthread_cond_wait 返回后都重新检查条件，因为可能有多个线程在等待相同的条件，或者条件可能在信号发出和线程被唤醒之间发生变化。例如，虚假唤醒后发现条件仍然不满足，则即使被唤醒但应该要求其无法执行。
6. **返回并继续执行**：如果条件满足，线程会从 pthread_cond_wait 返回，并继续执行后续的代码。如果条件仍然不满足，线程可以选择再次调用 pthread_cond_wait 进入等待状态，或者执行其他操作。

## 带谓词的wait
```c++
template<typename Predicate>
void ConditionVariable::wait(UniqueLock& lock, Predicate pred) {
    while (!pred()) {
        wait(lock);
    }
}
```
为了避免虚假唤醒，在谓词不满足时，需要调用wait()函数进入等待状态。避免了线程显式使用while循环检查条件。

## 相对超时等待和绝对超时等待
目前未测试正确性，待测试
```c++
// 超时等待（相对时间）
template<typename Rep, typename Period>
inline bool wait_for(UniqueLock& lock, 
                     const std::chrono::duration<Rep, Period>& rel_time) {
    // 使用系统时钟计算绝对超时时间
    auto timeout = std::chrono::system_clock::now() + rel_time;
    return wait_until(lock, timeout);
}

// 超时等待（绝对时间）
template<typename Clock, typename Duration>
inline bool wait_until(UniqueLock& lock,
                       const std::chrono::time_point<Clock, Duration>& timeout_time) {
    if (!lock.owns_lock()) {
        throw std::system_error(EPERM, std::system_category(),
                               "UniqueLock does not own the mutex");
    }
    
    // 安全地转换为系统时钟
    auto sys_timeout = convert_to_system_clock(timeout_time);
    
    // 检查是否已经超时
    auto now_sys = std::chrono::system_clock::now();
    if (sys_timeout <= now_sys) {
        /**
         * sys_timeout 是超时时间点，now_sys 是当前系统时间点
         */
        return false;
    }
    
    timespec ts = to_timespec(sys_timeout);
    
    int ret = pthread_cond_timedwait(&cond_, lock.mutex()->get_mutex(), &ts);
    if (ret == ETIMEDOUT) {
        return false;  // 超时
    } else if (ret != 0) {
        throw std::system_error(ret, std::system_category(),
                               "pthread_cond_timedwait failed");
    }
    return true;  // 被唤醒
}

```
1. wait_for: 接受相对时间（duration），表示从现在开始的等待时长
2. wait_until: 接受绝对时间（time_point），表示等待到的具体时间点

