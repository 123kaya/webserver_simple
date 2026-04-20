//
// Created by djw on 4/18/26.
//

#ifndef WEBSERVER_THREADPOOL_H
#define WEBSERVER_THREADPOOL_H

#include <pthread.h>

#include <atomic>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "blocking_queue.h"
#include "condition_variable.h"
#include "mutex.h"

namespace webserver::common
{

class ThreadPool final : public noncopyable
{
  public:
    explicit ThreadPool(size_t num_threads, size_t max_tasks = 1000)
        : task_queue_(max_tasks), pending_tasks_(0)
    {
        if (num_threads == 0)
        {
            throw std::invalid_argument("ThreadPool: num_threads must be positive");
        }

        std::vector<pthread_t> threads;
        threads.reserve(num_threads);
        try
        {
            for (size_t i = 0; i < num_threads; ++i)
            {
                pthread_t thread{};
                const int rc = pthread_create(&thread, nullptr, &ThreadPool::worker, this);
                if (rc != 0)
                {
                    throw std::system_error(rc, std::generic_category());
                }
                threads.push_back(thread);
            }
            threads_ = std::move(threads);
        }
        catch (...)
        {
            task_queue_.shutdown();
            for (pthread_t t : threads)
            {
                pthread_join(t, nullptr);
            }
            throw;
        }
    }

    ~ThreadPool() noexcept
    {
        shutdown();
    }

    void submit(std::function<void()> task)
    {
        if (shutdown_.load(std::memory_order_acquire))
        {
            throw std::runtime_error("ThreadPool is shut down");
        }
        pending_tasks_.fetch_add(1, std::memory_order_acq_rel);
        try
        {
            task_queue_.push(std::move(task));
        }
        catch (...)
        {
            pending_tasks_.fetch_sub(1, std::memory_order_acq_rel);
            throw;
        }
    }

    // Wait for all tasks to complete
    void wait()
    {
        UniqueLock lock(mutex_);
        completion_cv_.wait(lock, [this]() { return pending_tasks_.load(std::memory_order_acquire) == 0; });
    }

    void shutdown()
    {
        bool expected = false;
        if (!shutdown_.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
        {
            return; // Already shut down
        }

        task_queue_.shutdown();

        for (auto &thread : threads_)
        {
            pthread_join(thread, nullptr);
        }
        threads_.clear();
    }

  private:
    static void *worker(void *arg)
    {
        auto *pool = static_cast<ThreadPool *>(arg);
        std::function<void()> task;

        while (pool->task_queue_.pop(task))
        {
            try
            {
                task();
            }
            catch (...)
            {
                // Ignore exceptions in tasks for robustness
            }

            {
                UniqueLock lock(pool->mutex_);
                pool->pending_tasks_.fetch_sub(1, std::memory_order_acq_rel);
                if (pool->pending_tasks_.load(std::memory_order_acquire) == 0)
                {
                    pool->completion_cv_.notify_all();
                }
            }
        }

        return nullptr;
    }

    std::vector<pthread_t> threads_;
    BlockingQueue<std::function<void()>> task_queue_;
    Mutex mutex_;
    ConditionVariable completion_cv_;
    std::atomic<size_t> pending_tasks_{0};
    std::atomic<bool> shutdown_{false};
};

} // namespace webserver::common

#endif // WEBSERVER_THREADPOOL_H
