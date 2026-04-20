//
// Created by djw on 4/20/26.
//

#include <gtest/gtest.h>

#include <stdexcept>
#include <thread>
#include <vector>
#include <atomic>

#include "common/blocking_queue.h"

namespace webserver::common {

TEST(BlockingQueueTest, RejectsZeroCapacity) {
  EXPECT_THROW(BlockingQueue<int>(0), std::invalid_argument);
}

TEST(BlockingQueueTest, BasicPushPop) {
  BlockingQueue<int> queue(10);
  
  queue.push(1);
  queue.push(2);
  queue.push(3);
  
  int value;
  EXPECT_TRUE(queue.pop(value));
  EXPECT_EQ(value, 1);
  
  EXPECT_TRUE(queue.pop(value));
  EXPECT_EQ(value, 2);
  
  EXPECT_TRUE(queue.pop(value));
  EXPECT_EQ(value, 3);
}

TEST(BlockingQueueTest, TryPop) {
  BlockingQueue<int> queue(10);
  
  int value;
  EXPECT_FALSE(queue.try_pop(value));  // Empty queue
  
  queue.push(42);
  EXPECT_TRUE(queue.try_pop(value));
  EXPECT_EQ(value, 42);
}

TEST(BlockingQueueTest, BoundedQueue) {
  BlockingQueue<int> queue(2);
  
  queue.push(1);
  queue.push(2);
  
  // Queue is full, next push should block (we'll use try_pop to verify)
  std::atomic<bool> pushed{false};
  std::thread producer([&queue, &pushed]() {
    queue.push(3);  // This will block until space is available
    pushed = true;
  });
  
  // Give the thread time to start blocking
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  EXPECT_FALSE(pushed.load());  // Should still be blocked
  
  // Pop one item to make space
  int value;
  EXPECT_TRUE(queue.pop(value));
  EXPECT_EQ(value, 1);
  
  // Now the producer should be able to push
  producer.join();
  EXPECT_TRUE(pushed.load());
}

TEST(BlockingQueueTest, Shutdown) {
  BlockingQueue<int> queue(10);
  
  queue.push(1);
  queue.push(2);
  
  queue.shutdown();
  
  // Should still be able to pop existing items
  int value;
  EXPECT_TRUE(queue.pop(value));
  EXPECT_EQ(value, 1);
  
  EXPECT_TRUE(queue.pop(value));
  EXPECT_EQ(value, 2);
  
  // After shutdown and empty, pop should return false
  EXPECT_FALSE(queue.pop(value));
}

TEST(BlockingQueueTest, ShutdownUnblocksWaitingThreads) {
  BlockingQueue<int> queue(10);
  
  std::atomic<bool> unblocked{false};
  std::thread consumer([&queue, &unblocked]() {
    int value;
    queue.pop(value);  // This will block
    unblocked = true;
  });
  
  // Give the thread time to start blocking
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  EXPECT_FALSE(unblocked.load());
  
  // Shutdown should unblock the waiting thread
  queue.shutdown();
  consumer.join();
  EXPECT_TRUE(unblocked.load());
}

TEST(BlockingQueueTest, SizeAndEmpty) {
  BlockingQueue<int> queue(10);
  
  EXPECT_TRUE(queue.empty());
  EXPECT_EQ(queue.size(), 0);
  
  queue.push(1);
  EXPECT_FALSE(queue.empty());
  EXPECT_EQ(queue.size(), 1);
  
  queue.push(2);
  EXPECT_EQ(queue.size(), 2);
  
  int value;
  queue.pop(value);
  EXPECT_EQ(queue.size(), 1);
}

TEST(BlockingQueueTest, MultipleProducersConsumers) {
  BlockingQueue<int> queue(100);
  const int num_items = 1000;
  std::atomic<int> sum{0};
  
  // Multiple producers
  std::vector<std::thread> producers;
  for (int i = 0; i < 4; ++i) {
    producers.emplace_back([&queue, i, num_items]() {
      for (int j = 0; j < num_items / 4; ++j) {
        queue.push(i * 1000 + j);
      }
    });
  }
  
  // Multiple consumers
  std::vector<std::thread> consumers;
  for (int i = 0; i < 4; ++i) {
    consumers.emplace_back([&queue, &sum]() {
      int value;
      while (queue.pop(value)) {
        sum += value;
      }
    });
  }
  
  // Wait for producers to finish
  for (auto& t : producers) {
    t.join();
  }
  
  // Shutdown queue to stop consumers
  queue.shutdown();
  
  // Wait for consumers to finish
  for (auto& t : consumers) {
    t.join();
  }
  
  // Verify all items were consumed
  EXPECT_TRUE(queue.empty());
}

}  // namespace webserver::common
