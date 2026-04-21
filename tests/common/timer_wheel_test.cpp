#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <thread>

#include "common/timer_wheel.h"

namespace webserver::common
{

TEST(TimerWheelTest, ImmediateTimerExecutesOnAdd)
{
    TimerWheel wheel(8, 10);
    std::atomic<int> called{0};
    wheel.add_timer(0, [&]() { ++called; });
    EXPECT_EQ(called.load(), 1);
}

TEST(TimerWheelTest, CancelPreventsExecution)
{
    TimerWheel wheel(8, 10);
    std::atomic<int> called{0};
    auto node = wheel.add_timer(50, [&]() { ++called; });
    ASSERT_NE(node, nullptr);
    wheel.cancel_timer(node);

    for (int i = 0; i < 20; ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        wheel.tick();
    }
    EXPECT_EQ(called.load(), 0);
}

TEST(TimerWheelTest, DoesNotExecuteBeforeExpireTime)
{
    TimerWheel wheel(8, 10);
    std::atomic<int> called{0};
    const auto start = TimerNode::Clock::now();

    wheel.add_timer(120, [&]() { ++called; });

    for (int i = 0; i < 5; ++i)
    {
        wheel.tick();
    }
    EXPECT_EQ(called.load(), 0);

    for (int i = 0; i < 30 && called.load() == 0; ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        wheel.tick();
    }

    EXPECT_EQ(called.load(), 1);
    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(TimerNode::Clock::now() - start).count();
    EXPECT_GE(elapsed_ms, 110);
}

TEST(TimerWheelTest, ExecutesWithRounds)
{
    TimerWheel wheel(3, 10);
    std::atomic<int> called{0};
    const auto start = TimerNode::Clock::now();

    wheel.add_timer(70, [&]() { ++called; });

    for (int i = 0; i < 40 && called.load() == 0; ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        wheel.tick();
    }

    EXPECT_EQ(called.load(), 1);
    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(TimerNode::Clock::now() - start).count();
    EXPECT_GE(elapsed_ms, 60);
}

TEST(TimerWheelTest, ClearRemovesAllTimers)
{
    TimerWheel wheel(8, 10);
    std::atomic<int> called{0};
    wheel.add_timer(50, [&]() { ++called; });
    wheel.add_timer(80, [&]() { ++called; });
    EXPECT_GE(wheel.size(), 1u);

    wheel.clear();
    EXPECT_EQ(wheel.size(), 0u);

    for (int i = 0; i < 20; ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        wheel.tick();
    }
    EXPECT_EQ(called.load(), 0);
}

} // namespace webserver::common
