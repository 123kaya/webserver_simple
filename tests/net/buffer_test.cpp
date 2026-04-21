#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

#include "net/buffer.h"

namespace webserver::net
{

TEST(BufferTest, AppendAndRetrieve)
{
    Buffer buffer;
    buffer.append("hello");
    EXPECT_EQ(buffer.readableBytes(), 5u);
    EXPECT_EQ(buffer.retrieveAllAsString(), "hello");
    EXPECT_EQ(buffer.readableBytes(), 0u);
}

TEST(BufferTest, ReadWriteFd)
{
    int fds[2] = {-1, -1};
    ASSERT_EQ(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds), 0);

    Buffer read_buffer;
    Buffer write_buffer;
    write_buffer.append("echo-buffer-test");

    int saved_errno = 0;
    const auto nwrite = write_buffer.writeFd(fds[0], &saved_errno);
    ASSERT_GT(nwrite, 0);

    const auto nread = read_buffer.readFd(fds[1], &saved_errno);
    ASSERT_GT(nread, 0);
    EXPECT_EQ(read_buffer.retrieveAllAsString(), "echo-buffer-test");

    ::close(fds[0]);
    ::close(fds[1]);
}

} // namespace webserver::net
