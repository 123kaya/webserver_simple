#include "monitor/logger.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <ostream>
#include <sstream>

#if __has_include(<spdlog/spdlog.h>)
#include <spdlog/async.h>
#include <spdlog/async_logger.h>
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
std::atomic<bool> g_enabled{true};
constexpr uintmax_t kMaxLogFileBytes = 5ULL * 1024ULL * 1024ULL;
std::string g_base_file_path;
std::string g_current_file_path;
std::string g_level{"info"};
uintmax_t g_estimated_file_bytes = 0;

#if WEBSERVER_HAVE_SPDLOG
std::shared_ptr<spdlog::logger> g_logger;
constexpr size_t kAsyncQueueSize = 8192;
constexpr size_t kAsyncWorkerCount = 1;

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

std::string timestampNow()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm {};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y%m%d_%H%M%S");
    return oss.str();
}

std::string makeRotatedPath(const std::string &base_path)
{
    const std::filesystem::path p(base_path);
    const std::filesystem::path dir = p.parent_path();
    const std::string stem = p.stem().string();
    const std::string ext = p.extension().string();
    const std::string name = stem + "_" + timestampNow() + ext;
    return (dir / name).string();
}

void initLoggerUnlocked(const std::string &path)
{
    const std::filesystem::path p(path);
    if (p.has_parent_path())
    {
        std::filesystem::create_directories(p.parent_path());
    }
    if (!spdlog::thread_pool())
    {
        spdlog::init_thread_pool(kAsyncQueueSize, kAsyncWorkerCount);
    }
    if (auto existing = spdlog::get("webserver"))
    {
        existing->flush();
        spdlog::drop("webserver");
    }
    auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path, false);
    auto async_logger = std::make_shared<spdlog::async_logger>("webserver", sink, spdlog::thread_pool(),
                                                                spdlog::async_overflow_policy::block);
    spdlog::register_logger(async_logger);
    g_logger = async_logger;
    g_logger->set_level(parseLevel(g_level));
    g_logger->flush_on(spdlog::level::info);
    spdlog::set_default_logger(g_logger);
}

void rotateIfNeededUnlocked(bool force_rotate = false)
{
    if (!g_logger || g_current_file_path.empty())
    {
        return;
    }
    if (!force_rotate)
    {
        std::error_code ec;
        const auto size = std::filesystem::file_size(g_current_file_path, ec);
        if (ec || size < kMaxLogFileBytes)
        {
            return;
        }
    }
    const std::string rotated = makeRotatedPath(g_base_file_path);
    initLoggerUnlocked(rotated);
    g_current_file_path = rotated;
    g_estimated_file_bytes = 0;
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
    g_enabled.store(cfg.enabled, std::memory_order_release);
    g_level = cfg.level;
    g_base_file_path = cfg.file_path;
    g_current_file_path.clear();
    g_estimated_file_bytes = 0;

#if WEBSERVER_HAVE_SPDLOG
    if (!cfg.enabled)
    {
        if (spdlog::get("webserver"))
        {
            spdlog::drop("webserver");
        }
        g_logger.reset();
    }
    else
    {
        g_current_file_path = makeRotatedPath(cfg.file_path);
        initLoggerUnlocked(g_current_file_path);
    }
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
    if (spdlog::get("webserver"))
    {
        if (g_logger)
        {
            g_logger->flush();
        }
        spdlog::drop("webserver");
    }
    spdlog::shutdown();
    g_logger.reset();
#endif
    g_base_file_path.clear();
    g_current_file_path.clear();
    g_estimated_file_bytes = 0;
    g_inited.store(false, std::memory_order_release);
}

namespace
{
void logWithLevel(const char *fallback_level, const std::string &msg
#if WEBSERVER_HAVE_SPDLOG
                  ,
                  spdlog::level::level_enum lvl
#endif
)
{
    if (!g_inited.load(std::memory_order_acquire) || !g_enabled.load(std::memory_order_acquire))
    {
        return;
    }
#if WEBSERVER_HAVE_SPDLOG
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_enabled.load(std::memory_order_acquire) || !g_logger)
    {
        return;
    }
    rotateIfNeededUnlocked();
    g_logger->log(lvl, msg);
    g_estimated_file_bytes += static_cast<uintmax_t>(msg.size());
    if (g_estimated_file_bytes >= kMaxLogFileBytes)
    {
        g_logger->flush();
        rotateIfNeededUnlocked(true);
    }
#else
    writeFallback(fallback_level, msg);
#endif
}
} // namespace

void Logger::info(const std::string &msg)
{
    logWithLevel("INFO", msg
#if WEBSERVER_HAVE_SPDLOG
                 ,
                 spdlog::level::info
#endif
    );
}

void Logger::warn(const std::string &msg)
{
    logWithLevel("WARN", msg
#if WEBSERVER_HAVE_SPDLOG
                 ,
                 spdlog::level::warn
#endif
    );
}

void Logger::error(const std::string &msg)
{
    logWithLevel("ERROR", msg
#if WEBSERVER_HAVE_SPDLOG
                 ,
                 spdlog::level::err
#endif
    );
}

void Logger::debug(const std::string &msg)
{
    logWithLevel("DEBUG", msg
#if WEBSERVER_HAVE_SPDLOG
                 ,
                 spdlog::level::debug
#endif
    );
}

} // namespace webserver::monitor
