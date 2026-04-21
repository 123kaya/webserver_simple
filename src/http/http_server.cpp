#include "http/http_server.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_map>

#include "monitor/metrics.h"
#include "monitor/logger.h"
#include "storage/mysqlx_connection.h"

namespace webserver::http
{

namespace
{
std::string toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string contentTypeByExtension(const std::filesystem::path &p)
{
    const std::string ext = toLower(p.extension().string());
    if (ext == ".html" || ext == ".htm")
        return "text/html; charset=utf-8";
    if (ext == ".css")
        return "text/css; charset=utf-8";
    if (ext == ".js")
        return "application/javascript; charset=utf-8";
    if (ext == ".json")
        return "application/json; charset=utf-8";
    if (ext == ".png")
        return "image/png";
    if (ext == ".jpg" || ext == ".jpeg")
        return "image/jpeg";
    if (ext == ".gif")
        return "image/gif";
    if (ext == ".ico")
        return "image/x-icon";
    return "application/octet-stream";
}

bool isSafePath(const std::string &path)
{
    return path.find("..") == std::string::npos;
}

} // namespace

HttpServer::HttpServer(webserver::net::EventLoop *loop, const std::string &ip, const uint16_t port, std::string doc_root)
    : loop_(loop), acceptor_(loop, ip, port, true), doc_root_(std::move(doc_root))
{
    if (loop_ == nullptr)
    {
        throw std::invalid_argument("HttpServer requires a valid EventLoop");
    }

    acceptor_.setNewConnectionCallback([this](int sockfd, const sockaddr_in &peeraddr) { onNewConnection(sockfd, peeraddr); });

    router_.addRoute("/echo",
                     [](const HttpRequest &req, HttpResponse *resp)
                     {
                         if (req.method() != HttpRequest::Method::kPost)
                         {
                             resp->setStatusCode(HttpResponse::StatusCode::k405MethodNotAllowed);
                             resp->setContentType("text/plain; charset=utf-8");
                             resp->setBody("Method Not Allowed");
                             return;
                         }
                         resp->setStatusCode(HttpResponse::StatusCode::k200Ok);
                         resp->setContentType("text/plain; charset=utf-8");
                         resp->setBody(req.body());
                     });
}

void HttpServer::start()
{
    loop_->assertInLoopThread();
    acceptor_.listen();
}

void HttpServer::onNewConnection(const int sockfd, const sockaddr_in &peeraddr)
{
    std::string name = "conn-" + std::to_string(++conn_id_);
    auto conn = std::make_shared<webserver::net::TcpConnection>(loop_, name, sockfd, peeraddr);

    conn->setMessageCallback([this](const std::shared_ptr<webserver::net::TcpConnection> &c, webserver::net::Buffer *b) { onMessage(c, b); });
    conn->setCloseCallback([this](const std::shared_ptr<webserver::net::TcpConnection> &c) { onClose(c); });

    connections_[name] = conn;
    contexts_[name] = HttpContext();
    conn->connectEstablished();
}

void HttpServer::onMessage(const std::shared_ptr<webserver::net::TcpConnection> &conn, webserver::net::Buffer *buffer)
{
    webserver::monitor::Metrics::instance().incCounter("webserver_http_requests_total", 1);
    auto ctx_it = contexts_.find(conn->name());
    if (ctx_it == contexts_.end())
    {
        contexts_[conn->name()] = HttpContext();
        ctx_it = contexts_.find(conn->name());
    }

    HttpContext &ctx = ctx_it->second;
    if (!ctx.parseRequest(buffer))
    {
        webserver::monitor::Logger::warn("bad request, close connection");
        HttpResponse resp;
        resp.setStatusCode(HttpResponse::StatusCode::k400BadRequest);
        resp.setCloseConnection(true);
        resp.setContentType("text/plain; charset=utf-8");
        resp.setBody("Bad Request");
        conn->send(resp.toString());
        conn->shutdown();
        ctx.reset();
        return;
    }

    if (!ctx.gotAll())
    {
        return;
    }

    const HttpRequest &req = ctx.request();
    webserver::monitor::Logger::info("request path=" + req.path());
    HttpResponse resp;
    resp.setCloseConnection(!req.keepAlive());

    if (req.path() == "/2CGISQL.cgi" && req.method() == HttpRequest::Method::kPost)
    {
        handleLogin(req, &resp);
    }
    else if (req.path() == "/3CGISQL.cgi" && req.method() == HttpRequest::Method::kPost)
    {
        handleRegister(req, &resp);
    }
    else
    {
        auto handler = router_.find(req.path());
        if (handler)
        {
            handler(req, &resp);
        }
        else
        {
            defaultHandler(req, &resp);
        }
    }

    conn->send(resp.toString());
    if (resp.closeConnection())
    {
        conn->shutdown();
    }

    ctx.reset();
}

void HttpServer::onClose(const std::shared_ptr<webserver::net::TcpConnection> &conn)
{
    connections_.erase(conn->name());
    contexts_.erase(conn->name());
    conn->connectDestroyed();
}

void HttpServer::defaultHandler(const HttpRequest &req, HttpResponse *resp) const
{
    if (req.path() == "/metrics" && req.method() == HttpRequest::Method::kGet)
    {
        serveMetrics(resp);
        return;
    }

    // Legacy TCP pages submit forms with POST to /5 /6 /7.
    if (req.method() == HttpRequest::Method::kPost)
    {
        if (req.path() == "/5")
        {
            HttpRequest copy = req;
            copy.setPath("/picture.html");
            serveStaticFile(copy, resp);
            return;
        }
        if (req.path() == "/6")
        {
            HttpRequest copy = req;
            copy.setPath("/video.html");
            serveStaticFile(copy, resp);
            return;
        }
        if (req.path() == "/7")
        {
            HttpRequest copy = req;
            copy.setPath("/fans.html");
            serveStaticFile(copy, resp);
            return;
        }
    }

    if (req.method() == HttpRequest::Method::kGet || req.method() == HttpRequest::Method::kHead)
    {
        if (req.path() == "/0")
        {
            HttpRequest copy = req;
            copy.setPath("/register.html");
            serveStaticFile(copy, resp);
            return;
        }
        if (req.path() == "/1")
        {
            HttpRequest copy = req;
            copy.setPath("/log.html");
            serveStaticFile(copy, resp);
            return;
        }
        if (req.path() == "/5")
        {
            HttpRequest copy = req;
            copy.setPath("/picture.html");
            serveStaticFile(copy, resp);
            return;
        }
        if (req.path() == "/6")
        {
            HttpRequest copy = req;
            copy.setPath("/video.html");
            serveStaticFile(copy, resp);
            return;
        }
        if (req.path() == "/7")
        {
            HttpRequest copy = req;
            copy.setPath("/fans.html");
            serveStaticFile(copy, resp);
            return;
        }
        serveStaticFile(req, resp);
        if (req.method() == HttpRequest::Method::kHead)
        {
            resp->setBody("");
        }
        return;
    }

    resp->setStatusCode(HttpResponse::StatusCode::k405MethodNotAllowed);
    resp->setContentType("text/plain; charset=utf-8");
    resp->setBody("Method Not Allowed");
}

void HttpServer::serveStaticFile(const HttpRequest &req, HttpResponse *resp) const
{
    std::string path = req.path();
    if (path.empty() || path[0] != '/')
    {
        path = "/";
    }
    if (path == "/")
    {
        path = "/simple_index.html";
    }
    if (!isSafePath(path))
    {
        resp->setStatusCode(HttpResponse::StatusCode::k400BadRequest);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Bad Request");
        return;
    }

    const std::filesystem::path root(doc_root_);
    std::filesystem::path rel(path.substr(1));
    const std::filesystem::path full = root / rel;

    std::error_code ec;
    const auto status = std::filesystem::status(full, ec);
    if (ec || !std::filesystem::is_regular_file(status))
    {
        resp->setStatusCode(HttpResponse::StatusCode::k404NotFound);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Not Found");
        return;
    }

    std::ifstream ifs(full, std::ios::binary);
    if (!ifs)
    {
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Internal Server Error");
        return;
    }

    std::ostringstream oss;
    oss << ifs.rdbuf();
    resp->setStatusCode(HttpResponse::StatusCode::k200Ok);
    resp->setContentType(contentTypeByExtension(full));
    resp->setBody(oss.str());
}

void HttpServer::serveMetrics(HttpResponse *resp) const
{
    resp->setStatusCode(HttpResponse::StatusCode::k200Ok);
    resp->setContentType("text/plain; version=0.0.4; charset=utf-8");
    resp->setBody(webserver::monitor::Metrics::instance().renderPrometheusText());
}

void HttpServer::handleLogin(const HttpRequest &req, HttpResponse *resp)
{
    resp->setContentType("text/html; charset=utf-8");
    if (!db_pool_)
    {
        webserver::monitor::Logger::error("login failed: db not configured");
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("DB not configured");
        return;
    }

    std::unordered_map<std::string, std::string> form;
    std::string body = req.body();
    size_t pos = 0;
    while (pos < body.size())
    {
        const size_t amp = body.find('&', pos);
        const std::string part = body.substr(pos, amp == std::string::npos ? body.size() - pos : amp - pos);
        const size_t eq = part.find('=');
        if (eq != std::string::npos)
        {
            form[part.substr(0, eq)] = part.substr(eq + 1);
        }
        if (amp == std::string::npos)
            break;
        pos = amp + 1;
    }

    const std::string user = form["user"];
    const std::string password = form["password"];
    if (user.empty() || password.empty())
    {
        resp->setStatusCode(HttpResponse::StatusCode::k400BadRequest);
        resp->setBody("Bad Request");
        return;
    }

    auto handle = db_pool_->acquire();
    auto *conn = dynamic_cast<webserver::storage::MySqlxConnection *>(handle->get());
    if (!conn)
    {
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("DB driver mismatch");
        return;
    }

    try
    {
        conn->session().sql("USE " + db_pool_->config().database).execute();
        auto result = conn->session().sql("SELECT passwd FROM user WHERE username=?").bind(user).execute();
        if (result.count() == 0)
        {
            webserver::monitor::Logger::warn("login failed: user not found");
            HttpRequest copy = req;
            copy.setPath("/logError.html");
            serveStaticFile(copy, resp);
            return;
        }
        const auto row = result.fetchOne();
        const std::string stored = row[0].get<std::string>();
        if (stored == password)
        {
            webserver::monitor::Logger::info("login success: " + user);
            HttpRequest copy = req;
            copy.setPath("/welcome.html");
            serveStaticFile(copy, resp);
            return;
        }
        HttpRequest copy = req;
        webserver::monitor::Logger::warn("login failed: wrong password");
        copy.setPath("/logError.html");
        serveStaticFile(copy, resp);
        return;
    }
    catch (const std::exception &)
    {
        webserver::monitor::Logger::error("login failed: internal exception");
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("Internal Server Error");
        return;
    }
}

void HttpServer::handleRegister(const HttpRequest &req, HttpResponse *resp)
{
    resp->setContentType("text/html; charset=utf-8");
    if (!db_pool_)
    {
        webserver::monitor::Logger::error("register failed: db not configured");
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("DB not configured");
        return;
    }

    std::unordered_map<std::string, std::string> form;
    std::string body = req.body();
    size_t pos = 0;
    while (pos < body.size())
    {
        const size_t amp = body.find('&', pos);
        const std::string part = body.substr(pos, amp == std::string::npos ? body.size() - pos : amp - pos);
        const size_t eq = part.find('=');
        if (eq != std::string::npos)
        {
            form[part.substr(0, eq)] = part.substr(eq + 1);
        }
        if (amp == std::string::npos)
            break;
        pos = amp + 1;
    }

    const std::string user = form["user"];
    const std::string password = form["password"];
    if (user.empty() || password.empty())
    {
        resp->setStatusCode(HttpResponse::StatusCode::k400BadRequest);
        resp->setBody("Bad Request");
        return;
    }

    auto handle = db_pool_->acquire();
    auto *conn = dynamic_cast<webserver::storage::MySqlxConnection *>(handle->get());
    if (!conn)
    {
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("DB driver mismatch");
        return;
    }

    try
    {
        conn->session().sql("USE " + db_pool_->config().database).execute();
        auto exists = conn->session().sql("SELECT username FROM user WHERE username=?").bind(user).execute();
        if (exists.count() > 0)
        {
            webserver::monitor::Logger::warn("register failed: user exists");
            HttpRequest copy = req;
            copy.setPath("/registerError.html");
            serveStaticFile(copy, resp);
            return;
        }

        conn->session().sql("INSERT INTO user(username, passwd) VALUES(?, ?)").bind(user, password).execute();
        webserver::monitor::Logger::info("register success: " + user);
        HttpRequest copy = req;
        copy.setPath("/log.html");
        serveStaticFile(copy, resp);
        return;
    }
    catch (const std::exception &)
    {
        webserver::monitor::Logger::error("register failed: internal exception");
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("Internal Server Error");
        return;
    }
}

} // namespace webserver::http
