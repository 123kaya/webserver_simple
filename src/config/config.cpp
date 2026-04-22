#include "config/config.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <stdexcept>

namespace webserver::config
{

Config Config::loadFromFile(const std::string &path)
{
    std::ifstream ifs(path);
    if (!ifs)
    {
        throw std::runtime_error("Config file open failed: " + path);
    }

    Config cfg;
    ifs >> cfg.raw_;

    if (cfg.raw_.contains("server"))
    {
        const auto &s = cfg.raw_.at("server");
        if (s.contains("ip"))
            cfg.server_.ip = s.at("ip").get<std::string>();
        if (s.contains("port"))
            cfg.server_.port = requirePort(s.at("port").get<int>());
        if (s.contains("doc_root"))
            cfg.server_.doc_root = s.at("doc_root").get<std::string>();
        if (s.contains("listen_mode"))
            cfg.server_.listen_mode = requireListenMode(s.at("listen_mode").get<std::string>());
        if (s.contains("conn_mode"))
            cfg.server_.conn_mode = requireConnMode(s.at("conn_mode").get<std::string>());
    }

    if (cfg.raw_.contains("log"))
    {
        const auto &l = cfg.raw_.at("log");
        if (l.contains("enabled"))
            cfg.log_.enabled = l.at("enabled").get<bool>();
        if (l.contains("level"))
            cfg.log_.level = l.at("level").get<std::string>();
        if (l.contains("file_path"))
            cfg.log_.file_path = l.at("file_path").get<std::string>();
    }

    if (cfg.raw_.contains("metrics"))
    {
        const auto &m = cfg.raw_.at("metrics");
        if (m.contains("enabled"))
            cfg.metrics_.enabled = m.at("enabled").get<bool>();
        if (m.contains("path"))
            cfg.metrics_.path = m.at("path").get<std::string>();
    }

    if (cfg.raw_.contains("database"))
    {
        const auto &d = cfg.raw_.at("database");
        if (d.contains("enabled"))
            cfg.database_.enabled = d.at("enabled").get<bool>();
        if (d.contains("host"))
            cfg.database_.host = d.at("host").get<std::string>();
        if (d.contains("port"))
            cfg.database_.port = requirePort(d.at("port").get<int>());
        if (d.contains("username"))
            cfg.database_.username = d.at("username").get<std::string>();
        if (d.contains("password"))
            cfg.database_.password = d.at("password").get<std::string>();
        if (d.contains("password_env"))
            cfg.database_.password_env = d.at("password_env").get<std::string>();
        if (d.contains("database"))
            cfg.database_.database = d.at("database").get<std::string>();
        if (d.contains("protocol"))
            cfg.database_.protocol = d.at("protocol").get<std::string>();
        if (d.contains("pool_size"))
            cfg.database_.pool_size = requirePositiveSize(d.at("pool_size").get<int>());
    }

    if (cfg.raw_.contains("worker_pool"))
    {
        const auto &w = cfg.raw_.at("worker_pool");
        if (w.contains("enabled"))
            cfg.worker_pool_.enabled = w.at("enabled").get<bool>();
        if (w.contains("size"))
            cfg.worker_pool_.size = requirePositiveSize(w.at("size").get<int>());
        if (w.contains("queue_limit"))
            cfg.worker_pool_.queue_limit = requirePositiveSize(w.at("queue_limit").get<int>());
    }

    if (cfg.database_.password.empty() && !cfg.database_.password_env.empty())
    {
        const char *env = std::getenv(cfg.database_.password_env.c_str());
        if (env != nullptr)
        {
            cfg.database_.password = env;
        }
    }

    return cfg;
}

std::string Config::normalizeMode(std::string mode)
{
    std::transform(mode.begin(), mode.end(), mode.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return mode;
}

std::string Config::requireListenMode(std::string mode)
{
    mode = normalizeMode(std::move(mode));
    if (mode != "LT")
    {
        throw std::invalid_argument("only listen_mode=LT is supported");
    }
    return mode;
}

std::string Config::requireConnMode(std::string mode)
{
    mode = normalizeMode(std::move(mode));
    if (mode != "ET")
    {
        throw std::invalid_argument("only conn_mode=ET is supported");
    }
    return mode;
}

uint16_t Config::requirePort(const int v)
{
    if (v <= 0 || v > 65535)
    {
        throw std::invalid_argument("port out of range");
    }
    return static_cast<uint16_t>(v);
}

size_t Config::requirePositiveSize(const int v)
{
    if (v <= 0)
    {
        throw std::invalid_argument("size must be positive");
    }
    return static_cast<size_t>(v);
}

} // namespace webserver::config
