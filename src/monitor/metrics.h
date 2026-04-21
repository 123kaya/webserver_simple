#ifndef WEBSERVER_MONITOR_METRICS_H
#define WEBSERVER_MONITOR_METRICS_H

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>

namespace webserver::monitor
{

class Metrics
{
  public:
    static Metrics &instance();

    void incCounter(const std::string &name, uint64_t v = 1);
    void setGauge(const std::string &name, int64_t v);

    std::string renderPrometheusText() const;

  private:
    Metrics() = default;

    mutable std::mutex mu_;
    std::unordered_map<std::string, uint64_t> counters_;
    std::unordered_map<std::string, int64_t> gauges_;
};

} // namespace webserver::monitor

#endif // WEBSERVER_MONITOR_METRICS_H
