#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

#include "http/http_server.h"
#include "monitor/metrics.h"
#include "net/event_loop.h"

namespace webserver::monitor
{

TEST(MetricsEndpointIntegrationTest, MetricsEndpointReturnsText)
{
    webserver::monitor::Metrics::instance().incCounter("test_counter_total", 1);

    const auto dir = std::filesystem::temp_directory_path() / "ws_metrics_root";
    std::filesystem::create_directories(dir);

    constexpr uint16_t port = 19093;
    webserver::net::EventLoop loop;
    webserver::http::HttpServer server(&loop, "127.0.0.1", port, dir.string());
    server.start();

    std::thread client_thread(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            int fd = ::socket(AF_INET, SOCK_STREAM, 0);
            ASSERT_GE(fd, 0);

            sockaddr_in addr {};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);
            ASSERT_EQ(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr), 1);
            ASSERT_EQ(::connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), 0);

            const std::string req = "GET /metrics HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n";
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));

            char buf[4096] = {0};
            const ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
            ASSERT_GT(n, 0);
            const std::string resp(buf, static_cast<size_t>(n));
            EXPECT_NE(resp.find("HTTP/1.1 200 OK\r\n"), std::string::npos);
            EXPECT_NE(resp.find("test_counter_total 1\n"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
    std::filesystem::remove_all(dir);
}

TEST(MetricsEndpointIntegrationTest, CustomPathEnabledAndCanBeDisabled)
{
    webserver::monitor::Metrics::instance().incCounter("test_counter_total_2", 2);

    const auto dir = std::filesystem::temp_directory_path() / "ws_metrics_root2";
    std::filesystem::create_directories(dir);

    constexpr uint16_t port = 19096;
    webserver::net::EventLoop loop;
    webserver::http::HttpServer server(&loop, "127.0.0.1", port, dir.string(), true, false, "/m");
    server.start();

    std::thread client_thread(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            int fd = ::socket(AF_INET, SOCK_STREAM, 0);
            ASSERT_GE(fd, 0);

            sockaddr_in addr {};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);
            ASSERT_EQ(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr), 1);
            ASSERT_EQ(::connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), 0);

            const std::string req = "GET /m HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n";
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));

            char buf[4096] = {0};
            const ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
            ASSERT_GT(n, 0);
            const std::string resp(buf, static_cast<size_t>(n));
            EXPECT_NE(resp.find("HTTP/1.1 404 Not Found\r\n"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
    std::filesystem::remove_all(dir);
}

} // namespace webserver::monitor
