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

namespace
{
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

TEST(HttpServerIntegrationTest, ServeStaticFile)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_http_root";
    std::filesystem::create_directories(dir);
    const auto file = dir / "simple_index.html";
    {
        std::ofstream ofs(file, std::ios::binary);
        ofs << "hello-static";
    }

    constexpr uint16_t port = 19089;
    webserver::net::EventLoop loop;
    HttpServer server(&loop, "127.0.0.1", port, dir.string());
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

            const std::string req = "GET /simple_index.html HTTP/1.1\r\nHost: x\r\n\r\n";
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));
            const std::string resp = recvExactResponse(fd);
            EXPECT_NE(resp.find("HTTP/1.1 200 OK\r\n"), std::string::npos);
            EXPECT_NE(resp.find("\r\n\r\nhello-static"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
    std::filesystem::remove_all(dir);
}

TEST(HttpServerIntegrationTest, PostEcho)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_http_root2";
    std::filesystem::create_directories(dir);

    constexpr uint16_t port = 19090;
    webserver::net::EventLoop loop;
    HttpServer server(&loop, "127.0.0.1", port, dir.string());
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

            const std::string body = "abc";
            const std::string req = "POST /echo HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\n\r\n" + body;
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));
            const std::string resp = recvExactResponse(fd);
            EXPECT_NE(resp.find("HTTP/1.1 200 OK\r\n"), std::string::npos);
            EXPECT_NE(resp.find("\r\n\r\nabc"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
    std::filesystem::remove_all(dir);
}

TEST(HttpServerIntegrationTest, KeepAliveTwoRequestsSameConnection)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_http_root3";
    std::filesystem::create_directories(dir);
    const auto file = dir / "simple_index.html";
    {
        std::ofstream ofs(file, std::ios::binary);
        ofs << "keepalive";
    }

    constexpr uint16_t port = 19091;
    webserver::net::EventLoop loop;
    HttpServer server(&loop, "127.0.0.1", port, dir.string());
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

            const std::string req1 = "GET /simple_index.html HTTP/1.1\r\nHost: x\r\nConnection: keep-alive\r\n\r\n";
            ASSERT_EQ(::send(fd, req1.data(), req1.size(), 0), static_cast<ssize_t>(req1.size()));
            const std::string resp1 = recvExactResponse(fd);
            EXPECT_NE(resp1.find("\r\n\r\nkeepalive"), std::string::npos);

            const std::string req2 = "POST /echo HTTP/1.1\r\nHost: x\r\nContent-Length: 4\r\nConnection: close\r\n\r\ntest";
            ASSERT_EQ(::send(fd, req2.data(), req2.size(), 0), static_cast<ssize_t>(req2.size()));
            const std::string resp2 = recvExactResponse(fd);
            EXPECT_NE(resp2.find("\r\n\r\ntest"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
    std::filesystem::remove_all(dir);
}

TEST(HttpServerIntegrationTest, BusyConnectionFileSendDoesNotBlockEventLoop)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_http_root_busy";
    std::filesystem::create_directories(dir);
    const auto file = dir / "simple_index.html";
    {
        std::ofstream ofs(file, std::ios::binary);
        std::string chunk(1024 * 1024, 'x');
        for (int i = 0; i < 64; ++i)
        {
            ofs.write(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        }
    }

    constexpr uint16_t port = 19092;
    webserver::net::EventLoop loop;
    HttpServer server(&loop, "127.0.0.1", port, dir.string());
    server.start();

    std::thread slow_client(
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

            std::string body(2 * 1024 * 1024, 'a');
            std::string req1 = "POST /echo HTTP/1.1\r\nHost: x\r\nConnection: keep-alive\r\nContent-Length: " +
                               std::to_string(body.size()) + "\r\n\r\n" + body;
            ASSERT_EQ(::send(fd, req1.data(), req1.size(), 0), static_cast<ssize_t>(req1.size()));

            std::this_thread::sleep_for(std::chrono::milliseconds(100));

            const std::string req2 = "GET /simple_index.html HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n";
            ASSERT_EQ(::send(fd, req2.data(), req2.size(), 0), static_cast<ssize_t>(req2.size()));

            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            ::close(fd);
        });

    std::thread fast_client(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            int fd = ::socket(AF_INET, SOCK_STREAM, 0);
            ASSERT_GE(fd, 0);

            timeval tv {};
            tv.tv_sec = 1;
            tv.tv_usec = 0;
            ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
            ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

            sockaddr_in addr {};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(port);
            ASSERT_EQ(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr), 1);
            ASSERT_EQ(::connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), 0);

            const std::string req = "POST /echo HTTP/1.1\r\nHost: x\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));
            const std::string resp = recvExactResponse(fd);
            ASSERT_FALSE(resp.empty());
            EXPECT_NE(resp.find("\r\n\r\nok"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    slow_client.join();
    fast_client.join();
    std::filesystem::remove_all(dir);
}

TEST(HttpServerIntegrationTest, ProtectedPathsRequireLogin)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_http_root_auth";
    std::filesystem::create_directories(dir);
    {
        std::ofstream ofs(dir / "simple_index.html", std::ios::binary);
        ofs << "public-entry";
    }
    {
        std::ofstream ofs(dir / "welcome.html", std::ios::binary);
        ofs << "private-welcome";
    }

    constexpr uint16_t port = 19095;
    webserver::net::EventLoop loop;
    HttpServer server(&loop, "127.0.0.1", port, dir.string());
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

            const std::string req = "GET /welcome.html HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n";
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));
            const std::string resp = recvExactResponse(fd);
            EXPECT_NE(resp.find("HTTP/1.1 200 OK\r\n"), std::string::npos);
            EXPECT_NE(resp.find("\r\n\r\npublic-entry"), std::string::npos);
            EXPECT_EQ(resp.find("private-welcome"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
    std::filesystem::remove_all(dir);
}

} // namespace webserver::http
