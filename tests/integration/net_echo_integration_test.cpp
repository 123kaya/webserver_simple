#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>

#include "net/acceptor.h"
#include "net/event_loop.h"
#include "net/tcp_connection.h"

namespace webserver::net
{

TEST(NetEchoIntegrationTest, EchoRoundTrip)
{
    constexpr uint16_t kTestPort = 19087;
    EventLoop loop;
    Acceptor acceptor(&loop, "127.0.0.1", kTestPort, false);

    std::unordered_map<std::string, std::shared_ptr<TcpConnection>> connections;
    std::atomic<int> conn_id{0};

    acceptor.setNewConnectionCallback(
        [&](const int sockfd, const sockaddr_in &peeraddr)
        {
            std::string name = "conn-" + std::to_string(++conn_id);
            auto conn = std::make_shared<TcpConnection>(&loop, name, sockfd, peeraddr);
            conn->setMessageCallback(
                [](const std::shared_ptr<TcpConnection> &tcp_conn, Buffer *buffer)
                {
                    tcp_conn->send(buffer->retrieveAllAsString());
                });
            conn->setCloseCallback(
                [&](const std::shared_ptr<TcpConnection> &tcp_conn)
                {
                    connections.erase(tcp_conn->name());
                    tcp_conn->connectDestroyed();
                });
            connections[name] = conn;
            conn->connectEstablished();
        });

    std::atomic<bool> ok{false};
    std::thread client_thread(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            int client_fd = ::socket(AF_INET, SOCK_STREAM, 0);
            if (client_fd < 0)
            {
                loop.quit();
                return;
            }

            sockaddr_in addr {};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(kTestPort);
            if (::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) != 1 ||
                ::connect(client_fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0)
            {
                ::close(client_fd);
                loop.quit();
                return;
            }

            const std::string msg = "echo-integration";
            if (::send(client_fd, msg.data(), msg.size(), 0) != static_cast<ssize_t>(msg.size()))
            {
                ::close(client_fd);
                loop.quit();
                return;
            }

            char buf[128] = {0};
            const ssize_t n = ::recv(client_fd, buf, sizeof(buf), 0);
            if (n > 0 && std::string(buf, static_cast<size_t>(n)) == msg)
            {
                ok.store(true, std::memory_order_release);
            }

            ::close(client_fd);
            loop.quit();
        });

    acceptor.listen();
    loop.loop();
    client_thread.join();
    EXPECT_TRUE(ok.load(std::memory_order_acquire));
}

} // namespace webserver::net
