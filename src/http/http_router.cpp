#include "http/http_router.h"

namespace webserver::http
{

void HttpRouter::addRoute(const std::string &path, Handler handler)
{
    routes_[path] = std::move(handler);
}

HttpRouter::Handler HttpRouter::find(const std::string &path) const
{
    const auto it = routes_.find(path);
    if (it == routes_.end())
    {
        return Handler();
    }
    return it->second;
}

} // namespace webserver::http
