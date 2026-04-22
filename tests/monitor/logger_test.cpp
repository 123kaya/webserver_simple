#include <gtest/gtest.h>

#include <filesystem>
#include <regex>
#include <string>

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

TEST(LoggerTest, DisabledLoggerProducesNoFile)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_logs_disabled";
    std::filesystem::create_directories(dir);
    const auto file = dir / "disabled.log";

    webserver::config::LogConfig cfg;
    cfg.enabled = false;
    cfg.level = "info";
    cfg.file_path = file.string();

    Logger::init(cfg);
    Logger::info("should not be written");
    Logger::error("should not be written");
    Logger::shutdown();

    std::error_code ec;
    const bool exists = std::filesystem::exists(file, ec);
    EXPECT_FALSE(exists);
    std::filesystem::remove_all(dir);
}

TEST(LoggerTest, RotateOver5MBWithTimestampName)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_logs_rotate";
    std::filesystem::create_directories(dir);
    const auto file = dir / "webserver.log";

    webserver::config::LogConfig cfg;
    cfg.enabled = true;
    cfg.level = "info";
    cfg.file_path = file.string();

    Logger::init(cfg);
    const std::string large(6 * 1024 * 1024, 'x');
    Logger::info(large);
    Logger::shutdown();

    const std::regex naming("^webserver_\\d{8}_\\d{6}\\.log$");
    bool found_rotated = false;
    for (const auto &entry : std::filesystem::directory_iterator(dir))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }
        const std::string name = entry.path().filename().string();
        if (std::regex_match(name, naming))
        {
            found_rotated = true;
        }
    }
    EXPECT_TRUE(found_rotated);
    std::filesystem::remove_all(dir);
}

TEST(LoggerTest, AsyncFlushOnShutdownPersistsData)
{
    const auto dir = std::filesystem::temp_directory_path() / "ws_logs_async_flush";
    std::filesystem::create_directories(dir);
    const auto file = dir / "async.log";

    webserver::config::LogConfig cfg;
    cfg.enabled = true;
    cfg.level = "info";
    cfg.file_path = file.string();

    Logger::init(cfg);
    for (int i = 0; i < 2000; ++i)
    {
        Logger::info("async line " + std::to_string(i));
    }
    Logger::shutdown();

    const std::regex naming("^async_\\d{8}_\\d{6}\\.log$");
    bool found = false;
    for (const auto &entry : std::filesystem::directory_iterator(dir))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }
        const auto name = entry.path().filename().string();
        if (std::regex_match(name, naming))
        {
            found = true;
            std::error_code ec;
            EXPECT_GT(std::filesystem::file_size(entry.path(), ec), 0u);
        }
    }
    EXPECT_TRUE(found);
    std::filesystem::remove_all(dir);
}

} // namespace webserver::monitor
