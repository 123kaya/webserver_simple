#ifndef WEBSERVER_HTTP_HTTP_ROUTER_H
#define WEBSERVER_HTTP_HTTP_ROUTER_H

#include <functional>
#include <string>
#include <unordered_map>

#include "http/http_request.h"
#include "http/http_response.h"

namespace webserver::http
{

class HttpRouter
{
  public:
    using Handler = std::function<void(const HttpRequest &, HttpResponse *)>;

    void addRoute(const std::string &path, Handler handler);
    Handler find(const std::string &path) const;

  private:
    std::unordered_map<std::string, Handler> routes_;
};

} // namespace webserver::http

#endif // WEBSERVER_HTTP_HTTP_ROUTER_H
