#include <gtest/gtest.h>

#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>

#include "net/event_loop.h"
#include "net/tcp_connection.h"

namespace webserver::net
{

TEST(TcpConnectionTest, SendDoesNotThrowOnEpipe)
{
    ::signal(SIGPIPE, SIG_IGN);

    int fds[2] = {-1, -1};
    ASSERT_EQ(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds), 0);

    webserver::net::EventLoop loop;
    sockaddr_in dummy {};
    auto conn = std::make_shared<webserver::net::TcpConnection>(&loop, "c1", fds[0], dummy, true);
    conn->connectEstablished();

    ::close(fds[1]);
    EXPECT_NO_THROW(conn->send("hello"));
}

} // namespace webserver::net

