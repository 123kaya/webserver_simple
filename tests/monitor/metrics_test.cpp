#include <gtest/gtest.h>

#include <string>

#include "monitor/metrics.h"

namespace webserver::monitor
{

TEST(MetricsTest, CounterAndGaugeRender)
{
    auto &m = Metrics::instance();
    m.incCounter("a_total", 2);
    m.setGauge("b", -1);

    const std::string out = m.renderPrometheusText();
    EXPECT_NE(out.find("a_total 2\n"), std::string::npos);
    EXPECT_NE(out.find("b -1\n"), std::string::npos);
}

} // namespace webserver::monitor
