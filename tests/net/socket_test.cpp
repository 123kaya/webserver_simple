#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <thread>

#include "net/socket.h"

namespace webserver::net
{

TEST(SocketTest, CreateNonblockingFd)
{
    Socket socket;
    EXPECT_GE(socket.fd(), 0);
}

TEST(SocketTest, BindListenAccept)
{
    constexpr uint16_t kPort = 19088;
    Socket listen_socket;
    listen_socket.setReuseAddr(true);
    listen_socket.bindAddress("127.0.0.1", kPort);
    listen_socket.listen();

    int client_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    ASSERT_GE(client_fd, 0);

    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(kPort);
    ASSERT_EQ(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr), 1);
    ASSERT_EQ(::connect(client_fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), 0);

    sockaddr_in peer {};
    int connfd = -1;
    for (int i = 0; i < 10 && connfd < 0; ++i)
    {
        connfd = listen_socket.accept(&peer);
        if (connfd < 0)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    ASSERT_GE(connfd, 0);

    ::close(connfd);
    ::close(client_fd);
}

} // namespace webserver::net
