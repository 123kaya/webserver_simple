#include <gtest/gtest.h>
#include "../ConditionVariable.h"
#include "../Locker.h"
#include <thread>
#include <chrono>
#include <vector>

TEST(ConditionVariableTest, WaitAndNotify) {
    Mutex mutex;
    ConditionVariable cv;
    bool flag = false;

    UniqueLock lock(mutex);
    std::thread t([&]() {
        UniqueLock lock(mutex);
        flag = true;
        cv.notify_one();
    });

    cv.wait(lock, [&]() { return flag; });
    t.join();
    EXPECT_TRUE(flag);
}

TEST(ConditionVariableTest, WaitTimeout) {
    Mutex mutex;
    ConditionVariable cv;
    bool flag = false;

    UniqueLock lock(mutex);
    auto start = std::chrono::steady_clock::now();
    bool result = cv.wait_for(lock, std::chrono::milliseconds(100), [&]() { return flag; });
    auto end = std::chrono::steady_clock::now();

    EXPECT_FALSE(result);
    EXPECT_GE(std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count(), 100);
}

TEST(ConditionVariableTest, NotifyAll) {
    Mutex mutex;
    ConditionVariable cv;
    bool flag = false;
    const int num_threads = 3;
    std::vector<std::thread> threads;

    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&]() {
            UniqueLock lock(mutex);
            cv.wait(lock, [&]() { return flag; });
        });
    }

    {
        UniqueLock lock(mutex);
        flag = true;
        cv.notify_all();
    }

    for (auto& t : threads) {
        t.join();
    }
}