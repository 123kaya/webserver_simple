#ifndef WEBSERVER_NET_EPOLLER_H
#define WEBSERVER_NET_EPOLLER_H

#include <sys/epoll.h>

#include <vector>

#include "common/noncopyable.h"

namespace webserver::net
{

class Epoller final : public webserver::common::noncopyable
{
  public:
    explicit Epoller(int max_events = 1024);
    ~Epoller() noexcept;

    bool addFd(int fd, uint32_t events) const;
    bool modFd(int fd, uint32_t events) const;
    bool delFd(int fd) const;

    int wait(int timeout_ms);

    const epoll_event *events() const { return events_.data(); }
    int size() const { return static_cast<int>(events_.size()); }

  private:
    int epollfd_{-1};
    std::vector<epoll_event> events_;
};

} // namespace webserver::net

#endif // WEBSERVER_NET_EPOLLER_H
