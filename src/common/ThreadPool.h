//
// Created by djw on 4/18/26.
//

#ifndef RPC_GATEWAY_THREADPOOL_H
#define RPC_GATEWAY_THREADPOOL_H

#include <pthread.h>

#include <atomic>
#include <functional>
#include <queue>
#include <vector>

#include "ConditionVariable.h"
#include "Mutex.h"

namespace rpc_gateway::common {

class ThreadPool final {
 public:
  explicit ThreadPool(size_t num_threads, size_t max_tasks = 1000) : stop_(false), max_tasks_(max_tasks) {
    threads_.reserve(num_threads);
    for (size_t i = 0; i < num_threads; ++i) {
      pthread_t thread;
      int rc = pthread_create(&thread, nullptr, &ThreadPool::worker, this);
      if (rc != 0) {
        throw std::system_error(rc, std::generic_category());
      }
      threads_.push_back(thread);
    }
  }

  ~ThreadPool() noexcept {
    shutdown();
  }

  ThreadPool(const ThreadPool&) = delete;
  ThreadPool& operator=(const ThreadPool&) = delete;
  
  void submit(std::function<void()> task) {
    UniqueLock lock(mutex_);
    not_full_.wait(lock, [this]() { return tasks_.size() < max_tasks_; });
    if (stop_) {
      throw std::runtime_error("ThreadPool is stopped");
    }
    tasks_.push(std::move(task));
    not_empty_.notify_one();
  }

  //等待所有任务完成
  void wait() {
    UniqueLock lock(mutex_);
    completion_cv_.wait(lock, [this]() { return tasks_.empty() && active_tasks_ == 0; });
  }

  void shutdown() {
    {
      UniqueLock lock(mutex_);
      stop_ = true;
    }
    not_empty_.notify_all();
    not_full_.notify_all();
    completion_cv_.notify_all();
    for (auto& thread : threads_) {
      pthread_join(thread, nullptr);
    }
    threads_.clear();
  }

 private:
  static void* worker(void* arg) {
    auto* pool = static_cast<ThreadPool*>(arg);
    while (true) {
      std::function<void()> task;
      {
        UniqueLock lock(pool->mutex_);
        //等待任务不空
        pool->not_empty_.wait(lock, [pool]() { return pool->stop_ || !pool->tasks_.empty(); });
        if (pool->stop_ && pool->tasks_.empty()) {
          return nullptr;
        }
        task = std::move(pool->tasks_.front());
        pool->tasks_.pop();
        ++pool->active_tasks_;
        //消费后通知任务队列不满
        pool->not_full_.notify_one();
      }
      try {
        // 执行任务
        task();
      } catch (...) {
        // Ignore exceptions in tasks for robustness
      }
      {
        UniqueLock lock(pool->mutex_);
        --pool->active_tasks_;
        /**
         * 若程序中任务队列为空，且正在执行的任务（active_task_）为空，
         * 则代表线程池无任务需要继续执行，通过completion_cv_唤醒等待完成的任务
         */
        if (pool->tasks_.empty() && pool->active_tasks_ == 0) {
          pool->completion_cv_.notify_all();
        }
      }
    }
  }

  std::vector<pthread_t> threads_;
  std::queue<std::function<void()>> tasks_;
  Mutex mutex_;
  ConditionVariable not_empty_, not_full_, completion_cv_;
  std::atomic<bool> stop_;
  std::atomic<size_t> active_tasks_{0};
  size_t max_tasks_;
};

}  // namespace rpc_gateway::common

#endif  // RPC_GATEWAY_THREADPOOL_H

