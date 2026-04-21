#ifndef WEBSERVER_HTTP_HTTP_REQUEST_H
#define WEBSERVER_HTTP_HTTP_REQUEST_H

#include <cstddef>
#include <string>
#include <unordered_map>

namespace webserver::http
{

class HttpRequest
{
  public:
    enum class Method
    {
        kGet,
        kPost,
        kHead,
        kPut,
        kDelete,
        kUnknown
    };

    void setMethod(const std::string &m);
    Method method() const { return method_; }

    void setPath(std::string path) { path_ = std::move(path); }
    const std::string &path() const { return path_; }

    void setVersion(std::string v) { version_ = std::move(v); }
    const std::string &version() const { return version_; }

    void addHeader(std::string key, std::string value);
    const std::string &getHeader(const std::string &key) const;
    const std::unordered_map<std::string, std::string> &headers() const { return headers_; }

    void setBody(std::string body) { body_ = std::move(body); }
    const std::string &body() const { return body_; }

    bool keepAlive() const;
    size_t contentLength() const;

    void reset();

  private:
    static std::string trim(std::string s);
    static std::string toLower(std::string s);

    Method method_{Method::kUnknown};
    std::string path_;
    std::string version_;
    std::unordered_map<std::string, std::string> headers_;
    std::string body_;
};

} // namespace webserver::http

#endif // WEBSERVER_HTTP_HTTP_REQUEST_H
