#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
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
                  std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
            ASSERT_EQ(::send(fd, req.data(), req.size(), 0), static_cast<ssize_t>(req.size()));
            resp = readResponse(fd);
            EXPECT_NE(resp.find("HTTP/1.1 200 OK"), std::string::npos);
            EXPECT_NE(resp.find("WebServer"), std::string::npos);

            ::close(fd);
            loop.quit();
        });

    loop.loop();
    client_thread.join();
}
