#include "http/http_server.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>
#include <stdexcept>
#include <sstream>
#include <unordered_map>
#include <vector>
#include <thread>

#include "monitor/metrics.h"
#include "monitor/logger.h"
#if WEBSERVER_WITH_MYSQLX
#include "storage/mysqlx_connection.h"
#endif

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
    if (ext == ".mp4")
        return "video/mp4";
    return "application/octet-stream";
}

bool isSafePath(const std::string &path)
{
    return path.find("..") == std::string::npos;
}

std::string pathWithoutQuery(const std::string &path)
{
    const size_t q = path.find('?');
    if (q == std::string::npos)
    {
        return path;
    }
    return path.substr(0, q);
}

std::string urlDecode(const std::string &input)
{
    std::string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i)
    {
        if (input[i] == '+')
        {
            out.push_back(' ');
            continue;
        }
        if (input[i] == '%' && i + 2 < input.size())
        {
            auto from_hex = [](char c) -> int
            {
                if (c >= '0' && c <= '9')
                    return c - '0';
                if (c >= 'a' && c <= 'f')
                    return 10 + (c - 'a');
                if (c >= 'A' && c <= 'F')
                    return 10 + (c - 'A');
                return -1;
            };
            const int hi = from_hex(input[i + 1]);
            const int lo = from_hex(input[i + 2]);
            if (hi >= 0 && lo >= 0)
            {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(input[i]);
    }
    return out;
}

std::unordered_map<std::string, std::string> parseFormUrlEncoded(const std::string &body)
{
    std::unordered_map<std::string, std::string> form;
    size_t pos = 0;
    while (pos < body.size())
    {
        const size_t amp = body.find('&', pos);
        const std::string part = body.substr(pos, amp == std::string::npos ? body.size() - pos : amp - pos);
        const size_t eq = part.find('=');
        if (eq != std::string::npos)
        {
            form[urlDecode(part.substr(0, eq))] = urlDecode(part.substr(eq + 1));
        }
        if (amp == std::string::npos)
            break;
        pos = amp + 1;
    }
    return form;
}

std::string queryParam(const std::string &path, const std::string &key)
{
    const size_t q = path.find('?');
    if (q == std::string::npos || q + 1 >= path.size())
    {
        return {};
    }
    const std::string query = path.substr(q + 1);
    const auto params = parseFormUrlEncoded(query);
    const auto it = params.find(key);
    if (it == params.end())
    {
        return {};
    }
    return it->second;
}

std::string cookieValue(const HttpRequest &req, const std::string &key)
{
    const std::string cookie = req.getHeader("cookie");
    if (cookie.empty())
    {
        return {};
    }
    size_t pos = 0;
    while (pos < cookie.size())
    {
        while (pos < cookie.size() && std::isspace(static_cast<unsigned char>(cookie[pos])))
        {
            ++pos;
        }
        const size_t semi = cookie.find(';', pos);
        const std::string part = cookie.substr(pos, semi == std::string::npos ? cookie.size() - pos : semi - pos);
        const size_t eq = part.find('=');
        if (eq != std::string::npos)
        {
            const std::string k = toLower(part.substr(0, eq));
            if (k == toLower(key))
            {
                return part.substr(eq + 1);
            }
        }
        if (semi == std::string::npos)
            break;
        pos = semi + 1;
    }
    return {};
}

bool validUploadFilename(const std::string &filename)
{
    if (filename.empty() || filename.size() > 128)
    {
        return false;
    }
    if (filename.find('/') != std::string::npos || filename.find('\\') != std::string::npos || filename.find("..") != std::string::npos)
    {
        return false;
    }
    const std::filesystem::path p(filename);
    const std::string ext = toLower(p.extension().string());
    return ext == ".txt" || ext == ".md";
}

} // namespace

