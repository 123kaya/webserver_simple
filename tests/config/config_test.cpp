#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "config/config.h"

namespace webserver::config
{

TEST(ConfigTest, LoadsDefaultsAndOverrides)
{
    const auto path = std::filesystem::temp_directory_path() / "ws_config_test.json";
    {
        std::ofstream ofs(path);
        ofs << R"({
  "server": { "ip": "127.0.0.1", "port": 19092, "doc_root": "./TCP/root", "listen_mode": "lt", "conn_mode": "et" },
  "log": { "enabled": false, "level": "debug", "file_path": "./logs/t.log" },
  "metrics": { "enabled": false, "path": "/m" },
  "database": { "enabled": false, "host": "x", "port": 3306, "pool_size": 8 },
  "worker_pool": { "enabled": true, "size": 6, "queue_limit": 512 }
})";
    }

    const Config cfg = Config::loadFromFile(path.string());
    EXPECT_EQ(cfg.server().ip, "127.0.0.1");
    EXPECT_EQ(cfg.server().port, 19092);
    EXPECT_EQ(cfg.server().listen_mode, "LT");
    EXPECT_EQ(cfg.server().conn_mode, "ET");
    EXPECT_FALSE(cfg.log().enabled);
    EXPECT_EQ(cfg.log().level, "debug");
    EXPECT_EQ(cfg.log().file_path, "./logs/t.log");
    EXPECT_EQ(cfg.metrics().enabled, false);
    EXPECT_EQ(cfg.metrics().path, "/m");
    EXPECT_EQ(cfg.database().pool_size, 8u);
    EXPECT_TRUE(cfg.workerPool().enabled);
    EXPECT_EQ(cfg.workerPool().size, 6u);
    EXPECT_EQ(cfg.workerPool().queue_limit, 512u);

    std::filesystem::remove(path);
}

TEST(ConfigTest, RejectsInvalidPort)
{
    const auto path = std::filesystem::temp_directory_path() / "ws_config_test_bad.json";
    {
        std::ofstream ofs(path);
        ofs << R"({ "server": { "port": 70000 } })";
    }
    EXPECT_THROW((void)Config::loadFromFile(path.string()), std::invalid_argument);
    std::filesystem::remove(path);
}

TEST(ConfigTest, RejectsUnsupportedTriggerCombination)
{
    const auto path = std::filesystem::temp_directory_path() / "ws_config_test_mode_bad.json";
    {
        std::ofstream ofs(path);
        ofs << R"({ "server": { "listen_mode": "ET", "conn_mode": "LT" } })";
    }
    EXPECT_THROW((void)Config::loadFromFile(path.string()), std::invalid_argument);
    std::filesystem::remove(path);
}

TEST(ConfigTest, LogEnabledDefaultsToTrue)
{
    const auto path = std::filesystem::temp_directory_path() / "ws_config_test_log_default.json";
    {
        std::ofstream ofs(path);
        ofs << R"({ "server": { "port": 8080 } })";
    }
    const Config cfg = Config::loadFromFile(path.string());
    EXPECT_TRUE(cfg.log().enabled);
    std::filesystem::remove(path);
}

TEST(ConfigTest, RejectsInvalidWorkerPoolSize)
{
    const auto path = std::filesystem::temp_directory_path() / "ws_config_test_worker_bad.json";
    {
        std::ofstream ofs(path);
        ofs << R"({ "worker_pool": { "size": 0, "queue_limit": 10 } })";
    }
    EXPECT_THROW((void)Config::loadFromFile(path.string()), std::invalid_argument);
    std::filesystem::remove(path);
}

} // namespace webserver::config
