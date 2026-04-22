#include <gtest/gtest.h>

#include <atomic>

#include "net/channel.h"

namespace webserver::net
{

TEST(ChannelTest, DispatchCallbacksByEventType)
{
    Channel channel(nullptr, 42);
    std::atomic<int> read_count{0};
    std::atomic<int> write_count{0};
    std::atomic<int> error_count{0};
    std::atomic<int> close_count{0};

    channel.setReadCallback([&]() { ++read_count; });
    channel.setWriteCallback([&]() { ++write_count; });
    channel.setErrorCallback([&]() { ++error_count; });
    channel.setCloseCallback([&]() { ++close_count; });

    channel.setRevents(EPOLLIN);
    channel.handleEvent();
    EXPECT_EQ(read_count.load(), 1);

    channel.setRevents(EPOLLOUT);
    channel.handleEvent();
    EXPECT_EQ(write_count.load(), 1);

    channel.setRevents(EPOLLERR);
    channel.handleEvent();
    EXPECT_EQ(error_count.load(), 1);

    channel.setRevents(EPOLLHUP);
    channel.handleEvent();
    EXPECT_EQ(close_count.load(), 1);
}

TEST(ChannelTest, EventMaskContainsOneShotWhenEnabled)
{
    Channel channel(nullptr, 43);
    channel.setOneShot(true);
    channel.enableReading();
    EXPECT_NE((channel.events() & EPOLLONESHOT), 0u);
}

} // namespace webserver::net
