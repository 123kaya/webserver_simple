#include <gtest/gtest.h>

#include <cstdlib>
#include <string>

#include <mysqlx/xdevapi.h>

namespace
{
std::string envOr(const char *key, const std::string &fallback)
{
    const char *v = std::getenv(key);
    if (v == nullptr || *v == '\0')
    {
        return fallback;
    }
    return std::string(v);
}
} // namespace

TEST(MySqlxIntegrationTest, ConnectAndEnsureUserTable)
{
    const std::string password = envOr("WEBSERVER_DB_PASSWORD", "");
    if (password.empty())
    {
        GTEST_SKIP() << "WEBSERVER_DB_PASSWORD not set";
    }

    const std::string host = envOr("WEBSERVER_DB_HOST", "127.0.0.1");
    const int port = std::atoi(envOr("WEBSERVER_DB_PORT", "33060").c_str());
    const std::string user = envOr("WEBSERVER_DB_USER", "ws_user");
    const std::string db = envOr("WEBSERVER_DB_NAME", "user");

    mysqlx::Session session(mysqlx::SessionSettings(host, port, user, password));
    session.sql("CREATE DATABASE IF NOT EXISTS " + db).execute();
    session.sql("USE " + db).execute();
    session.sql("CREATE TABLE IF NOT EXISTS user (username VARCHAR(64) PRIMARY KEY, passwd VARCHAR(64))").execute();
    session.sql("SELECT 1").execute();
}
