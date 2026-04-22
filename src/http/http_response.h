#ifndef WEBSERVER_HTTP_HTTP_RESPONSE_H
#define WEBSERVER_HTTP_HTTP_RESPONSE_H

#include <string>
#include <unordered_map>

namespace webserver::http
{

class HttpResponse
{
  public:
    enum class StatusCode
    {
        k200Ok = 200,
        k400BadRequest = 400,
        k404NotFound = 404,
        k405MethodNotAllowed = 405,
        k500InternalServerError = 500,
        k503ServiceUnavailable = 503
    };

    void setStatusCode(StatusCode code) { status_code_ = code; }
    StatusCode statusCode() const { return status_code_; }

    void setCloseConnection(bool on) { close_connection_ = on; }
    bool closeConnection() const { return close_connection_; }

    void addHeader(std::string key, std::string value);
    void setContentType(const std::string &type);
    void setContentLength(size_t n) { content_length_override_ = n; has_content_length_override_ = true; }
    void setBody(std::string body);

    std::string toString() const;

  private:
    static const char *statusMessage(StatusCode code);

    StatusCode status_code_{StatusCode::k200Ok};
    bool close_connection_{false};
    std::unordered_map<std::string, std::string> headers_;
    std::string body_;
    bool has_content_length_override_{false};
    size_t content_length_override_{0};
};

} // namespace webserver::http

#endif // WEBSERVER_HTTP_HTTP_RESPONSE_H
