#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "common/thread_pool.h"
#include "http/http_server.h"
#include "net/event_loop.h"

namespace
{
void setSocketTimeout(int fd, int sec)
{
    timeval tv {};
    tv.tv_sec = sec;
    tv.tv_usec = 0;
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

std::string recvExactResponse(int fd)
{
    std::string data;
    char buf[4096];

    auto read_more = [&]() -> bool
    {
        const ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n <= 0)
        {
            return false;
        }
        data.append(buf, buf + n);
        return true;
    };

    while (data.find("\r\n\r\n") == std::string::npos)
    {
        if (!read_more())
        {
            return {};
        }
    }

    const size_t header_end = data.find("\r\n\r\n") + 4;
    size_t content_length = 0;
    {
        const std::string headers = data.substr(0, header_end);
        const std::string needle = "Content-Length:";
        const auto pos = headers.find(needle);
        if (pos != std::string::npos)
        {
            const auto line_end = headers.find("\r\n", pos);
            const std::string v = headers.substr(pos + needle.size(), line_end - (pos + needle.size()));
            content_length = static_cast<size_t>(std::strtoul(v.c_str(), nullptr, 10));
        }
    }

    while (data.size() - header_end < content_length)
    {
        if (!read_more())
        {
            return {};
        }
    }
    return data;
}
} // namespace

namespace webserver::http
{

TEST(HttpServerThreadPoolIntegrationTest, KeepAliveResponsesRemainOrdered)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_http_pool_root";
    std::filesystem::create_directories(dir);
    {
        std::ofstream ofs(dir / "simple_index.html");
        ofs << "index";
    }

    constexpr uint16_t port = 19097;
    webserver::net::EventLoop loop;
    HttpServer server(&loop, "127.0.0.1", port, dir.string(), true, false, "/metrics");
    server.setThreadPool(std::make_shared<webserver::common::ThreadPool>(4, 128));
    server.start();

    std::thread client_thread(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            int fd = ::socket(AF_INET, SOCK_STREAM, 0);
            ASSERT_GE(fd, 0);
            setSocketTimeout(fd, 3);

            sockaddr_in addr {};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);
            ASSERT_EQ(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr), 1);
            ASSERT_EQ(::connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), 0);

            const std::string req1 = "POST /echo HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\nConnection: keep-alive\r\n\r\none";
            const std::string req2 = "POST /echo HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\nConnection: close\r\n\r\ntwo";
            ASSERT_EQ(::send(fd, req1.data(), req1.size(), 0), static_cast<ssize_t>(req1.size()));
            const std::string resp1 = recvExactResponse(fd);
            ASSERT_EQ(::send(fd, req2.data(), req2.size(), 0), static_cast<ssize_t>(req2.size()));
            const std::string resp2 = recvExactResponse(fd);
            ASSERT_FALSE(resp1.empty());
            ASSERT_FALSE(resp2.empty());
            EXPECT_NE(resp1.find("\r\n\r\none"), std::string::npos);
            EXPECT_NE(resp2.find("\r\n\r\ntwo"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
    std::filesystem::remove_all(dir);
}

} // namespace webserver::http