HttpServer::HttpServer(webserver::net::EventLoop *loop, const std::string &ip, const uint16_t port, std::string doc_root,
                       const bool conn_edge_triggered, const bool metrics_enabled, std::string metrics_path)
    : loop_(loop), acceptor_(loop, ip, port, true), doc_root_(std::move(doc_root)), conn_edge_triggered_(conn_edge_triggered),
      metrics_enabled_(metrics_enabled), metrics_path_(std::move(metrics_path))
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

    timer_running_.store(true, std::memory_order_release);
    timer_thread_ = std::thread(
        [this]()
        {
            while (timer_running_.load(std::memory_order_acquire))
            {
                std::unique_lock<std::mutex> lk(timer_sleep_mu_);
                timer_sleep_cv_.wait_for(lk, std::chrono::milliseconds(1000),
                                         [this]() { return !timer_running_.load(std::memory_order_acquire); });
                if (!timer_running_.load(std::memory_order_acquire))
                {
                    break;
                }
                timer_wheel_.tick();
            }
        });
}

HttpServer::~HttpServer()
{
    timer_running_.store(false, std::memory_order_release);
    timer_sleep_cv_.notify_all();
    if (timer_thread_.joinable())
    {
        timer_thread_.join();
    }
    std::lock_guard<std::mutex> lock(timer_mu_);
    conn_timers_.clear();
}

void HttpServer::start()
{
    loop_->assertInLoopThread();
    acceptor_.listen();
}

void HttpServer::stop()
{
    loop_->assertInLoopThread();
    const bool already = stopping_.exchange(true, std::memory_order_acq_rel);
    if (already)
    {
        return;
    }
    acceptor_.stop();
    for (auto &kv : connections_)
    {
        kv.second->shutdown();
    }
}

void HttpServer::onNewConnection(const int sockfd, const sockaddr_in &peeraddr)
{
    std::string name = "conn-" + std::to_string(++conn_id_);
    auto conn = std::make_shared<webserver::net::TcpConnection>(loop_, name, sockfd, peeraddr, conn_edge_triggered_);

    conn->setMessageCallback([this](const std::shared_ptr<webserver::net::TcpConnection> &c, webserver::net::Buffer *b) { onMessage(c, b); });
    conn->setCloseCallback([this](const std::shared_ptr<webserver::net::TcpConnection> &c) { onClose(c); });

    connections_[name] = conn;
    contexts_[name] = HttpContext();
    task_states_[name] = ConnectionTaskState();
    refreshIdleTimer(name);
    conn->connectEstablished();
}

void HttpServer::onMessage(const std::shared_ptr<webserver::net::TcpConnection> &conn, webserver::net::Buffer *buffer)
{
    if (stopping_.load(std::memory_order_acquire))
    {
        HttpResponse resp;
        resp.setStatusCode(HttpResponse::StatusCode::k503ServiceUnavailable);
        resp.setCloseConnection(true);
        resp.setContentType("text/plain; charset=utf-8");
        resp.setBody("Server shutting down");
        conn->send(resp.toString());
        conn->shutdown();
        return;
    }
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
    refreshIdleTimer(conn->name());
    auto state_it = task_states_.find(conn->name());
    if (state_it == task_states_.end())
    {
        task_states_[conn->name()] = ConnectionTaskState();
        state_it = task_states_.find(conn->name());
    }
    const uint64_t seq = state_it->second.next_submit_seq++;
    const bool close_connection = !req.keepAlive();
    HttpRequest req_copy = req;

    if (thread_pool_)
    {
        try
        {
            thread_pool_->submit(
                [this, conn_name = conn->name(), seq, req_copy, close_connection]() mutable
                { processRequestTask(std::move(conn_name), seq, std::move(req_copy), close_connection); });
        }
        catch (const std::exception &)
        {
            HttpResponse busy;
            busy.setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
            busy.setCloseConnection(true);
            busy.setContentType("text/plain; charset=utf-8");
            busy.setBody("Thread pool overloaded");
            conn->send(busy.toString());
            conn->shutdown();
        }
    }
    else
    {
        auto result = processRequestBusiness(req_copy, close_connection);
        onBusinessResultInLoop(conn->name(), seq, std::move(result.raw), result.close_connection, std::move(result.file_path));
    }
    ctx.reset();
}

