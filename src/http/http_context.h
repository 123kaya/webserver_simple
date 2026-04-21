#ifndef WEBSERVER_HTTP_HTTP_CONTEXT_H
#define WEBSERVER_HTTP_HTTP_CONTEXT_H

#include <string>

#include "http/http_request.h"

namespace webserver::net
{
class Buffer;
}

namespace webserver::http
{

class HttpContext
{
  public:
    enum class ParseState
    {
        kExpectRequestLine,
        kExpectHeaders,
        kExpectBody,
        kGotAll
    };

    bool parseRequest(webserver::net::Buffer *buffer);
    bool gotAll() const { return state_ == ParseState::kGotAll; }
    void reset();

    HttpRequest &request() { return request_; }
    const HttpRequest &request() const { return request_; }

  private:
    static const char *findCRLF(const char *data, size_t len);
    static bool parseRequestLine(const std::string &line, HttpRequest *req);

    ParseState state_{ParseState::kExpectRequestLine};
    HttpRequest request_;
    size_t content_length_{0};
};

} // namespace webserver::http

#endif // WEBSERVER_HTTP_HTTP_CONTEXT_H
