#ifndef WEBSERVER_CONFIG_CONFIG_H
#define WEBSERVER_CONFIG_CONFIG_H

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

namespace webserver::config
{

struct ServerConfig
{
    std::string ip{"0.0.0.0"};
    uint16_t port{8080};
    std::string doc_root{"./TCP/root"};
};

struct LogConfig
{
    std::string level{"info"};
    std::string file_path{"./logs/webserver.log"};
};

struct MetricsConfig
{
    bool enabled{true};
    std::string path{"/metrics"};
};

struct DatabaseConfig
{
    bool enabled{false};
    std::string host{"127.0.0.1"};
    uint16_t port{3306};
    std::string username;
    std::string password;
    std::string password_env{"WEBSERVER_DB_PASSWORD"};
    std::string database;
    std::string protocol{"mysqlx"};
    size_t pool_size{4};
};

class Config
{
  public:
    static Config loadFromFile(const std::string &path);

    const ServerConfig &server() const { return server_; }
    const LogConfig &log() const { return log_; }
    const MetricsConfig &metrics() const { return metrics_; }
    const DatabaseConfig &database() const { return database_; }

    const nlohmann::json &raw() const { return raw_; }

  private:
    static uint16_t requirePort(int v);
    static size_t requirePositiveSize(int v);

    nlohmann::json raw_;
    ServerConfig server_;
    LogConfig log_;
    MetricsConfig metrics_;
    DatabaseConfig database_;
};

} // namespace webserver::config

#endif // WEBSERVER_CONFIG_CONFIG_H
