#include "storage/mysqlx_connection.h"

#include <stdexcept>

namespace webserver::storage
{

MySqlxConnection::MySqlxConnection(mysqlx::Session session) : session_(std::move(session)) {}

bool MySqlxConnection::ping()
{
    try
    {
        session_.sql("SELECT 1").execute();
        return true;
    }
    catch (const std::exception &)
    {
        return false;
    }
}

std::unique_ptr<IDbConnection> MySqlxConnectionFactory::create(const webserver::config::DatabaseConfig &cfg)
{
    if (!cfg.protocol.empty() && cfg.protocol != "mysqlx")
    {
        throw std::invalid_argument("MySqlxConnectionFactory requires protocol=mysqlx");
    }
    mysqlx::SessionSettings settings(cfg.host, cfg.port, cfg.username, cfg.password);
    mysqlx::Session session(settings);
    return std::make_unique<MySqlxConnection>(std::move(session));
}

} // namespace webserver::storage
