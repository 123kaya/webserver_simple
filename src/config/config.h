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
    std::string listen_mode{"LT"};
    std::string conn_mode{"ET"};
};

struct LogConfig
{
    bool enabled{true};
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

struct WorkerPoolConfig
{
    bool enabled{true};
    size_t size{8};
    size_t queue_limit{1000};
};

class Config
{
  public:
    static Config loadFromFile(const std::string &path);

    const ServerConfig &server() const { return server_; }
    const LogConfig &log() const { return log_; }
    const MetricsConfig &metrics() const { return metrics_; }
    const DatabaseConfig &database() const { return database_; }
    const WorkerPoolConfig &workerPool() const { return worker_pool_; }

    const nlohmann::json &raw() const { return raw_; }

  private:
    static uint16_t requirePort(int v);
    static size_t requirePositiveSize(int v);
    static std::string normalizeMode(std::string mode);
    static std::string requireListenMode(std::string mode);
    static std::string requireConnMode(std::string mode);

    nlohmann::json raw_;
    ServerConfig server_;
    LogConfig log_;
    MetricsConfig metrics_;
    DatabaseConfig database_;
    WorkerPoolConfig worker_pool_;
};

} // namespace webserver::config

#endif // WEBSERVER_CONFIG_CONFIG_H
