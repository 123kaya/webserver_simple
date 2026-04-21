#include "net/epoller.h"

#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

namespace webserver::net
{

Epoller::Epoller(const int max_events) : events_(max_events > 0 ? max_events : 1024)
{
    epollfd_ = ::epoll_create1(EPOLL_CLOEXEC);
    if (epollfd_ < 0)
    {
        throw std::runtime_error(std::string("epoll_create1 failed: ") + std::strerror(errno));
    }
}

Epoller::~Epoller() noexcept
{
    if (epollfd_ >= 0)
    {
        ::close(epollfd_);
    }
}

bool Epoller::addFd(const int fd, const uint32_t events) const
{
    epoll_event ev {};
    ev.events = events;
    ev.data.fd = fd;
    return ::epoll_ctl(epollfd_, EPOLL_CTL_ADD, fd, &ev) == 0;
}

bool Epoller::modFd(const int fd, const uint32_t events) const
{
    epoll_event ev {};
    ev.events = events;
    ev.data.fd = fd;
    return ::epoll_ctl(epollfd_, EPOLL_CTL_MOD, fd, &ev) == 0;
}

bool Epoller::delFd(const int fd) const
{
    return ::epoll_ctl(epollfd_, EPOLL_CTL_DEL, fd, nullptr) == 0;
}

int Epoller::wait(const int timeout_ms)
{
    return ::epoll_wait(epollfd_, events_.data(), static_cast<int>(events_.size()), timeout_ms);
}

} // namespace webserver::net
