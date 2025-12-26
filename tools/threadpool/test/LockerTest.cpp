#include "../Locker.h"
#include <gtest/gtest.h>
#include <thread>

// 测试 Mutex 的基本功能
TEST(MutexTest, BasicFunctionality) {
    Mutex mutex;
    
    // 测试加锁和解锁
    EXPECT_NO_THROW(mutex.lock());
    EXPECT_NO_THROW(mutex.unlock());
    
    // 测试 try_lock
    EXPECT_TRUE(mutex.try_lock());
    EXPECT_FALSE(mutex.try_lock()); // 已经加锁，应返回 false
    mutex.unlock();
}

// 测试 UniqueLock 的基本功能
TEST(UniqueLockTest, BasicFunctionality) {
    Mutex mutex;
    
    // 测试默认构造（立即加锁）
    {
        UniqueLock lock(mutex);
        EXPECT_TRUE(lock.owns_lock());
    }
    
    // 测试延迟加锁
    {
        UniqueLock lock(mutex, true); // defer_lock=true
        EXPECT_FALSE(lock.owns_lock());
        lock.lock();
        EXPECT_TRUE(lock.owns_lock());
    }
}

// 测试 UniqueLock 的移动语义
TEST(UniqueLockTest, MoveSemantics) {
    Mutex mutex;
    
    // 移动构造
    UniqueLock lock1(mutex);
    UniqueLock lock2(std::move(lock1));
    EXPECT_FALSE(lock1.owns_lock());
    EXPECT_TRUE(lock2.owns_lock());
    
    // 移动赋值
    UniqueLock lock3(mutex, true);
    lock3 = std::move(lock2);
    EXPECT_FALSE(lock2.owns_lock());
    EXPECT_TRUE(lock3.owns_lock());
}

// 测试 UniqueLock 的释放所有权
TEST(UniqueLockTest, ReleaseOwnership) {
    Mutex mutex;
    UniqueLock lock(mutex);
    
    Mutex* released_mutex = lock.release();
    EXPECT_FALSE(lock.owns_lock());
    EXPECT_EQ(released_mutex, &mutex);
    
    // 手动解锁
    released_mutex->unlock();
}

// 测试多线程环境下的锁行为
TEST(MutexTest, ThreadSafety) {
    Mutex mutex;
    std::atomic<int> counter{0};
    
    auto worker = [&mutex, &counter]() {
        for (int i = 0; i < 1000; ++i) {
            UniqueLock lock(mutex);
            ++counter;
        }
    };
    
    std::thread t1(worker);
    std::thread t2(worker);
    
    t1.join();
    t2.join();
    
    EXPECT_EQ(counter, 2000);
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}