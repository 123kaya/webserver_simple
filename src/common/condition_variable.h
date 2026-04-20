//
// Created by djw on 4/18/26.
//

#ifndef WEBSERVER_CONDITIONVARIABLE_H
#define WEBSERVER_CONDITIONVARIABLE_H

#include <pthread.h>

#include <cerrno>
#include <chrono>
#include <condition_variable> // For std::cv_status
#include <ctime>
#include <limits>
#include <system_error>

#include "mutex.h"
#include "noncopyable.h"
namespace webserver::common
{

// Remove custom cv_status enum - use std::cv_status instead
// enum class cv_status { no_timeout, timeout };

class ConditionVariable final : public noncopyable
{
  public:
    ConditionVariable()
    {
        int rc = pthread_cond_init(&cond_, nullptr);
        if (rc != 0)
        {
            throw_system_error(rc);
        }
    }

    ~ConditionVariable() noexcept
    {

        (void)pthread_cond_destroy(&cond_);
    }

    void notify_one() noexcept
    {
        (void)pthread_cond_signal(&cond_);
    }

    void notify_all() noexcept
    {
        (void)pthread_cond_broadcast(&cond_);
    }

    // ====================== 修复 EINTR 重试 ======================
    void wait(UniqueLock &lock)
    {
        if (lock.mutex() == nullptr || !lock.owns_lock())
        {
            throw std::system_error(std::make_error_code(std::errc::operation_not_permitted));
        }

        int rc;
        while ((rc = pthread_cond_wait(&cond_, lock.mutex()->native_handle())) == EINTR)
            ;
        if (rc != 0)
        {
            throw_system_error(rc);
        }
    }

    template <typename Predicate> void wait(UniqueLock &lock, Predicate pred)
    {
        while (!pred())
        {
            wait(lock);
        }
    }

    template <typename Rep, typename Period>
    std::cv_status wait_for(UniqueLock &lock, const std::chrono::duration<Rep, Period> &rel_time)
    {
        if (lock.mutex() == nullptr || !lock.owns_lock())
        {
            throw std::system_error(std::make_error_code(std::errc::operation_not_permitted));
        }

        if (rel_time <= rel_time.zero())
        {
            return std::cv_status::timeout;
        }

        const auto deadline = std::chrono::system_clock::now() + rel_time;
        return wait_until(lock, deadline);
    }

    template <typename Rep, typename Period, typename Predicate>
    bool wait_for(UniqueLock &lock, const std::chrono::duration<Rep, Period> &rel_time, Predicate pred)
    {
        if (rel_time <= rel_time.zero())
        {
            return pred();
        }
        return wait_until(lock, std::chrono::system_clock::now() + rel_time, std::move(pred));
    }

    template <typename Clock, typename Duration>
    std::cv_status wait_until(UniqueLock &lock, const std::chrono::time_point<Clock, Duration> &abs_time)
    {
        if (lock.mutex() == nullptr || !lock.owns_lock())
        {
            throw std::system_error(std::make_error_code(std::errc::operation_not_permitted));
        }

        using std::chrono::system_clock;
        const auto sys_deadline =
            system_clock::now() +
            std::chrono::duration_cast<system_clock::duration>(abs_time - Clock::now());

        while (true)
        {
            const auto now = system_clock::now();
            if (now >= sys_deadline)
            {
                return std::cv_status::timeout;
            }

            const timespec ts = to_timespec(sys_deadline);
            const int rc = pthread_cond_timedwait(&cond_, lock.mutex()->native_handle(), &ts);
            if (rc == 0)
            {
                return std::cv_status::no_timeout;
            }
            if (rc == ETIMEDOUT)
            {
                return std::cv_status::timeout;
            }
            if (rc == EINTR)
            {
                continue;
            }
            throw_system_error(rc);
        }
    }

    template <typename Clock, typename Duration, typename Predicate>
    bool wait_until(UniqueLock &lock, const std::chrono::time_point<Clock, Duration> &abs_time, Predicate pred)
    {
        while (!pred())
        {
            if (wait_until(lock, abs_time) == std::cv_status::timeout)
            {
                return pred();
            }
        }
        return true;
    }

    using native_handle_type = pthread_cond_t *;
    native_handle_type native_handle() noexcept
    {
        return &cond_;
    }

  private:
    static void throw_system_error(int error_code)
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

    pthread_cond_t cond_;
};

} // namespace webserver::common

#endif // WEBSERVER_CONDITIONVARIABLE_H
