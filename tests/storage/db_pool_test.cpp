#include <gtest/gtest.h>

#include <atomic>
#include <thread>

#include "storage/db_pool.h"

namespace webserver::storage
{

class FakeConn final : public IDbConnection
{
  public:
    explicit FakeConn(bool ok) : ok_(ok) {}
    bool ping() override { return ok_; }

  private:
    bool ok_{true};
};

class FakeFactory final : public IDbConnectionFactory
{
  public:
    std::unique_ptr<IDbConnection> create(const webserver::config::DatabaseConfig &) override
    {
        created_.fetch_add(1, std::memory_order_acq_rel);
        return std::make_unique<FakeConn>(true);
    }

    std::atomic<int> created_{0};
};

TEST(DbPoolTest, AcquireReleaseMaintainsPoolSize)
{
    webserver::config::DatabaseConfig cfg;
    cfg.pool_size = 2;
    auto factory = std::make_shared<FakeFactory>();
    DbPool pool(cfg, factory);

    EXPECT_EQ(pool.size(), 2u);
    {
        auto h1 = pool.acquire();
        EXPECT_EQ(pool.size(), 1u);
        auto h2 = pool.acquire();
        EXPECT_EQ(pool.size(), 0u);
        EXPECT_NE(h1->get(), nullptr);
        EXPECT_NE(h2->get(), nullptr);
    }
    EXPECT_EQ(pool.size(), 2u);
}

TEST(DbPoolTest, BlocksUntilReleased)
{
    webserver::config::DatabaseConfig cfg;
    cfg.pool_size = 1;
    auto factory = std::make_shared<FakeFactory>();
    DbPool pool(cfg, factory);

    auto h1 = pool.acquire();
    std::atomic<bool> acquired{false};

    std::thread t(
        [&]()
        {
            auto h2 = pool.acquire();
            acquired.store(true, std::memory_order_release);
        });

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(acquired.load(std::memory_order_acquire));

    h1.reset();
    t.join();
    EXPECT_TRUE(acquired.load(std::memory_order_acquire));
}

} // namespace webserver::storage
