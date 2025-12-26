#ifndef CONDITION_VARIABLE_H
#define CONDITION_VARIABLE_H

#include "Locker.h"
#include <chrono>
#include <ctime>

class ConditionVariable {
private:
    pthread_cond_t cond_;

    // 将绝对时间转换为 timespec
    static timespec to_timespec(const std::chrono::system_clock::time_point& tp) {
        using namespace std::chrono;
        auto duration = tp.time_since_epoch();
        auto sec = duration_cast<seconds>(duration);
        auto nsec = duration_cast<nanoseconds>(duration - sec);
        
        timespec ts;
        ts.tv_sec = sec.count();
        ts.tv_nsec = nsec.count();
        return ts;
    }

public:
    ConditionVariable();
    ~ConditionVariable() noexcept;
    
    // 禁止拷贝
    ConditionVariable(const ConditionVariable&) = delete;
    ConditionVariable& operator=(const ConditionVariable&) = delete;
    
    // 基础等待（会释放锁并等待，被唤醒时重新获取锁）
    void wait(UniqueLock& lock);
    
    // 带谓词的等待（避免虚假唤醒）
    template<typename Predicate>
    void wait(UniqueLock& lock, Predicate pred);
    
    // 超时等待（相对时间）
    template<typename Rep, typename Period>
    bool wait_for(UniqueLock& lock, const std::chrono::duration<Rep, Period>& rel_time);
    
    // 带谓词的超时等待
    template<typename Predicate, typename Rep, typename Period>
    bool wait_for(UniqueLock& lock, const std::chrono::duration<Rep, Period>& rel_time, Predicate pred);
    
    // 超时等待（绝对时间）
    template<typename Clock, typename Duration>
    bool wait_until(UniqueLock& lock, const std::chrono::time_point<Clock, Duration>& timeout_time);
    
    // 带谓词的绝对超时等待
    template<typename Predicate, typename Clock, typename Duration>
    bool wait_until(UniqueLock& lock, const std::chrono::time_point<Clock, Duration>& timeout_time, Predicate pred);
    
    // 唤醒一个等待线程
    void notify_one() noexcept;
    
    // 唤醒所有等待线程
    void notify_all() noexcept;
    
    // 获取底层条件变量句柄
    pthread_cond_t* native_handle() noexcept;
};

// 实现部分
ConditionVariable::ConditionVariable() {
    int ret = pthread_cond_init(&cond_, nullptr);
    if (ret != 0) {
        throw std::system_error(ret, std::system_category(), 
                               "pthread_cond_init failed");
    }
}

ConditionVariable::~ConditionVariable() noexcept {
    pthread_cond_destroy(&cond_);
}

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

template<typename Predicate>
void ConditionVariable::wait(UniqueLock& lock, Predicate pred) {
    while (!pred()) {
        wait(lock);
    }
}

template<typename Rep, typename Period>
bool ConditionVariable::wait_for(UniqueLock& lock, 
                                 const std::chrono::duration<Rep, Period>& rel_time) {
    // 使用系统时钟计算绝对超时时间
    auto timeout = std::chrono::system_clock::now() + rel_time;
    return wait_until(lock, timeout);
}

template<typename Predicate, typename Rep, typename Period>
bool ConditionVariable::wait_for(UniqueLock& lock,
                                 const std::chrono::duration<Rep, Period>& rel_time,
                                 Predicate pred) {
    // 使用系统时钟计算绝对超时时间
    auto timeout = std::chrono::system_clock::now() + rel_time;
    return wait_until(lock, timeout, pred);
}

template<typename Clock, typename Duration>
bool ConditionVariable::wait_until(UniqueLock& lock,
                                   const std::chrono::time_point<Clock, Duration>& timeout_time) {
    if (!lock.owns_lock()) {
        throw std::system_error(EPERM, std::system_category(),
                               "UniqueLock does not own the mutex");
    }
    
    // 转换为系统时钟的时间点（如果需要）
    auto sys_timeout = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        timeout_time - Clock::now() + std::chrono::system_clock::now());
    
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

template<typename Predicate, typename Clock, typename Duration>
bool ConditionVariable::wait_until(UniqueLock& lock,
                                   const std::chrono::time_point<Clock, Duration>& timeout_time,
                                   Predicate pred) {
    while (!pred()) {
        if (!wait_until(lock, timeout_time)) {
            return pred();  // 检查超时后是否满足条件
        }
    }
    return true;
}

void ConditionVariable::notify_one() noexcept {
    pthread_cond_signal(&cond_);
}

void ConditionVariable::notify_all() noexcept {
    pthread_cond_broadcast(&cond_);
}

pthread_cond_t* ConditionVariable::native_handle() noexcept {
    return &cond_;
}

#endif // CONDITION_VARIABLE_H