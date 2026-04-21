#include <signal.h>

#include <cstdlib>
#include <iostream>

#include "config/config.h"
#include "http/http_server.h"
#include "monitor/logger.h"
#include "net/event_loop.h"
#include "storage/db_pool.h"
#include "storage/mysqlx_connection.h"

namespace
{
std::string getConfigPath(int argc, char **argv)
{
    for (int i = 1; i + 1 < argc; ++i)
    {
        if (std::string(argv[i]) == "--config")
        {
            return argv[i + 1];
        }
    }
    return "./config/dev.json";
}

uint16_t getPortOverride(int argc, char **argv, uint16_t default_port)
{
    for (int i = 1; i < argc; ++i)
    {
        if (std::string(argv[i]) == "--port" && i + 1 < argc)
        {
            const int parsed = std::atoi(argv[i + 1]);
            if (parsed > 0 && parsed <= 65535)
            {
                return static_cast<uint16_t>(parsed);
            }
        }
    }
    return default_port;
}
} // namespace

int main(int argc, char **argv)
{
    ::signal(SIGPIPE, SIG_IGN);

    const auto cfg_path = getConfigPath(argc, argv);
    const auto cfg = webserver::config::Config::loadFromFile(cfg_path);
    const uint16_t port = getPortOverride(argc, argv, cfg.server().port);

    webserver::monitor::Logger::init(cfg.log());
    webserver::monitor::Logger::info("webserver booting, config=" + cfg_path);

    webserver::net::EventLoop loop;
    webserver::http::HttpServer server(&loop, cfg.server().ip, port, cfg.server().doc_root);
    if (cfg.database().enabled)
    {
        try
        {
            auto factory = std::make_shared<webserver::storage::MySqlxConnectionFactory>();
            auto pool = std::make_shared<webserver::storage::DbPool>(cfg.database(), factory);
            server.setDbPool(std::move(pool));
            webserver::monitor::Logger::info("database pool initialized");
        }
        catch (const std::exception &ex)
        {
            std::cerr << "DB init failed: " << ex.what() << '\n';
            webserver::monitor::Logger::error(std::string("DB init failed: ") + ex.what());
        }
    }
    server.start();
    webserver::monitor::Logger::info("webserver started at " + cfg.server().ip + ":" + std::to_string(port));
    std::cout << "HTTP server listening on 0.0.0.0:" << port << '\n';
    loop.loop();
    return 0;
}
