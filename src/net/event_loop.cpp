#include "net/event_loop.h"

#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

#include "net/channel.h"

namespace webserver::net
{

EventLoop::EventLoop() : threadId_(std::this_thread::get_id()) {}

void EventLoop::loop()
{
    assertInLoopThread();
    looping_.store(true, std::memory_order_release);
    quit_.store(false, std::memory_order_release);

    while (!quit_.load(std::memory_order_acquire))
    {
        const int num_events = epoller_.wait(1000);
        if (num_events < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            throw std::runtime_error(std::string("epoll_wait failed: ") + std::strerror(errno));
        }

        for (int i = 0; i < num_events; ++i)
        {
            const int fd = epoller_.events()[i].data.fd;
            auto it = channels_.find(fd);
            if (it == channels_.end())
            {
                continue;
            }
            Channel *channel = it->second;
            channel->setRevents(epoller_.events()[i].events);
            channel->handleEvent();
        }
    }
    looping_.store(false, std::memory_order_release);
}

void EventLoop::quit()
{
    quit_.store(true, std::memory_order_release);
}

void EventLoop::updateChannel(Channel *channel)
{
    assertInLoopThread();
    const int fd = channel->fd();
    const auto it = channels_.find(fd);

    if (channel->isNoneEvent())
    {
        if (it != channels_.end())
        {
            epoller_.delFd(fd);
            channels_.erase(it);
        }
        return;
    }

    if (it == channels_.end())
    {
        if (!epoller_.addFd(fd, channel->events()))
        {
            throw std::runtime_error(std::string("epoll add failed: ") + std::strerror(errno));
        }
        channels_[fd] = channel;
        return;
    }

    if (!epoller_.modFd(fd, channel->events()))
    {
        throw std::runtime_error(std::string("epoll mod failed: ") + std::strerror(errno));
    }
}

void EventLoop::removeChannel(Channel *channel)
{
    assertInLoopThread();
    const int fd = channel->fd();
    const auto it = channels_.find(fd);
    if (it != channels_.end())
    {
        epoller_.delFd(fd);
        channels_.erase(it);
    }
}

bool EventLoop::hasChannel(const Channel *channel) const
{
    const auto it = channels_.find(channel->fd());
    return it != channels_.end() && it->second == channel;
}

void EventLoop::assertInLoopThread() const
{
    if (!isInLoopThread())
    {
        abortNotInLoopThread();
    }
}

bool EventLoop::isInLoopThread() const
{
    return threadId_ == std::this_thread::get_id();
}

void EventLoop::abortNotInLoopThread() const
{
    throw std::runtime_error("EventLoop used from non-owner thread");
}

} // namespace webserver::net
