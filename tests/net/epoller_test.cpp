#include <gtest/gtest.h>

#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include "net/epoller.h"

namespace webserver::net
{

TEST(EpollerTest, WaitReadableEvent)
{
    Epoller epoller(16);
    const int efd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    ASSERT_GE(efd, 0);

    ASSERT_TRUE(epoller.addFd(efd, EPOLLIN));

    uint64_t v = 1;
    ASSERT_EQ(::write(efd, &v, sizeof(v)), static_cast<ssize_t>(sizeof(v)));

    const int n = epoller.wait(100);
    ASSERT_GT(n, 0);
    EXPECT_EQ(epoller.events()[0].data.fd, efd);
    EXPECT_TRUE(epoller.events()[0].events & EPOLLIN);

    ASSERT_TRUE(epoller.delFd(efd));
    ::close(efd);
}

} // namespace webserver::net
