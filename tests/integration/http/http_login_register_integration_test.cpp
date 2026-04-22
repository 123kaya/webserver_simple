#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>

#include <mysqlx/xdevapi.h>

#include "http/http_server.h"
#include "net/event_loop.h"
#include "storage/db_pool.h"
#include "storage/mysqlx_connection.h"

namespace
{
std::string envOr(const char *key, const std::string &fallback)
{
    const char *v = std::getenv(key);
    if (v == nullptr || *v == '\0')
    {
        return fallback;
    }
    return std::string(v);
}

std::string readResponse(int fd)
{
    std::string data;
    char buf[4096];
    while (true)
    {
        const ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n <= 0)
        {
            break;
        }
        data.append(buf, buf + n);
        if (data.find("\r\n\r\n") != std::string::npos)
        {
            break;
        }
    }
    return data;
}

std::string findHeader(const std::string &resp, const std::string &key)
{
    const std::string needle = key + ":";
    const auto pos = resp.find(needle);
    if (pos == std::string::npos)
    {
        return {};
    }
    const auto begin = pos + needle.size();
    const auto end = resp.find("\r\n", begin);
    if (end == std::string::npos)
    {
        return {};
    }
    std::string value = resp.substr(begin, end - begin);
    while (!value.empty() && value.front() == ' ')
    {
        value.erase(value.begin());
    }
    return value;
}
} // namespace

TEST(HttpLoginRegisterIntegrationTest, RegisterThenLogin)
{
    const std::string password = envOr("WEBSERVER_DB_PASSWORD", "");
    if (password.empty())
    {
        GTEST_SKIP() << "WEBSERVER_DB_PASSWORD not set";
    }

    const std::string host = envOr("WEBSERVER_DB_HOST", "127.0.0.1");
    const int port = std::atoi(envOr("WEBSERVER_DB_PORT", "33060").c_str());
    const std::string user = envOr("WEBSERVER_DB_USER", "ws_user");
    const std::string db = envOr("WEBSERVER_DB_NAME", "user");

    mysqlx::Session session(mysqlx::SessionSettings(host, port, user, password));
    session.sql("CREATE DATABASE IF NOT EXISTS " + db).execute();
    session.sql("USE " + db).execute();
    session.sql("CREATE TABLE IF NOT EXISTS user (username VARCHAR(64) PRIMARY KEY, passwd VARCHAR(64))").execute();

    webserver::config::DatabaseConfig cfg;
    cfg.enabled = true;
    cfg.host = host;
    cfg.port = static_cast<uint16_t>(port);
    cfg.username = user;
    cfg.password = password;
    cfg.database = db;
    cfg.pool_size = 2;

    webserver::net::EventLoop loop;
    webserver::http::HttpServer server(&loop, "127.0.0.1", 19094, "/home/djw/webserver/TCP/root");
    auto factory = std::make_shared<webserver::storage::MySqlxConnectionFactory>();
    auto pool = std::make_shared<webserver::storage::DbPool>(cfg, factory);
    server.setDbPool(pool);
    server.start();

    std::string uname = "u" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::string pwd = "p12345";

    std::thread client_thread(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            int fd = ::socket(AF_INET, SOCK_STREAM, 0);
            ASSERT_GE(fd, 0);
            sockaddr_in addr {};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(19094);
            ASSERT_EQ(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr), 1);
            ASSERT_EQ(::connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), 0);

            const std::string body = "user=" + uname + "&password=" + pwd;
            std::string req = "POST /3CGISQL.cgi HTTP/1.1\r\nHost: x\r\nContent-Length: " +
                              std::to_string(body.size()) + "\r\nConnection: keep-alive\r\n\r\n" + body;
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));
            std::string resp = readResponse(fd);
            EXPECT_NE(resp.find("HTTP/1.1 200 OK"), std::string::npos);
            EXPECT_NE(resp.find("Sign in"), std::string::npos);

            req = "POST /2CGISQL.cgi HTTP/1.1\r\nHost: x\r\nContent-Length: " +
                  std::to_string(body.size()) + "\r\nConnection: keep-alive\r\n\r\n" + body;
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));
            resp = readResponse(fd);
            EXPECT_NE(resp.find("HTTP/1.1 200 OK"), std::string::npos);
            const std::string set_cookie = findHeader(resp, "Set-Cookie");
            EXPECT_NE(set_cookie.find("ws_session="), std::string::npos);

            const auto semicolon = set_cookie.find(';');
            const std::string cookie_kv = semicolon == std::string::npos ? set_cookie : set_cookie.substr(0, semicolon);

            const std::string dl_req = "GET /download?name=example_readme.txt HTTP/1.1\r\nHost: x\r\nCookie: " + cookie_kv +
                                       "\r\nConnection: keep-alive\r\n\r\n";
            ASSERT_EQ(::send(fd, dl_req.data(), dl_req.size(), 0), static_cast<ssize_t>(dl_req.size()));
            resp = readResponse(fd);
            EXPECT_NE(resp.find("HTTP/1.1 200 OK"), std::string::npos);
            EXPECT_NE(findHeader(resp, "Content-Disposition").find("example_readme.txt"), std::string::npos);

            const std::string upload_name = "upload_it_" + uname + ".txt";
            const std::string upload_body = "filename=" + upload_name + "&content=hello_upload";
            const std::string up_req = "POST /upload-text HTTP/1.1\r\nHost: x\r\nCookie: " + cookie_kv +
                                       "\r\nContent-Length: " + std::to_string(upload_body.size()) +
                                       "\r\nConnection: keep-alive\r\n\r\n" + upload_body;
            ASSERT_EQ(::send(fd, up_req.data(), up_req.size(), 0), static_cast<ssize_t>(up_req.size()));
            resp = readResponse(fd);
            EXPECT_NE(resp.find("HTTP/1.1 200 OK"), std::string::npos);
            const auto uploaded = std::filesystem::path("/home/djw/webserver/TCP/root/uploads") / upload_name;
            EXPECT_TRUE(std::filesystem::exists(uploaded));

            const std::string list_req = "GET /uploads-list HTTP/1.1\r\nHost: x\r\nCookie: " + cookie_kv +
                                         "\r\nConnection: close\r\n\r\n";
            ASSERT_EQ(::send(fd, list_req.data(), list_req.size(), 0), static_cast<ssize_t>(list_req.size()));
            resp = readResponse(fd);
            EXPECT_NE(resp.find("HTTP/1.1 200 OK"), std::string::npos);
            EXPECT_NE(resp.find(upload_name), std::string::npos);

            std::filesystem::remove(uploaded);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
}
