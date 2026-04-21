#include "monitor/logger.h"

#include <atomic>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <ostream>

#if __has_include(<spdlog/spdlog.h>)
#include <spdlog/spdlog.h>
#include <spdlog/sinks/basic_file_sink.h>
#define WEBSERVER_HAVE_SPDLOG 1
#else
#define WEBSERVER_HAVE_SPDLOG 0
#endif

namespace webserver::monitor
{

namespace
{
std::mutex g_mu;
std::atomic<bool> g_inited{false};

#if WEBSERVER_HAVE_SPDLOG
std::shared_ptr<spdlog::logger> g_logger;

spdlog::level::level_enum parseLevel(const std::string &level)
{
    const std::string l = level;
    if (l == "trace")
        return spdlog::level::trace;
    if (l == "debug")
        return spdlog::level::debug;
    if (l == "info")
        return spdlog::level::info;
    if (l == "warn" || l == "warning")
        return spdlog::level::warn;
    if (l == "error")
        return spdlog::level::err;
    return spdlog::level::info;
}
#endif

void writeFallback(const char *level, const std::string &msg)
{
    static std::mutex out_mu;
    std::lock_guard<std::mutex> lock(out_mu);
    std::cerr << "[" << level << "] " << msg << "\n";
}
} // namespace

void Logger::init(const webserver::config::LogConfig &cfg)
{
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_inited.load(std::memory_order_acquire))
    {
        return;
    }

#if WEBSERVER_HAVE_SPDLOG
    const std::filesystem::path p(cfg.file_path);
    if (p.has_parent_path())
    {
        std::filesystem::create_directories(p.parent_path());
    }
    g_logger = spdlog::basic_logger_mt("webserver", cfg.file_path);
    g_logger->set_level(parseLevel(cfg.level));
    g_logger->flush_on(spdlog::level::info);
    spdlog::set_default_logger(g_logger);
#else
    (void)cfg;
#endif
    g_inited.store(true, std::memory_order_release);
}

void Logger::shutdown()
{
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_inited.load(std::memory_order_acquire))
    {
        return;
    }
#if WEBSERVER_HAVE_SPDLOG
    spdlog::shutdown();
    g_logger.reset();
#endif
    g_inited.store(false, std::memory_order_release);
}

void Logger::info(const std::string &msg)
{
#if WEBSERVER_HAVE_SPDLOG
    spdlog::info(msg);
#else
    writeFallback("INFO", msg);
#endif
}

void Logger::warn(const std::string &msg)
{
#if WEBSERVER_HAVE_SPDLOG
    spdlog::warn(msg);
#else
    writeFallback("WARN", msg);
#endif
}

void Logger::error(const std::string &msg)
{
#if WEBSERVER_HAVE_SPDLOG
    spdlog::error(msg);
#else
    writeFallback("ERROR", msg);
#endif
}

void Logger::debug(const std::string &msg)
{
#if WEBSERVER_HAVE_SPDLOG
    spdlog::debug(msg);
#else
    writeFallback("DEBUG", msg);
#endif
}

} // namespace webserver::monitor
