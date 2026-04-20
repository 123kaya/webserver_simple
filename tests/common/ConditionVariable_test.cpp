//
// Created by djw on 4/18/26.
//

#include <gtest/gtest.h>

#include <thread>
#include <vector>
#include <atomic>
#include <queue>

#include "common/condition_variable.h"
#include "common/mutex.h"

namespace webserver::common {

TEST(ConditionVariableTest, NotifyOne) {
  Mutex mutex;
  ConditionVariable cv;
  bool ready = false;
  bool woken = false;

  std::thread t([&]() {
    UniqueLock lock(mutex);
    cv.wait(lock, [&]() { return ready; });
    woken = true;
  });

  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  {
    UniqueLock lock(mutex);
    ready = true;
  }
  cv.notify_one();

  t.join();
  EXPECT_TRUE(woken);
}

TEST(ConditionVariableTest, NotifyAll) {
  Mutex mutex;
  ConditionVariable cv;
  bool ready = false;
  std::atomic<int> woken_count{0};
  const int num_threads = 3;

  std::vector<std::thread> threads;
  for (int i = 0; i < num_threads; ++i) {
    threads.emplace_back([&]() {
      UniqueLock lock(mutex);
      cv.wait(lock, [&]() { return ready; });
      ++woken_count;
    });
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  {
    UniqueLock lock(mutex);
    ready = true;
  }
  cv.notify_all();

  for (auto& t : threads) {
    t.join();
  }
  EXPECT_EQ(woken_count.load(), num_threads);
}

TEST(ConditionVariableTest, WaitForTimeout) {
  Mutex mutex;
  ConditionVariable cv;
  bool ready = false;

  UniqueLock lock(mutex);
  auto start = std::chrono::steady_clock::now();
  auto status = cv.wait_for(lock, std::chrono::milliseconds(50), [&]() { return ready; });
  auto end = std::chrono::steady_clock::now();

  EXPECT_FALSE(status);
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
  EXPECT_GE(duration.count(), 45);
  EXPECT_LE(duration.count(), 70);
}

TEST(ConditionVariableTest, WaitForSuccess) {
  Mutex mutex;
  ConditionVariable cv;
  bool ready = false;

  std::thread t([&]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    UniqueLock lock(mutex);
    ready = true;
    cv.notify_one();
  });

  UniqueLock lock(mutex);
  auto status = cv.wait_for(lock, std::chrono::milliseconds(100), [&]() { return ready; });

  t.join();
  EXPECT_TRUE(status);
}

TEST(ConditionVariableTest, WaitUntilTimeout) {
  Mutex mutex;
  ConditionVariable cv;
  bool ready = false;

  UniqueLock lock(mutex);
  auto timeout = std::chrono::system_clock::now() + std::chrono::milliseconds(50);
  auto status = cv.wait_until(lock, timeout, [&]() { return ready; });

  EXPECT_FALSE(status);
}

TEST(ConditionVariableTest, WaitUntilSuccess) {
  Mutex mutex;
  ConditionVariable cv;
  bool ready = false;

  std::thread t([&]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    UniqueLock lock(mutex);
    ready = true;
    cv.notify_one();
  });

  UniqueLock lock(mutex);
  auto timeout = std::chrono::system_clock::now() + std::chrono::milliseconds(100);
  auto status = cv.wait_until(lock, timeout, [&]() { return ready; });

  t.join();
  EXPECT_TRUE(status);
}

TEST(ConditionVariableTest, ProducerConsumer) {
  Mutex mutex;
  ConditionVariable cv;
  std::queue<int> queue;
  const int num_items = 10;
  std::atomic<int> consumed{0};

  // Producer
  std::thread producer([&]() {
    for (int i = 0; i < num_items; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      UniqueLock lock(mutex);
      queue.push(i);
      cv.notify_one();
    }
  });

  // Consumer
  std::thread consumer([&]() {
    for (int i = 0; i < num_items; ++i) {
      UniqueLock lock(mutex);
      cv.wait(lock, [&]() { return !queue.empty(); });
      int item = queue.front();
      queue.pop();
      ++consumed;
    }
  });

  producer.join();
  consumer.join();
  EXPECT_EQ(consumed.load(), num_items);
}

TEST(ConditionVariableTest, MultipleConsumers) {
  Mutex mutex;
  ConditionVariable cv;
  std::queue<int> queue;
  const int num_producers = 2;
  const int num_consumers = 2;
  const int items_per_producer = 5;
  const int total_items = num_producers * items_per_producer;
  std::atomic<int> total_consumed{0};

  // Producers
  std::vector<std::thread> producers;
  for (int p = 0; p < num_producers; ++p) {
    producers.emplace_back([&, p]() {
      for (int i = 0; i < items_per_producer; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        UniqueLock lock(mutex);
        queue.push(p * items_per_producer + i);
        cv.notify_one();
      }
    });
  }

  // Consumers: after the last pop, wake peers so they can observe total_consumed == total_items
  std::vector<std::thread> consumers;
  for (int c = 0; c < num_consumers; ++c) {
    consumers.emplace_back([&]() {
      while (true) {
        UniqueLock lock(mutex);
        cv.wait(lock, [&]() {
          return !queue.empty() || total_consumed.load() >= total_items;
        });
        if (queue.empty()) {
          if (total_consumed.load() >= total_items) {
            cv.notify_all();
            break;
          }
          continue;
        }
        queue.pop();
        ++total_consumed;
        cv.notify_one();
      }
    });
  }

  for (auto& t : producers) t.join();
  for (auto& t : consumers) t.join();
  EXPECT_EQ(total_consumed.load(), total_items);
}

}  // namespace webserver::common
