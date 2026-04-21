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
  "server": { "ip": "127.0.0.1", "port": 19092, "doc_root": "./TCP/root" },
  "log": { "level": "debug", "file_path": "./logs/t.log" },
  "metrics": { "enabled": false, "path": "/m" },
  "database": { "enabled": false, "host": "x", "port": 3306, "pool_size": 8 }
})";
    }

    const Config cfg = Config::loadFromFile(path.string());
    EXPECT_EQ(cfg.server().ip, "127.0.0.1");
    EXPECT_EQ(cfg.server().port, 19092);
    EXPECT_EQ(cfg.log().level, "debug");
    EXPECT_EQ(cfg.metrics().enabled, false);
    EXPECT_EQ(cfg.metrics().path, "/m");
    EXPECT_EQ(cfg.database().pool_size, 8u);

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

} // namespace webserver::config
