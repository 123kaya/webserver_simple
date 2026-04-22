#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "http/http_server.h"
#include "net/event_loop.h"

namespace webserver::net
{

TEST(TriggerModeIntegrationTest, ListenLTConnETServesStaticFile)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_trigger_mode_root";
    std::filesystem::create_directories(dir);
    {
        std::ofstream ofs(dir / "simple_index.html");
        ofs << "ok";
    }

    constexpr uint16_t port = 19095;
    EventLoop loop;
    webserver::http::HttpServer server(&loop, "127.0.0.1", port, dir.string(), true, false, "/metrics");
    server.start();

    std::thread client_thread(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
            ASSERT_GE(fd, 0);

            sockaddr_in addr {};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);
            ASSERT_EQ(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr), 1);
            ASSERT_EQ(::connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), 0);

            const std::string req = "GET /simple_index.html HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n";
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));

            char buf[2048] = {0};
            const ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
            ASSERT_GT(n, 0);
            const std::string resp(buf, static_cast<size_t>(n));
            EXPECT_NE(resp.find("HTTP/1.1 200 OK\r\n"), std::string::npos);
            EXPECT_NE(resp.find("ok"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
    std::filesystem::remove_all(dir);
}

} // namespace webserver::net
