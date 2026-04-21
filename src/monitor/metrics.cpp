#include "monitor/metrics.h"

#include <sstream>

namespace webserver::monitor
{

Metrics &Metrics::instance()
{
    static Metrics m;
    return m;
}

void Metrics::incCounter(const std::string &name, const uint64_t v)
{
    std::lock_guard<std::mutex> lock(mu_);
    counters_[name] += v;
}

void Metrics::setGauge(const std::string &name, const int64_t v)
{
    std::lock_guard<std::mutex> lock(mu_);
    gauges_[name] = v;
}

std::string Metrics::renderPrometheusText() const
{
    std::lock_guard<std::mutex> lock(mu_);
    std::ostringstream oss;
    for (const auto &kv : counters_)
    {
        oss << kv.first << " " << kv.second << "\n";
    }
    for (const auto &kv : gauges_)
    {
        oss << kv.first << " " << kv.second << "\n";
    }
    return oss.str();
}

} // namespace webserver::monitor

