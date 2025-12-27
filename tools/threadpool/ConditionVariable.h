#ifndef CONDITION_VARIABLE_H
#define CONDITION_VARIABLE_H

#include "Locker.h"
#include <chrono>
#include <ctime>
#include <system_error>
#include <cerrno>
#include <type_traits>  // 用于类型检查

class ConditionVariable {
private:
    pthread_cond_t cond_;

    // 将绝对时间转换为 timespec
    static timespec to_timespec(const std::chrono::system_clock::time_point& tp) {
        using namespace std::chrono;
        auto duration = tp.time_since_epoch();
        auto sec = duration_cast<seconds>(duration);
        auto remaining = duration - sec;
        auto nsec = duration_cast<nanoseconds>(remaining);
        
        timespec ts;
        ts.tv_sec = static_cast<time_t>(sec.count());
        ts.tv_nsec = static_cast<long>(nsec.count());
        
        // 确保 tv_nsec 在有效范围内 [0, 999999999]
        if (ts.tv_nsec < 0) {
            ts.tv_sec -= 1;
            ts.tv_nsec += 1000000000L;
        }
        
        return ts;
    }

    // 安全的时钟转换辅助函数
    template<typename Clock, typename Duration>
    static std::chrono::system_clock::time_point 
    convert_to_system_clock(const std::chrono::time_point<Clock, Duration>& tp) {
        if constexpr (std::is_same_v<Clock, std::chrono::system_clock>) {
            // 已经是系统时钟，直接返回
            return tp;
        } else if constexpr (std::is_same_v<Clock, std::chrono::steady_clock>) {
            // steady_clock 到 system_clock 的转换
            // 获取当前 steady_clock 时间
            auto now_steady = Clock::now();
            
            // 如果已经超时，返回当前系统时间
            if (tp <= now_steady) {
                return std::chrono::system_clock::now();
            }
            
            // 计算剩余时间
            auto remaining = tp - now_steady;
            
            // 加到当前系统时间上
            return std::chrono::system_clock::now() + remaining;
        } else {
            // 不支持其他时钟类型
            static_assert(std::is_same_v<Clock, std::chrono::system_clock> ||
                         std::is_same_v<Clock, std::chrono::steady_clock>,
                         "Only std::chrono::system_clock and std::chrono::steady_clock are supported");
            return std::chrono::system_clock::now();
        }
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
    inline void wait(UniqueLock& lock, Predicate pred) {
        while (!pred()) {
            wait(lock);
        }
    }
    
    // 超时等待（相对时间）
    template<typename Rep, typename Period>
    inline bool wait_for(UniqueLock& lock, 
                         const std::chrono::duration<Rep, Period>& rel_time) {
        // 使用系统时钟计算绝对超时时间
        auto timeout = std::chrono::system_clock::now() + rel_time;
        return wait_until(lock, timeout);
    }
    
    // 带谓词的超时等待
    template<typename Predicate, typename Rep, typename Period>
    inline bool wait_for(UniqueLock& lock,
                         const std::chrono::duration<Rep, Period>& rel_time,
                         Predicate pred) {
        // 1. 计算绝对超时时间点
        // 当前系统时间 + 相对时间 = 未来某个时间点
        auto timeout = std::chrono::system_clock::now() + rel_time;
        return wait_until(lock, timeout, pred);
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
    
    // 带谓词的绝对超时等待
    template<typename Predicate, typename Clock, typename Duration>
    inline bool wait_until(UniqueLock& lock,
                           const std::chrono::time_point<Clock, Duration>& timeout_time,
                           Predicate pred) {
        // 保存原始的绝对时间点
        auto deadline = timeout_time;
        
        while (!pred()) {
            // 检查是否已经超时
            auto now = Clock::now();
            if (now >= deadline) {
                return false;
            }
            
            // 等待剩余时间
            if (!wait_until(lock, deadline)) {
                // 超时，检查条件是否满足
                return pred();
            }
            // 被唤醒，继续检查条件
        }
        return true;
    }
    
    // 唤醒一个等待线程
    void notify_one() noexcept;
    
    // 唤醒所有等待线程
    void notify_all() noexcept;
    
    // 获取底层条件变量句柄
    pthread_cond_t* native_handle() noexcept;
};

// 实现部分（非模板函数）
inline ConditionVariable::ConditionVariable() {
    int ret = pthread_cond_init(&cond_, nullptr);
    if (ret != 0) {
        throw std::system_error(ret, std::system_category(), 
                               "pthread_cond_init failed");
    }
}

inline ConditionVariable::~ConditionVariable() noexcept {
    pthread_cond_destroy(&cond_);
}

inline void ConditionVariable::wait(UniqueLock& lock) {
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

inline void ConditionVariable::notify_one() noexcept {
    pthread_cond_signal(&cond_);
}

inline void ConditionVariable::notify_all() noexcept {
    pthread_cond_broadcast(&cond_);
}

inline pthread_cond_t* ConditionVariable::native_handle() noexcept {
    return &cond_;
}

#endif // CONDITION_VARIABLE_H