#ifndef LOCKER_H
#define LOCKER_H

#include <pthread.h>
#include <system_error>
#include <atomic>

class Mutex
{
    private:
        pthread_mutex_t mutex_;
    public:
        Mutex();
        ~Mutex() noexcept;

        //禁止拷贝
        Mutex(const Mutex&) = delete;
        Mutex& operator=(const Mutex&) = delete;

        void lock();
        bool try_lock() noexcept;
        void unlock();
        pthread_mutex_t* get_mutex() noexcept;
};
Mutex::Mutex() {
    int ret = pthread_mutex_init(&mutex_, nullptr);
    if (ret != 0) {
        throw std::system_error(ret, std::system_category(), "pthread_mutex_init failed");
    }
}

Mutex::~Mutex() noexcept {
    pthread_mutex_destroy(&mutex_);
}

void Mutex::lock() {
    int ret = pthread_mutex_lock(&mutex_);
    if (ret != 0) {
        throw std::system_error(ret, std::system_category(), "pthread_mutex_lock failed");
    }
}

bool Mutex::try_lock() noexcept {
    int ret = pthread_mutex_trylock(&mutex_);
    if (ret != 0) {
        return false;
    }
    return true;
}

void Mutex::unlock() {
    int ret = pthread_mutex_unlock(&mutex_);
    if (ret != 0) {
        throw std::system_error(ret, std::system_category(), "pthread_mutex_unlock failed");
    }
}

pthread_mutex_t* Mutex::get_mutex() noexcept {
    return &mutex_;
}

// RAII锁守卫
template<typename MutexType>
class LockGuard {
public:
    explicit LockGuard(MutexType& mutex) : mutex_(mutex) {
        mutex_.lock();
    }
    
    ~LockGuard() {
        mutex_.unlock();
    }
    
    //禁止拷贝
    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;

private:
    MutexType& mutex_;
};

// UniqueLock
class UniqueLock 
{
    public:
        //defer--延期
        UniqueLock(Mutex& mutex, bool defer_lock=false);
        ~UniqueLock() noexcept;

        //禁止拷贝
        UniqueLock(const UniqueLock&) = delete;
        UniqueLock& operator=(const UniqueLock&) = delete;

        //移动构造函数and移动赋值运算符
        UniqueLock(UniqueLock&& other) noexcept;
        UniqueLock& operator=(UniqueLock&& other) noexcept;

        void lock();
        bool try_lock() noexcept;
        void unlock() noexcept;
        bool owns_lock() const noexcept;
        Mutex* mutex() const noexcept;
        //释放锁的所有权，而不解锁
        Mutex* release() noexcept;
    private:
        Mutex* mutex_;
        // 是否拥有锁
        bool owns_lock_;
};

//仅在加锁后才设置owns_lock_为true
UniqueLock::UniqueLock(Mutex& mutex, bool defer_lock) : mutex_(&mutex), owns_lock_(false) {
    if (!defer_lock) {
        lock();
    }
}

UniqueLock::~UniqueLock() noexcept {
    if (owns_lock_) {
        mutex_->unlock();
    }
}

/** 
 * UniqueLock&& other是右值引用，这些对象通常在表达式求值后会被销毁。所以可以直接移动mutex_和owns_lock_的值
 */
UniqueLock::UniqueLock(UniqueLock&& other) noexcept 
: mutex_(other.mutex_), owns_lock_(other.owns_lock_) {
    other.mutex_ = nullptr;
    other.owns_lock_ = false;
}

UniqueLock& UniqueLock::operator=(UniqueLock&& other) noexcept {
    if (this != &other) {
        if (owns_lock_) {
            unlock();
        }
        mutex_ = other.mutex_;
        owns_lock_ = other.owns_lock_;
        other.mutex_ = nullptr;
        other.owns_lock_ = false;
    }
    return *this;
}

void UniqueLock::lock() {
    if (!mutex_) {
        throw std::system_error(EPERM, std::system_category(), "Cannot lock moved-from UniqueLock");
    }
    mutex_->lock();
    owns_lock_ = true;
}

bool UniqueLock::try_lock() noexcept{
    if (!mutex_) {
        return false;
    }
    // 仅当上锁成功时，owns_lock_才为true
    owns_lock_ = mutex_->try_lock();
    return owns_lock_;
}

void UniqueLock::unlock() noexcept {
    if (mutex_ && owns_lock_) {
        mutex_->unlock();
        owns_lock_ = false;
    }
}

bool UniqueLock::owns_lock() const noexcept {
    return owns_lock_;
}

Mutex* UniqueLock::mutex() const noexcept {
    return mutex_;
}

// 释放锁的所有权，而不解锁
Mutex* UniqueLock::release() noexcept {
    owns_lock_ = false;
    Mutex* mutex = mutex_;
    mutex_ = nullptr;
    return mutex;
}
#endif
