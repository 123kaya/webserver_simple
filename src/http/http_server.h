#ifndef WEBSERVER_HTTP_HTTP_SERVER_H
#define WEBSERVER_HTTP_HTTP_SERVER_H

#include <netinet/in.h>

#include <cstdint>
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>

#include "common/timer_wheel.h"
#include "common/thread_pool.h"
#include "http/http_context.h"
#include "http/http_router.h"
#include "net/acceptor.h"
#include "net/event_loop.h"
#include "net/tcp_connection.h"
#include "storage/db_pool.h"

namespace webserver::http
{

class HttpServer
{
  public:
    HttpServer(webserver::net::EventLoop *loop, const std::string &ip, uint16_t port, std::string doc_root,
               bool conn_edge_triggered = true, bool metrics_enabled = true, std::string metrics_path = "/metrics");
    ~HttpServer();
    void setDbPool(std::shared_ptr<webserver::storage::DbPool> pool) { db_pool_ = std::move(pool); }
    void setThreadPool(std::shared_ptr<webserver::common::ThreadPool> pool) { thread_pool_ = std::move(pool); }

    void start();
    void stop();

    HttpRouter &router() { return router_; }
    const std::string &docRoot() const { return doc_root_; }

  private:
    void onNewConnection(int sockfd, const sockaddr_in &peeraddr);
    void onMessage(const std::shared_ptr<webserver::net::TcpConnection> &conn, webserver::net::Buffer *buffer);
    void onClose(const std::shared_ptr<webserver::net::TcpConnection> &conn);
    void processRequestTask(std::string conn_name, uint64_t seq, HttpRequest req, bool close_connection);
    void onBusinessResultInLoop(std::string conn_name, uint64_t seq, std::string response, bool close_connection,
                                std::string file_path);
    struct BusinessResult
    {
        std::string raw;
        bool close_connection{false};
        std::string file_path;
    };
    BusinessResult processRequestBusiness(const HttpRequest &req, bool close_connection) const;

    void defaultHandler(const HttpRequest &req, HttpResponse *resp, std::string *file_path) const;
    void serveStaticFile(const HttpRequest &req, HttpResponse *resp, std::string *file_path) const;
    void serveMetrics(HttpResponse *resp) const;
    void handleLogin(const HttpRequest &req, HttpResponse *resp) const;
    void handleRegister(const HttpRequest &req, HttpResponse *resp) const;
    void handleDownload(const HttpRequest &req, HttpResponse *resp) const;
    void handleUploadText(const HttpRequest &req, HttpResponse *resp) const;
    void handleUploadsList(HttpResponse *resp) const;

    bool isPublicPath(const HttpRequest &req) const;
    bool hasValidSession(const HttpRequest &req) const;
    std::string issueSession(const std::string &username) const;
    void refreshIdleTimer(const std::string &conn_name);
    void onIdleTimeout(std::string conn_name);

    struct ResponseEnvelope
    {
        std::string raw;
        bool close_connection{false};
        std::string file_path;
    };

    struct ConnectionTaskState
    {
        uint64_t next_submit_seq{1};
        uint64_t next_send_seq{1};
        std::unordered_map<uint64_t, ResponseEnvelope> pending;
    };

    webserver::net::EventLoop *loop_{nullptr};
    webserver::net::Acceptor acceptor_;
    HttpRouter router_;
    std::string doc_root_;
    bool conn_edge_triggered_{true};
    bool metrics_enabled_{true};
    std::string metrics_path_{"/metrics"};

    int conn_id_{0};
    std::unordered_map<std::string, std::shared_ptr<webserver::net::TcpConnection>> connections_;
    std::unordered_map<std::string, HttpContext> contexts_;
    std::unordered_map<std::string, ConnectionTaskState> task_states_;
    std::shared_ptr<webserver::storage::DbPool> db_pool_;
    std::shared_ptr<webserver::common::ThreadPool> thread_pool_;
    mutable std::mutex sessions_mu_;
    mutable std::unordered_map<std::string, std::string> sessions_;
    std::unordered_set<std::string> download_whitelist_{"example_readme.txt", "example_notes.md"};
    mutable std::mutex timer_mu_;
    webserver::common::TimerWheel timer_wheel_{120, 1000};
    std::unordered_map<std::string, std::shared_ptr<webserver::common::TimerNode>> conn_timers_;
    std::thread timer_thread_;
    std::atomic<bool> timer_running_{false};
    std::mutex timer_sleep_mu_;
    std::condition_variable timer_sleep_cv_;
    std::atomic<bool> stopping_{false};
    size_t idle_timeout_ms_{60000};
};

} // namespace webserver::http

#endif // WEBSERVER_HTTP_HTTP_SERVER_H
