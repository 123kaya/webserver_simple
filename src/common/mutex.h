//
// Created by djw on 2026/4/17.
//

#ifndef WEBSERVER_MUTEX_H
#define WEBSERVER_MUTEX_H

#include <pthread.h>

#include "./noncopyable.h"
#include <cerrno>
#include <chrono>
#include <ctime>
#include <limits>
#include <mutex>
#include <system_error>
#include <utility>

namespace webserver::common
{

class Mutex final : public noncopyable
{
  public:
    Mutex(Mutex &&) = delete;
    Mutex &operator=(Mutex &&) = delete;
    Mutex()
    {
        pthread_mutexattr_t attr;
        int rc = pthread_mutexattr_init(&attr);
        if (rc != 0)
        {
            throw_system_error(rc);
        }

        rc = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
        if (rc != 0)
        {
            pthread_mutexattr_destroy(&attr);
            throw_system_error(rc);
        }

        rc = pthread_mutex_init(&mutex_, &attr);
        pthread_mutexattr_destroy(&attr);
        if (rc != 0)
        {
            throw_system_error(rc);
        }
    }

    ~Mutex() noexcept
    {
        (void)pthread_mutex_destroy(&mutex_);
    }

    // while (true)避免因为信号打断
    void lock()
    {
        while (true)
        {
            const int rc = pthread_mutex_lock(&mutex_);
            if (rc == 0)
            {
                return;
            }
            if (rc == EINTR)
            {
                continue;
            }
            throw_system_error(rc);
        }
    }

    bool try_lock()
    {
        const int rc = pthread_mutex_trylock(&mutex_);
        if (rc == 0)
        {
            return true;
        }
        if (rc == EBUSY)
        {
            return false;
        }
        throw_system_error(rc);
    }

    template <typename Rep, typename Period>
    bool try_lock_for(const std::chrono::duration<Rep, Period> &timeout_duration)
    {
        if (timeout_duration <= timeout_duration.zero())
        {
            return try_lock();
        }

        const auto deadline = std::chrono::system_clock::now() +
                              std::chrono::duration_cast<std::chrono::system_clock::duration>(timeout_duration);
        return timed_lock_at(deadline);
    }

    template <typename Clock, typename Duration>
    bool try_lock_until(const std::chrono::time_point<Clock, Duration> &timeout_time)
    {
        const auto now = Clock::now();
        if (timeout_time <= now)
        {
            return try_lock();
        }

        const auto remaining = timeout_time - now;
        const auto deadline = std::chrono::system_clock::now() +
                              std::chrono::duration_cast<std::chrono::system_clock::duration>(remaining);
        return timed_lock_at(deadline);
    }

    void unlock()
    {
        const int rc = pthread_mutex_unlock(&mutex_);
        if (rc != 0)
        {
            throw_system_error(rc);
        }
    }

    void unlock_noexcept() noexcept
    {
        (void)pthread_mutex_unlock(&mutex_);
    }

    using native_handle_type = pthread_mutex_t *;
    native_handle_type native_handle() noexcept
    {
        return &mutex_;
    }

  private:
    [[noreturn]] static void throw_system_error(int error_code)
    {
        throw std::system_error(error_code, std::generic_category());
    }

    static timespec to_timespec(const std::chrono::system_clock::time_point &tp)
    {
        using namespace std::chrono;
        auto ns_since_epoch = duration_cast<nanoseconds>(tp.time_since_epoch()).count();
        if (ns_since_epoch < 0)
        {
            ns_since_epoch = 0;
        }

        const long long sec = ns_since_epoch / 1000000000LL;
        const long long nsec = ns_since_epoch % 1000000000LL;

        timespec ts{};
        if (sec > static_cast<long long>(std::numeric_limits<time_t>::max()))
        {
            ts.tv_sec = std::numeric_limits<time_t>::max();
            ts.tv_nsec = 999999999L;
            return ts;
        }

        ts.tv_sec = static_cast<time_t>(sec);
        ts.tv_nsec = static_cast<long>(nsec);
        return ts;
    }

    bool timed_lock_at(const std::chrono::system_clock::time_point &deadline)
    {
        while (true)
        {
            const auto now = std::chrono::system_clock::now();
            if (now >= deadline)
            {
                return try_lock();
            }

            const timespec ts = to_timespec(deadline);
            const int rc = pthread_mutex_timedlock(&mutex_, &ts);
            if (rc == 0)
            {
                return true;
            }
            if (rc == ETIMEDOUT)
            {
                return false;
            }
            if (rc == EINTR)
            {
                continue;
            }
            throw_system_error(rc);
        }
    }

