#include "net/event_loop.h"

#include <sys/eventfd.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <utility>

#include "monitor/logger.h"
#include "net/channel.h"

namespace webserver::net
{

EventLoop::EventLoop() : threadId_(std::this_thread::get_id())
{
    wakeup_fd_ = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (wakeup_fd_ < 0)
    {
        throw std::runtime_error(std::string("eventfd failed: ") + std::strerror(errno));
    }

    wakeup_channel_ = std::make_unique<Channel>(this, wakeup_fd_);
    wakeup_channel_->setReadCallback([this]() { handleWakeupRead(); });
    wakeup_channel_->enableReading();
}

EventLoop::~EventLoop() noexcept
{
    if (wakeup_channel_ != nullptr)
    {
        wakeup_channel_->disableAll();
        wakeup_channel_.reset();
    }
    if (wakeup_fd_ >= 0)
    {
        ::close(wakeup_fd_);
        wakeup_fd_ = -1;
    }
}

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
            webserver::monitor::Logger::error(std::string("epoll_wait failed: ") + std::strerror(errno));
            quit_.store(true, std::memory_order_release);
            break;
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
        doPendingFunctors();
    }
    looping_.store(false, std::memory_order_release);
}

void EventLoop::quit()
{
    quit_.store(true, std::memory_order_release);
    if (!isInLoopThread())
    {
        wakeup();
    }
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
            webserver::monitor::Logger::error(std::string("epoll add failed: ") + std::strerror(errno));
            return;
        }
        channels_[fd] = channel;
        return;
    }

    if (!epoller_.modFd(fd, channel->events()))
    {
        webserver::monitor::Logger::error(std::string("epoll mod failed: ") + std::strerror(errno));
        epoller_.delFd(fd);
        channels_.erase(it);
        return;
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

void EventLoop::runInLoop(std::function<void()> fn)
{
    if (isInLoopThread())
    {
        fn();
        return;
    }
    queueInLoop(std::move(fn));
}

void EventLoop::queueInLoop(std::function<void()> fn)
{
    {
        std::lock_guard<std::mutex> lock(pending_mutex_);
        pending_functors_.push_back(std::move(fn));
    }

    if (!isInLoopThread() || calling_pending_functors_.load(std::memory_order_acquire))
    {
        wakeup();
    }
}

void EventLoop::wakeup()
{
    const uint64_t one = 1;
    const ssize_t n = ::write(wakeup_fd_, &one, sizeof(one));
    (void)n;
}

void EventLoop::handleWakeupRead()
{
    uint64_t one = 0;
    const ssize_t n = ::read(wakeup_fd_, &one, sizeof(one));
    (void)n;
}

void EventLoop::doPendingFunctors()
{
    std::vector<std::function<void()>> functors;
    calling_pending_functors_.store(true, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(pending_mutex_);
        functors.swap(pending_functors_);
    }
    for (auto &fn : functors)
    {
        fn();
    }
    calling_pending_functors_.store(false, std::memory_order_release);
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
