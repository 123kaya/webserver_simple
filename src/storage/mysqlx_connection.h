#ifndef WEBSERVER_STORAGE_MYSQLX_CONNECTION_H
#define WEBSERVER_STORAGE_MYSQLX_CONNECTION_H

#include <memory>
#include <string>

#include "config/config.h"
#include "storage/db_pool.h"

#include <mysqlx/xdevapi.h>

namespace webserver::storage
{

class MySqlxConnection final : public IDbConnection
{
  public:
    explicit MySqlxConnection(mysqlx::Session session);
    bool ping() override;

    mysqlx::Session &session() { return session_; }

  private:
    mysqlx::Session session_;
};

class MySqlxConnectionFactory final : public IDbConnectionFactory
{
  public:
    std::unique_ptr<IDbConnection> create(const webserver::config::DatabaseConfig &cfg) override;
};

} // namespace webserver::storage

#endif // WEBSERVER_STORAGE_MYSQLX_CONNECTION_H