    pthread_mutex_t mutex_;
};

//-------------------------------------------------LockGuard---------------------------------------------------------
class LockGuard final : public noncopyable
{
  public:
    explicit LockGuard(Mutex &mutex) : mutex_(mutex)
    {
        mutex_.lock();
    }
    ~LockGuard() noexcept
    {
        mutex_.unlock_noexcept();
    }

  private:
    Mutex &mutex_;
};

//-------------------------------------------------UniqueLock---------------------------------------------------------
class UniqueLock final : public noncopyable
{
  public:
    UniqueLock() noexcept = default;

    explicit UniqueLock(Mutex &mutex) : mutex_(&mutex)
    {
        lock();
    }

    UniqueLock(Mutex &mutex, std::defer_lock_t) noexcept : mutex_(&mutex)
    {
    }

    UniqueLock(Mutex &mutex, std::try_to_lock_t) : mutex_(&mutex), owns_(mutex.try_lock())
    {
    }

    template <typename Rep, typename Period>
    UniqueLock(Mutex &mutex, const std::chrono::duration<Rep, Period> &timeout_duration)
        : mutex_(&mutex), owns_(mutex.try_lock_for(timeout_duration))
    {
    }

    template <typename Clock, typename Duration>
    UniqueLock(Mutex &mutex, const std::chrono::time_point<Clock, Duration> &timeout_time)
        : mutex_(&mutex), owns_(mutex.try_lock_until(timeout_time))
    {
    }

    UniqueLock(Mutex &mutex, std::adopt_lock_t) noexcept : mutex_(&mutex), owns_(true)
    {
    }

    ~UniqueLock() noexcept
    {
        if (owns_ && mutex_ != nullptr)
        {
            mutex_->unlock_noexcept();
        }
    }

    UniqueLock(UniqueLock &&other) noexcept : mutex_(other.mutex_), owns_(other.owns_)
    {
        other.mutex_ = nullptr;
        other.owns_ = false;
    }

    UniqueLock &operator=(UniqueLock &&other) noexcept
    {
        if (this != &other)
        {
            if (owns_ && mutex_ != nullptr)
            {
                mutex_->unlock_noexcept();
            }

            mutex_ = other.mutex_;
            owns_ = other.owns_;
            other.mutex_ = nullptr;
            other.owns_ = false;
        }
        return *this;
    }

    void lock()
    {
        if (mutex_ == nullptr)
        {
            throw std::system_error(std::make_error_code(std::errc::operation_not_permitted));
        }
        if (owns_)
        {
            throw std::system_error(std::make_error_code(std::errc::resource_deadlock_would_occur));
        }

        mutex_->lock();
        owns_ = true;
    }

    bool try_lock()
    {
        if (mutex_ == nullptr)
        {
            throw std::system_error(std::make_error_code(std::errc::operation_not_permitted));
        }
        if (owns_)
        {
            throw std::system_error(std::make_error_code(std::errc::resource_deadlock_would_occur));
        }

        owns_ = mutex_->try_lock();
        return owns_;
    }

    template <typename Rep, typename Period>
    bool try_lock_for(const std::chrono::duration<Rep, Period> &timeout_duration)
    {
        if (mutex_ == nullptr)
        {
            throw std::system_error(std::make_error_code(std::errc::operation_not_permitted));
        }
        if (owns_)
        {
            throw std::system_error(std::make_error_code(std::errc::resource_deadlock_would_occur));
        }

        owns_ = mutex_->try_lock_for(timeout_duration);
        return owns_;
    }

    template <typename Clock, typename Duration>
    bool try_lock_until(const std::chrono::time_point<Clock, Duration> &timeout_time)
    {
        if (mutex_ == nullptr)
        {
            throw std::system_error(std::make_error_code(std::errc::operation_not_permitted));
        }
        if (owns_)
        {
            throw std::system_error(std::make_error_code(std::errc::resource_deadlock_would_occur));
        }

        owns_ = mutex_->try_lock_until(timeout_time);
        return owns_;
    }

    void unlock()
    {
        if (!owns_ || mutex_ == nullptr)
        {
            throw std::system_error(std::make_error_code(std::errc::operation_not_permitted));
        }

        mutex_->unlock();
        owns_ = false;
    }

    bool owns_lock() const noexcept
    {
        return owns_;
    }
    explicit operator bool() const noexcept
    {
        return owns_;
    }
    Mutex *mutex() const noexcept
    {
        return mutex_;
    }

    Mutex *release() noexcept
    {
        owns_ = false;
        return std::exchange(mutex_, nullptr);
    }

  private:
    Mutex *mutex_ = nullptr;
    bool owns_ = false;
};

} // namespace webserver::common

#endif // WEBSERVER_MUTEX_H