void HttpServer::onClose(const std::shared_ptr<webserver::net::TcpConnection> &conn)
{
    {
        std::lock_guard<std::mutex> lock(timer_mu_);
        auto it = conn_timers_.find(conn->name());
        if (it != conn_timers_.end())
        {
            timer_wheel_.cancel_timer(it->second);
            conn_timers_.erase(it);
        }
    }
    connections_.erase(conn->name());
    contexts_.erase(conn->name());
    task_states_.erase(conn->name());
    conn->connectDestroyed();
}

void HttpServer::processRequestTask(std::string conn_name, const uint64_t seq, HttpRequest req, const bool close_connection)
{
    auto result = processRequestBusiness(req, close_connection);
    loop_->queueInLoop(
        [this, conn_name = std::move(conn_name), seq, raw = std::move(result.raw), close = result.close_connection,
         file_path = std::move(result.file_path)]() mutable
        { onBusinessResultInLoop(std::move(conn_name), seq, std::move(raw), close, std::move(file_path)); });
}

void HttpServer::onBusinessResultInLoop(std::string conn_name, const uint64_t seq, std::string response, const bool close_connection,
                                        std::string file_path)
{
    loop_->assertInLoopThread();
    auto conn_it = connections_.find(conn_name);
    auto state_it = task_states_.find(conn_name);
    if (conn_it == connections_.end() || state_it == task_states_.end())
    {
        return;
    }

    state_it->second.pending.emplace(seq, ResponseEnvelope{std::move(response), close_connection, std::move(file_path)});

    auto &state = state_it->second;
    auto &conn = conn_it->second;
    while (true)
    {
        auto pending_it = state.pending.find(state.next_send_seq);
        if (pending_it == state.pending.end())
        {
            break;
        }

        if (!pending_it->second.file_path.empty())
        {
            conn->sendFile(pending_it->second.raw, pending_it->second.file_path);
        }
        else
        {
            conn->send(pending_it->second.raw);
        }
        const bool should_close = pending_it->second.close_connection;
        state.pending.erase(pending_it);
        ++state.next_send_seq;

        if (should_close)
        {
            conn->shutdown();
            break;
        }
    }
}

HttpServer::BusinessResult HttpServer::processRequestBusiness(const HttpRequest &req, const bool close_connection) const
{
    HttpResponse resp;
    resp.setCloseConnection(close_connection);
    BusinessResult result;
    result.close_connection = close_connection;

    if (!isPublicPath(req) && !hasValidSession(req))
    {
        HttpRequest copy = req;
        copy.setPath("/simple_index.html");
        serveStaticFile(copy, &resp, &result.file_path);
        result.raw = resp.toString();
        result.close_connection = resp.closeConnection();
        return result;
    }

    const std::string clean_path = pathWithoutQuery(req.path());
    if (clean_path == "/download" && req.method() == HttpRequest::Method::kGet)
    {
        handleDownload(req, &resp);
        result.raw = resp.toString();
        result.close_connection = resp.closeConnection();
        return result;
    }
    if (clean_path == "/upload-text" && req.method() == HttpRequest::Method::kPost)
    {
        handleUploadText(req, &resp);
        result.raw = resp.toString();
        result.close_connection = resp.closeConnection();
        return result;
    }
    if (clean_path == "/uploads-list" && req.method() == HttpRequest::Method::kGet)
    {
        handleUploadsList(&resp);
        result.raw = resp.toString();
        result.close_connection = resp.closeConnection();
        return result;
    }

    if (clean_path == "/2CGISQL.cgi" && req.method() == HttpRequest::Method::kPost)
    {
        handleLogin(req, &resp);
    }
    else if (clean_path == "/3CGISQL.cgi" && req.method() == HttpRequest::Method::kPost)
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
            defaultHandler(req, &resp, &result.file_path);
        }
    }

    result.raw = resp.toString();
    result.close_connection = resp.closeConnection();
    return result;
}

