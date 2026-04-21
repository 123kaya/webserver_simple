#include <gtest/gtest.h>

#include <filesystem>

#include "monitor/logger.h"

namespace webserver::monitor
{

TEST(LoggerTest, InitAndLogDoesNotCrash)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_logs";
    std::filesystem::create_directories(dir);
    const auto file = dir / "test.log";

    webserver::config::LogConfig cfg;
    cfg.level = "info";
    cfg.file_path = file.string();

    Logger::init(cfg);
    Logger::info("hello");
    Logger::warn("warn");
    Logger::error("error");
    Logger::shutdown();

    std::filesystem::remove_all(dir);
}

} // namespace webserver::monitor
