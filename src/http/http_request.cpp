#include "http/http_request.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace webserver::http
{

void HttpRequest::setMethod(const std::string &m)
{
    const std::string lm = toLower(m);
    if (lm == "get")
    {
        method_ = Method::kGet;
    }
    else if (lm == "post")
    {
        method_ = Method::kPost;
    }
    else if (lm == "head")
    {
        method_ = Method::kHead;
    }
    else if (lm == "put")
    {
        method_ = Method::kPut;
    }
    else if (lm == "delete")
    {
        method_ = Method::kDelete;
    }
    else
    {
        method_ = Method::kUnknown;
    }
}

void HttpRequest::addHeader(std::string key, std::string value)
{
    key = toLower(trim(std::move(key)));
    value = trim(std::move(value));
    if (!key.empty())
    {
        headers_[std::move(key)] = std::move(value);
    }
}

const std::string &HttpRequest::getHeader(const std::string &key) const
{
    static const std::string empty;
    const auto it = headers_.find(toLower(key));
    if (it == headers_.end())
    {
        return empty;
    }
    return it->second;
}

bool HttpRequest::keepAlive() const
{
    const std::string connection = toLower(getHeader("connection"));
    if (version_ == "HTTP/1.1")
    {
        return connection != "close";
    }
    if (version_ == "HTTP/1.0")
    {
        return connection == "keep-alive";
    }
    return false;
}

size_t HttpRequest::contentLength() const
{
    const std::string v = getHeader("content-length");
    if (v.empty())
    {
        return 0;
    }
    const long n = std::strtol(v.c_str(), nullptr, 10);
    if (n <= 0)
    {
        return 0;
    }
    return static_cast<size_t>(n);
}

void HttpRequest::reset()
{
    method_ = Method::kUnknown;
    path_.clear();
    version_.clear();
    headers_.clear();
    body_.clear();
}

std::string HttpRequest::trim(std::string s)
{
    auto not_space = [](unsigned char ch) { return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

std::string HttpRequest::toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

} // namespace webserver::http
