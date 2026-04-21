#ifndef WEBSERVER_STORAGE_DB_POOL_H
#define WEBSERVER_STORAGE_DB_POOL_H

#include <condition_variable>
#include <memory>
#include <mutex>
#include <queue>

#include "common/noncopyable.h"
#include "config/config.h"

namespace webserver::storage
{

class IDbConnection
{
  public:
    virtual ~IDbConnection() = default;
    virtual bool ping() = 0;
};

class IDbConnectionFactory
{
  public:
    virtual ~IDbConnectionFactory() = default;
    virtual std::unique_ptr<IDbConnection> create(const webserver::config::DatabaseConfig &cfg) = 0;
};

class DbPool final : public webserver::common::noncopyable
{
  public:
    class Handle final : public webserver::common::noncopyable
    {
      public:
        Handle(DbPool *pool, std::unique_ptr<IDbConnection> conn);
        ~Handle() noexcept;

        IDbConnection *get() const { return conn_.get(); }

      private:
        DbPool *pool_{nullptr};
        std::unique_ptr<IDbConnection> conn_;
    };

    DbPool(webserver::config::DatabaseConfig cfg, std::shared_ptr<IDbConnectionFactory> factory);

    std::unique_ptr<Handle> acquire();
    size_t size() const;
    const webserver::config::DatabaseConfig &config() const { return cfg_; }

  private:
    void release(std::unique_ptr<IDbConnection> conn);

    webserver::config::DatabaseConfig cfg_;
    std::shared_ptr<IDbConnectionFactory> factory_;

    mutable std::mutex mu_;
    std::condition_variable cv_;
    std::queue<std::unique_ptr<IDbConnection>> pool_;
    size_t capacity_{0};
};

} // namespace webserver::storage

#endif // WEBSERVER_STORAGE_DB_POOL_H
