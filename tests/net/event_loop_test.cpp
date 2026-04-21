#include <gtest/gtest.h>

#include <atomic>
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

} // namespace webserver::net
