#ifndef WEBSERVER_MONITOR_LOGGER_H
#define WEBSERVER_MONITOR_LOGGER_H

#include <string>

#include "config/config.h"

namespace webserver::monitor
{

class Logger
{
  public:
    static void init(const webserver::config::LogConfig &cfg);
    static void shutdown();

    static void info(const std::string &msg);
    static void warn(const std::string &msg);
    static void error(const std::string &msg);
    static void debug(const std::string &msg);
};

} // namespace webserver::monitor

#endif // WEBSERVER_MONITOR_LOGGER_H
