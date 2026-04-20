//
// Created by djw on 4/20/26.
//

#ifndef WEBSERVER_BLOCKING_QUEUE_H
#define WEBSERVER_BLOCKING_QUEUE_H

#include <queue>
#include <stdexcept>

#include "condition_variable.h"
#include "mutex.h"

namespace webserver::common
{

template <typename T> class BlockingQueue final : public noncopyable
{
  public:
    explicit BlockingQueue(size_t max_size = 1000) : max_size_(max_size), shutdown_(false)
    {
        if (max_size == 0)
        {
            throw std::invalid_argument("BlockingQueue: max_size must be positive");
        }
    }

    ~BlockingQueue() noexcept
    {
        shutdown();
    }

    // Push an item into the queue, blocks if queue is full
    void push(T item)
    {
        UniqueLock lock(mutex_);
        not_full_.wait(lock, [this]() { return shutdown_ || queue_.size() < max_size_; });
        if (shutdown_)
        {
            throw std::runtime_error("BlockingQueue is shut down");
        }
        queue_.push(std::move(item));
        not_empty_.notify_one();
    }

    // Pop an item from the queue, blocks if queue is empty
    // Returns false if queue is shut down and empty
    bool pop(T &item)
    {
        UniqueLock lock(mutex_);
        not_empty_.wait(lock, [this]() { return shutdown_ || !queue_.empty(); });
        if (shutdown_ && queue_.empty())
        {
            return false;
        }
        item = std::move(queue_.front());
        queue_.pop();
        not_full_.notify_one();
        return true;
    }

    // Try to pop an item without blocking. Returns false if the queue has no element
    // (including when shut down and already drained).
    // 持锁看一眼队列，有元素就取出并 notify not_full_，没有就 return false。
    bool try_pop(T &item)
    {
        UniqueLock lock(mutex_);
        if (queue_.empty())
        {
            return false;
        }
        item = std::move(queue_.front());
        queue_.pop();
        not_full_.notify_one();
        return true;
    }

    // Shutdown the queue, wake up all waiting threads (idempotent)
    void shutdown()
    {
        {
            UniqueLock lock(mutex_);
            if (shutdown_)
            {
                return;
            }
            shutdown_ = true;
        }
        not_empty_.notify_all();
        not_full_.notify_all();
    }

    // Check if queue is empty
    bool empty() const
    {
        UniqueLock lock(mutex_);
        return queue_.empty();
    }

    // Get current queue size
    size_t size() const
    {
        UniqueLock lock(mutex_);
        return queue_.size();
    }

    // Check if queue is shut down
    bool is_shutdown() const
    {
        UniqueLock lock(mutex_);
        return shutdown_;
    }

  private:
    std::queue<T> queue_;
    mutable Mutex mutex_;
    ConditionVariable not_empty_;
    ConditionVariable not_full_;
    size_t max_size_;
    bool shutdown_;
};

} // namespace webserver::common

#endif // WEBSERVER_BLOCKING_QUEUE_H
