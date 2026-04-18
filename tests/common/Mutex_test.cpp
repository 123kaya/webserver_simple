//
// Created by djw on 4/18/26.
//

#include <gtest/gtest.h>

#include <thread>
#include <chrono>
#include <atomic>

#include "../../src/common/Mutex.h"

using namespace rpc_gateway::common;

TEST(MutexTest, BasicLockUnlock) {
    Mutex m;
    m.lock();
    m.unlock();
}

TEST(MutexTest, TryLock) {
    Mutex m;
    EXPECT_TRUE(m.try_lock());
    EXPECT_FALSE(m.try_lock());  // Should fail because already locked
    m.unlock();
}

TEST(MutexTest, TryLockForTimeout) {
    Mutex m;
    m.lock();  // Lock in main thread

    std::thread t([&]() {
        // Try to lock with timeout, should fail
        EXPECT_FALSE(m.try_lock_for(std::chrono::milliseconds(10)));
    });
    t.join();

    m.unlock();
}

TEST(MutexTest, TryLockUntilTimeout) {
    Mutex m;
    m.lock();

    std::thread t([&]() {
        auto timeout = std::chrono::system_clock::now() + std::chrono::milliseconds(10);
        EXPECT_FALSE(m.try_lock_until(timeout));
    });
    t.join();

    m.unlock();
}

TEST(MutexTest, ConcurrentAccess) {
    Mutex m;
    std::atomic<int> counter{0};

    auto increment = [&]() {
        for (int i = 0; i < 1000; ++i) {
            m.lock();
            counter++;
            m.unlock();
        }
    };

    std::thread t1(increment);
    std::thread t2(increment);

    t1.join();
    t2.join();

    EXPECT_EQ(counter.load(), 2000);
}

TEST(LockGuardTest, RaiiLockUnlock) {
    Mutex m;
    {
        LockGuard lg(m);
        // Mutex is locked here
        EXPECT_FALSE(m.try_lock());  // Should fail
    }
    // Mutex is unlocked here
    EXPECT_TRUE(m.try_lock());
    m.unlock();
}

TEST(UniqueLockTest, BasicLock) {
    Mutex m;
    UniqueLock ul(m);
    EXPECT_TRUE(ul.owns_lock());
    ul.unlock();
    EXPECT_FALSE(ul.owns_lock());
}

TEST(UniqueLockTest, TryLock) {
    Mutex m;
    UniqueLock ul(m, std::try_to_lock);
    EXPECT_TRUE(ul.owns_lock());
    ul.unlock();
}

TEST(UniqueLockTest, TryLockFor) {
    Mutex m;
    UniqueLock ul(m, std::chrono::milliseconds(10));
    EXPECT_TRUE(ul.owns_lock());
    ul.unlock();
}

TEST(UniqueLockTest, TryLockUntil) {
    Mutex m;
    auto timeout = std::chrono::system_clock::now() + std::chrono::milliseconds(10);
    UniqueLock ul(m, timeout);
    EXPECT_TRUE(ul.owns_lock());
    ul.unlock();
}

TEST(UniqueLockTest, DeferLock) {
    Mutex m;
    UniqueLock ul(m, std::defer_lock);
    EXPECT_FALSE(ul.owns_lock());
    ul.lock();
    EXPECT_TRUE(ul.owns_lock());
    ul.unlock();
}

TEST(UniqueLockTest, AdoptLock) {
    Mutex m;
    m.lock();
    UniqueLock ul(m, std::adopt_lock);
    EXPECT_TRUE(ul.owns_lock());
    ul.unlock();
}

TEST(UniqueLockTest, MoveConstructor) {
    Mutex m;
    UniqueLock ul1(m);
    EXPECT_TRUE(ul1.owns_lock());

    UniqueLock ul2(std::move(ul1));
    EXPECT_TRUE(ul2.owns_lock());
    EXPECT_FALSE(ul1.owns_lock());
}

TEST(UniqueLockTest, MoveAssignment) {
    Mutex m1, m2;
    UniqueLock ul1(m1);
    UniqueLock ul2(m2);

    ul2 = std::move(ul1);
    EXPECT_TRUE(ul2.owns_lock());
    EXPECT_FALSE(ul1.owns_lock());
}

TEST(UniqueLockTest, Release) {
    Mutex m;
    UniqueLock ul(m);
    Mutex* released = ul.release();
    EXPECT_EQ(released, &m);
    EXPECT_FALSE(ul.owns_lock());
    m.unlock();  // Manually unlock since released
}
