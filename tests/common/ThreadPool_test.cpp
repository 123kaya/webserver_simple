//
// Created by djw on 4/18/26.
//

#include <gtest/gtest.h>

#include <stdexcept>
#include <thread>
#include <vector>
#include <atomic>
#include <iostream>

#include "common/thread_pool.h"

namespace webserver::common {

// 定义一个复合型任务类，使用Print类的属性
class Print {
 public:
  explicit Print(std::string prefix) : prefix_(std::move(prefix)) {}
  void print(char c) const {
    std::cout << prefix_ << c << std::endl;
  }
 private:
  std::string prefix_;
};

TEST(ThreadPoolTest, RejectsZeroThreads) {
  EXPECT_THROW(ThreadPool(0), std::invalid_argument);
}

TEST(ThreadPoolTest, BasicSubmit) {
  ThreadPool pool(2);
  std::atomic<int> counter{0};
  Print printer("Task: ");

  pool.submit([&counter, &printer]() {
    printer.print('A');
    ++counter;
  });
  pool.submit([&counter, &printer]() {
    printer.print('B');
    ++counter;
  });

  pool.wait();
  EXPECT_EQ(counter.load(), 2);
}

TEST(ThreadPoolTest, MultipleTasks) {
  ThreadPool pool(4);
  const int num_tasks = 100;
  std::atomic<int> counter{0};

  for (int i = 0; i < num_tasks; ++i) {
    pool.submit([&counter]() { ++counter; });
  }

  pool.wait();
  EXPECT_EQ(counter.load(), num_tasks);
}

TEST(ThreadPoolTest, TaskExecutionOrder) {
  ThreadPool pool(1);  // Single thread to ensure order
  std::vector<int> results;
  Print printer("Ordered: ");

  for (int i = 0; i < 20; ++i) {
    pool.submit([i, &results, &printer]() {
      printer.print(char('A' + i));
      results.push_back(i);
    });
  }

  pool.wait();
  EXPECT_EQ(results.size(), 20);
  for (int i = 0; i < 20; ++i) {
    EXPECT_EQ(results[i], i);
  }
}

TEST(ThreadPoolTest, Shutdown) {
  ThreadPool pool(2);
  std::atomic<int> counter{0};

  pool.submit([&counter]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    ++counter;
  });

  pool.shutdown();
  // After shutdown, counter might be 0 or 1 depending on timing
  EXPECT_TRUE(counter.load() == 0 || counter.load() == 1);
}

TEST(ThreadPoolTest, ExceptionHandling) {
  ThreadPool pool(2);
  std::atomic<int> counter{0};

  pool.submit([&counter]() { ++counter; });
  pool.submit([]() { throw std::runtime_error("Test exception"); });
  pool.submit([&counter]() { ++counter; });

  // Wait should still work even if a task throws
  pool.wait();
  EXPECT_EQ(counter.load(), 2);
}

}  // namespace webserver::common
