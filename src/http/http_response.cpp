#include "http/http_response.h"

#include <sstream>

namespace webserver::http
{

void HttpResponse::addHeader(std::string key, std::string value)
{
    if (!key.empty())
    {
        headers_[std::move(key)] = std::move(value);
    }
}

void HttpResponse::setContentType(const std::string &type)
{
    addHeader("Content-Type", type);
}

void HttpResponse::setBody(std::string body)
{
    body_ = std::move(body);
}

std::string HttpResponse::toString() const
{
    std::ostringstream oss;
    oss << "HTTP/1.1 " << static_cast<int>(status_code_) << " " << statusMessage(status_code_) << "\r\n";

    if (close_connection_)
    {
        oss << "Connection: close\r\n";
    }
    else
    {
        oss << "Connection: keep-alive\r\n";
    }

    oss << "Content-Length: " << body_.size() << "\r\n";
    for (const auto &kv : headers_)
    {
        if (kv.first == "Content-Length" || kv.first == "Connection")
        {
            continue;
        }
        oss << kv.first << ": " << kv.second << "\r\n";
    }
    oss << "\r\n";
    oss << body_;
    return oss.str();
}

const char *HttpResponse::statusMessage(const StatusCode code)
{
    switch (code)
    {
    case StatusCode::k200Ok:
        return "OK";
    case StatusCode::k400BadRequest:
        return "Bad Request";
    case StatusCode::k404NotFound:
        return "Not Found";
    case StatusCode::k405MethodNotAllowed:
        return "Method Not Allowed";
    case StatusCode::k500InternalServerError:
        return "Internal Server Error";
    default:
        return "Unknown";
    }
}

} // namespace webserver::http
