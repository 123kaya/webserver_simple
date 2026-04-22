#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <thread>

#include "net/event_loop.h"

namespace webserver::net
{

TEST(EventLoopTest, ThreadAffinityCheck)
{
    EventLoop loop;
    EXPECT_TRUE(loop.isInLoopThread());

    std::atomic<bool> in_owner_thread{true};
    std::thread t(
        [&]()
        {
            in_owner_thread.store(loop.isInLoopThread(), std::memory_order_release);
        });
    t.join();

    EXPECT_FALSE(in_owner_thread.load(std::memory_order_acquire));
}

TEST(EventLoopTest, QueueInLoopFromWorkerThread)
{
    EventLoop loop;
    std::atomic<bool> executed{false};

    std::thread worker(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            loop.queueInLoop(
                [&]()
                {
                    executed.store(true, std::memory_order_release);
                    loop.quit();
                });
        });

    loop.loop();
    worker.join();
    EXPECT_TRUE(executed.load(std::memory_order_acquire));
}

TEST(EventLoopTest, QuitFromOtherThreadWakesUpFast)
{
    EventLoop loop;
    const auto start = std::chrono::steady_clock::now();

    std::thread worker(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            loop.quit();
        });

    loop.loop();
    worker.join();

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    EXPECT_LT(elapsed, 300);
}

} // namespace webserver::net
