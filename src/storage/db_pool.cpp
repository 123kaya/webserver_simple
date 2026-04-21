#include "storage/db_pool.h"

#include <stdexcept>

namespace webserver::storage
{

DbPool::Handle::Handle(DbPool *pool, std::unique_ptr<IDbConnection> conn) : pool_(pool), conn_(std::move(conn)) {}

DbPool::Handle::~Handle() noexcept
{
    if (pool_ != nullptr && conn_ != nullptr)
    {
        pool_->release(std::move(conn_));
    }
}

DbPool::DbPool(webserver::config::DatabaseConfig cfg, std::shared_ptr<IDbConnectionFactory> factory)
    : cfg_(std::move(cfg)), factory_(std::move(factory)), capacity_(cfg_.pool_size)
{
    if (capacity_ == 0)
    {
        throw std::invalid_argument("DbPool pool_size must be positive");
    }
    if (!factory_)
    {
        throw std::invalid_argument("DbPool requires a factory");
    }
    for (size_t i = 0; i < capacity_; ++i)
    {
        pool_.push(factory_->create(cfg_));
    }
}

std::unique_ptr<DbPool::Handle> DbPool::acquire()
{
    std::unique_lock<std::mutex> lock(mu_);
    cv_.wait(lock, [&]() { return !pool_.empty(); });
    auto conn = std::move(pool_.front());
    pool_.pop();
    lock.unlock();

    if (!conn)
    {
        conn = factory_->create(cfg_);
    }
    if (conn && !conn->ping())
    {
        conn = factory_->create(cfg_);
    }
    return std::make_unique<Handle>(this, std::move(conn));
}

size_t DbPool::size() const
{
    std::lock_guard<std::mutex> lock(mu_);
    return pool_.size();
}

void DbPool::release(std::unique_ptr<IDbConnection> conn)
{
    std::lock_guard<std::mutex> lock(mu_);
    pool_.push(std::move(conn));
    cv_.notify_one();
}

} // namespace webserver::storage

