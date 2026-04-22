#include <signal.h>

#include <chrono>
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <thread>

#include "config/config.h"
#include "common/thread_pool.h"
#include "http/http_server.h"
#include "monitor/logger.h"
#include "net/event_loop.h"
#include "storage/db_pool.h"
#if WEBSERVER_WITH_MYSQLX
#include "storage/mysqlx_connection.h"
#endif

namespace
{
volatile sig_atomic_t g_stop_requested = 0;

void onTerminateSignal(int)
{
    g_stop_requested = 1;
}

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
    ::signal(SIGINT, onTerminateSignal);
    ::signal(SIGTERM, onTerminateSignal);

    const auto cfg_path = getConfigPath(argc, argv);
    const auto cfg = webserver::config::Config::loadFromFile(cfg_path);
    const uint16_t port = getPortOverride(argc, argv, cfg.server().port);

    webserver::monitor::Logger::init(cfg.log());
    webserver::monitor::Logger::info("webserver booting, config=" + cfg_path);

    webserver::net::EventLoop loop;
    const bool conn_et = (cfg.server().conn_mode == "ET");
    webserver::http::HttpServer server(&loop, cfg.server().ip, port, cfg.server().doc_root, conn_et,
                                       cfg.metrics().enabled, cfg.metrics().path);
    std::shared_ptr<webserver::common::ThreadPool> worker_pool;
    if (cfg.workerPool().enabled)
    {
        worker_pool =
            std::make_shared<webserver::common::ThreadPool>(cfg.workerPool().size, cfg.workerPool().queue_limit);
        server.setThreadPool(worker_pool);
    }
    if (cfg.database().enabled)
    {
#if WEBSERVER_WITH_MYSQLX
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
#else
        webserver::monitor::Logger::warn("database.enabled=true but mysqlx backend is not built; run with DB disabled or install mysql-connector-cpp");
#endif
    }
    server.start();
    webserver::monitor::Logger::info("webserver started at " + cfg.server().ip + ":" + std::to_string(port));
    std::cout << "HTTP server listening on 0.0.0.0:" << port << '\n';

    std::atomic<bool> monitor_running{true};
    std::thread signal_monitor(
        [&]()
        {
            while (monitor_running.load(std::memory_order_acquire))
            {
                if (g_stop_requested != 0)
                {
                    loop.queueInLoop([&]() { server.stop(); });
                    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
                    loop.quit();
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        });

    loop.loop();
    monitor_running.store(false, std::memory_order_release);
    if (signal_monitor.joinable())
    {
        signal_monitor.join();
    }
    worker_pool.reset();
    webserver::monitor::Logger::shutdown();
    return 0;
}