void HttpServer::defaultHandler(const HttpRequest &req, HttpResponse *resp, std::string *file_path) const
{
    const std::string clean_path = pathWithoutQuery(req.path());
    if (metrics_enabled_ && clean_path == metrics_path_ && req.method() == HttpRequest::Method::kGet)
    {
        serveMetrics(resp);
        return;
    }

    // Legacy TCP pages submit forms with POST to /5 /6 /7.
    if (req.method() == HttpRequest::Method::kPost)
    {
        if (clean_path == "/0")
        {
            HttpRequest copy = req;
            copy.setPath("/register.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
        if (clean_path == "/1")
        {
            HttpRequest copy = req;
            copy.setPath("/log.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
        if (clean_path == "/5")
        {
            HttpRequest copy = req;
            copy.setPath("/picture.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
        if (clean_path == "/6")
        {
            HttpRequest copy = req;
            copy.setPath("/video.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
        if (clean_path == "/7")
        {
            HttpRequest copy = req;
            copy.setPath("/fans.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
    }

    if (req.method() == HttpRequest::Method::kGet || req.method() == HttpRequest::Method::kHead)
    {
        if (clean_path == "/0")
        {
            HttpRequest copy = req;
            copy.setPath("/register.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
        if (clean_path == "/1")
        {
            HttpRequest copy = req;
            copy.setPath("/log.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
        if (clean_path == "/5")
        {
            HttpRequest copy = req;
            copy.setPath("/picture.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
        if (clean_path == "/6")
        {
            HttpRequest copy = req;
            copy.setPath("/video.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
        if (clean_path == "/7")
        {
            HttpRequest copy = req;
            copy.setPath("/fans.html");
            serveStaticFile(copy, resp, file_path);
            return;
        }
        if (req.method() == HttpRequest::Method::kHead)
        {
            serveStaticFile(req, resp, nullptr);
        }
        else
        {
            serveStaticFile(req, resp, file_path);
        }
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

void HttpServer::serveStaticFile(const HttpRequest &req, HttpResponse *resp, std::string *file_path) const
{
    std::string path = pathWithoutQuery(req.path());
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

    resp->setStatusCode(HttpResponse::StatusCode::k200Ok);
    resp->setContentType(contentTypeByExtension(full));
    if (file_path != nullptr)
    {
        const uintmax_t sz = std::filesystem::file_size(full, ec);
        if (!ec)
        {
            resp->setContentLength(static_cast<size_t>(sz));
        }
        *file_path = full.string();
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
    resp->setBody(oss.str());
}

void HttpServer::serveMetrics(HttpResponse *resp) const
{
    resp->setStatusCode(HttpResponse::StatusCode::k200Ok);
    resp->setContentType("text/plain; version=0.0.4; charset=utf-8");
    resp->setBody(webserver::monitor::Metrics::instance().renderPrometheusText());
}

void HttpServer::handleLogin(const HttpRequest &req, HttpResponse *resp) const
{
    resp->setContentType("text/html; charset=utf-8");
#if !WEBSERVER_WITH_MYSQLX
    resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
    resp->setBody("DB backend not built");
    return;
#else
    if (!db_pool_)
    {
        webserver::monitor::Logger::error("login failed: db not configured");
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("DB not configured");
        return;
    }

    const auto form = parseFormUrlEncoded(req.body());

    const auto it_user = form.find("user");
    const auto it_password = form.find("password");
    const std::string user = it_user == form.end() ? "" : it_user->second;
    const std::string password = it_password == form.end() ? "" : it_password->second;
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
            serveStaticFile(copy, resp, nullptr);
            return;
        }
        const auto row = result.fetchOne();
        const std::string stored = row[0].get<std::string>();
        if (stored == password)
        {
            webserver::monitor::Logger::info("login success: " + user);
            const std::string sid = issueSession(user);
            resp->addHeader("Set-Cookie", "ws_session=" + sid + "; Path=/; HttpOnly; SameSite=Lax");
            HttpRequest copy = req;
            copy.setPath("/welcome.html");
            serveStaticFile(copy, resp, nullptr);
            return;
        }
        HttpRequest copy = req;
        webserver::monitor::Logger::warn("login failed: wrong password");
        copy.setPath("/logError.html");
        serveStaticFile(copy, resp, nullptr);
        return;
    }
    catch (const std::exception &)
    {
        webserver::monitor::Logger::error("login failed: internal exception");
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("Internal Server Error");
        return;
    }
#endif
}

void HttpServer::handleRegister(const HttpRequest &req, HttpResponse *resp) const
{
    resp->setContentType("text/html; charset=utf-8");
#if !WEBSERVER_WITH_MYSQLX
    resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
    resp->setBody("DB backend not built");
    return;
#else
    if (!db_pool_)
    {
        webserver::monitor::Logger::error("register failed: db not configured");
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("DB not configured");
        return;
    }

    const auto form = parseFormUrlEncoded(req.body());

    const auto it_user = form.find("user");
    const auto it_password = form.find("password");
    const std::string user = it_user == form.end() ? "" : it_user->second;
    const std::string password = it_password == form.end() ? "" : it_password->second;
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
            serveStaticFile(copy, resp, nullptr);
            return;
        }

        conn->session().sql("INSERT INTO user(username, passwd) VALUES(?, ?)").bind(user, password).execute();
        webserver::monitor::Logger::info("register success: " + user);
        HttpRequest copy = req;
        copy.setPath("/log.html");
        serveStaticFile(copy, resp, nullptr);
        return;
    }
    catch (const std::exception &)
    {
        webserver::monitor::Logger::error("register failed: internal exception");
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setBody("Internal Server Error");
        return;
    }
#endif
}

void HttpServer::handleDownload(const HttpRequest &req, HttpResponse *resp) const
{
    const std::string name = queryParam(req.path(), "name");
    if (name.empty() || download_whitelist_.find(name) == download_whitelist_.end())
    {
        resp->setStatusCode(HttpResponse::StatusCode::k404NotFound);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Not Found");
        return;
    }
    const std::filesystem::path full = std::filesystem::path(doc_root_) / "downloads" / name;
    std::ifstream ifs(full, std::ios::binary);
    if (!ifs)
    {
        resp->setStatusCode(HttpResponse::StatusCode::k404NotFound);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Not Found");
        return;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    resp->setStatusCode(HttpResponse::StatusCode::k200Ok);
    resp->setContentType(contentTypeByExtension(full));
    resp->addHeader("Content-Disposition", "attachment; filename=\"" + name + "\"");
    resp->setBody(oss.str());
}

void HttpServer::handleUploadText(const HttpRequest &req, HttpResponse *resp) const
{
    constexpr size_t kMaxUploadBytes = 1024 * 1024;
    if (req.body().size() > kMaxUploadBytes)
    {
        resp->setStatusCode(HttpResponse::StatusCode::k400BadRequest);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("File too large");
        return;
    }
    const auto form = parseFormUrlEncoded(req.body());
    auto it_name = form.find("filename");
    auto it_content = form.find("content");
    if (it_name == form.end() || it_content == form.end())
    {
        resp->setStatusCode(HttpResponse::StatusCode::k400BadRequest);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Missing filename or content");
        return;
    }
    const std::string filename = it_name->second;
    if (!validUploadFilename(filename))
    {
        resp->setStatusCode(HttpResponse::StatusCode::k400BadRequest);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Invalid filename");
        return;
    }
    const std::filesystem::path upload_dir = std::filesystem::path(doc_root_) / "uploads";
    std::error_code ec;
    std::filesystem::create_directories(upload_dir, ec);
    if (ec)
    {
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Create upload dir failed");
        return;
    }
    const std::filesystem::path full = upload_dir / filename;
    std::ofstream ofs(full, std::ios::binary | std::ios::trunc);
    if (!ofs)
    {
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Write file failed");
        return;
    }
    ofs << it_content->second;
    ofs.close();

    resp->setStatusCode(HttpResponse::StatusCode::k200Ok);
    resp->setContentType("text/html; charset=utf-8");
    resp->setBody("<!doctype html><html><body><h3>Upload success</h3><p>File: " + filename +
                  "</p><p><a href=\"/uploads/" + filename + "\">Open uploaded file</a></p><p><a href=\"/uploads-list\">View uploaded files</a></p><p><a href=\"/welcome.html\">Back</a></p></body></html>");
}

void HttpServer::handleUploadsList(HttpResponse *resp) const
{
    const std::filesystem::path upload_dir = std::filesystem::path(doc_root_) / "uploads";
    std::error_code ec;
    std::filesystem::create_directories(upload_dir, ec);
    if (ec)
    {
        resp->setStatusCode(HttpResponse::StatusCode::k500InternalServerError);
        resp->setContentType("text/plain; charset=utf-8");
        resp->setBody("Open uploads dir failed");
        return;
    }
    std::vector<std::string> files;
    for (const auto &entry : std::filesystem::directory_iterator(upload_dir, ec))
    {
        if (ec)
        {
            break;
        }
        if (!entry.is_regular_file())
        {
            continue;
        }
        files.push_back(entry.path().filename().string());
    }
    std::sort(files.begin(), files.end());

    std::ostringstream html;
    html << "<!doctype html><html><head><meta charset=\"UTF-8\"><title>Uploaded Files</title></head><body>";
    html << "<h3>Uploaded Files</h3>";
    if (files.empty())
    {
        html << "<p>No uploaded files.</p>";
    }
    else
    {
        html << "<ul>";
        for (const auto &name : files)
        {
            html << "<li><a href=\"/uploads/" << name << "\">" << name << "</a></li>";
        }
        html << "</ul>";
    }
    html << "<p><a href=\"/welcome.html\">Back</a></p></body></html>";
    resp->setStatusCode(HttpResponse::StatusCode::k200Ok);
    resp->setContentType("text/html; charset=utf-8");
    resp->setBody(html.str());
}

bool HttpServer::isPublicPath(const HttpRequest &req) const
{
    const std::string path = pathWithoutQuery(req.path());
    if (metrics_enabled_ && path == metrics_path_)
    {
        return true;
    }
    if (req.method() == HttpRequest::Method::kGet || req.method() == HttpRequest::Method::kHead)
    {
        const std::string ext = toLower(std::filesystem::path(path).extension().string());
        if (ext == ".css" || ext == ".js" || ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".gif" || ext == ".ico" || ext == ".mp4")
        {
            return true;
        }
    }
    return path == "/" || path == "/simple_index.html" || path == "/simple_login.html" || path == "/simple_register.html" ||
           path == "/2CGISQL.cgi" || path == "/3CGISQL.cgi" || path == "/echo" || path == "/simple_style.css" || path == "/favicon.ico" ||
           path == "/registerError.html" || path == "/logError.html" || path == "/judge.html" || path == "/0" || path == "/1" ||
           path == "/log.html" || path == "/register.html";
}

bool HttpServer::hasValidSession(const HttpRequest &req) const
{
    const std::string sid = cookieValue(req, "ws_session");
    if (sid.empty())
    {
        return false;
    }
    std::lock_guard<std::mutex> lock(sessions_mu_);
    return sessions_.find(sid) != sessions_.end();
}

std::string HttpServer::issueSession(const std::string &username) const
{
    static thread_local std::mt19937_64 rng(std::random_device{}());
    std::uniform_int_distribution<uint64_t> dist;
    const uint64_t a = dist(rng);
    const uint64_t b = dist(rng);
    std::ostringstream oss;
    oss << std::hex << a << b;
    const std::string sid = oss.str();
    std::lock_guard<std::mutex> lock(sessions_mu_);
    sessions_[sid] = username;
    return sid;
}

void HttpServer::refreshIdleTimer(const std::string &conn_name)
{
    std::lock_guard<std::mutex> lock(timer_mu_);
    auto it = conn_timers_.find(conn_name);
    if (it != conn_timers_.end())
    {
        timer_wheel_.cancel_timer(it->second);
    }
    conn_timers_[conn_name] = timer_wheel_.add_timer(
        idle_timeout_ms_,
        [this, conn_name]()
        { onIdleTimeout(conn_name); });
}

void HttpServer::onIdleTimeout(std::string conn_name)
{
    loop_->queueInLoop(
        [this, conn_name = std::move(conn_name)]()
        {
            auto it = connections_.find(conn_name);
            if (it == connections_.end())
            {
                return;
            }
            webserver::monitor::Logger::info("idle timeout close: " + conn_name);
            it->second->forceClose();
        });
}

} // namespace webserver::http
