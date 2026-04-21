#ifndef WEBSERVER_HTTP_HTTP_SERVER_H
#define WEBSERVER_HTTP_HTTP_SERVER_H

#include <netinet/in.h>

#include <memory>
#include <string>
#include <unordered_map>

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
    HttpServer(webserver::net::EventLoop *loop, const std::string &ip, uint16_t port, std::string doc_root);
    void setDbPool(std::shared_ptr<webserver::storage::DbPool> pool) { db_pool_ = std::move(pool); }

    void start();

    HttpRouter &router() { return router_; }
    const std::string &docRoot() const { return doc_root_; }

  private:
    void onNewConnection(int sockfd, const sockaddr_in &peeraddr);
    void onMessage(const std::shared_ptr<webserver::net::TcpConnection> &conn, webserver::net::Buffer *buffer);
    void onClose(const std::shared_ptr<webserver::net::TcpConnection> &conn);

    void defaultHandler(const HttpRequest &req, HttpResponse *resp) const;
    void serveStaticFile(const HttpRequest &req, HttpResponse *resp) const;
    void serveMetrics(HttpResponse *resp) const;
    void handleLogin(const HttpRequest &req, HttpResponse *resp);
    void handleRegister(const HttpRequest &req, HttpResponse *resp);

    webserver::net::EventLoop *loop_{nullptr};
    webserver::net::Acceptor acceptor_;
    HttpRouter router_;
    std::string doc_root_;

    int conn_id_{0};
    std::unordered_map<std::string, std::shared_ptr<webserver::net::TcpConnection>> connections_;
    std::unordered_map<std::string, HttpContext> contexts_;
    std::shared_ptr<webserver::storage::DbPool> db_pool_;
};

} // namespace webserver::http

#endif // WEBSERVER_HTTP_HTTP_SERVER_H
