#ifndef WEBSERVER_NET_CHANNEL_H
#define WEBSERVER_NET_CHANNEL_H

#include <sys/epoll.h>

#include <functional>

#include "common/noncopyable.h"

namespace webserver::net
{

class EventLoop;

class Channel final : public webserver::common::noncopyable
{
  public:
    using EventCallback = std::function<void()>;

    Channel(EventLoop *loop, int fd);

    void handleEvent() const;

    void setReadCallback(EventCallback cb) { readCallback_ = std::move(cb); }
    void setWriteCallback(EventCallback cb) { writeCallback_ = std::move(cb); }
    void setCloseCallback(EventCallback cb) { closeCallback_ = std::move(cb); }
    void setErrorCallback(EventCallback cb) { errorCallback_ = std::move(cb); }

    int fd() const { return fd_; }
    uint32_t events() const
    {
        uint32_t ev = events_;
        if (edge_triggered_)
        {
            ev |= EPOLLET;
        }
        if (one_shot_)
        {
            ev |= EPOLLONESHOT;
        }
        return ev;
    }
    uint32_t revents() const { return revents_; }
    void setRevents(uint32_t revents) { revents_ = revents; }
    void setEdgeTriggered(bool on)
    {
        edge_triggered_ = on;
        if (!isNoneEvent())
        {
            update();
        }
    }
    void setOneShot(bool on)
    {
        one_shot_ = on;
        if (!isNoneEvent())
        {
            update();
        }
    }

    bool isNoneEvent() const { return events_ == kNoneEvent; }
    bool isWriting() const { return (events_ & kWriteEvent) != 0; }

    void enableReading();
    void disableReading();
    void enableWriting();
    void disableWriting();
    void disableAll();
    void rearm();

  private:
    void update();

    static constexpr uint32_t kNoneEvent = 0;
    static constexpr uint32_t kReadEvent = EPOLLIN | EPOLLPRI | EPOLLRDHUP;
    static constexpr uint32_t kWriteEvent = EPOLLOUT;

    EventLoop *loop_{nullptr};
    int fd_{-1};
    uint32_t events_{kNoneEvent};
    uint32_t revents_{kNoneEvent};
    bool edge_triggered_{false};
    bool one_shot_{false};

    EventCallback readCallback_;
    EventCallback writeCallback_;
    EventCallback closeCallback_;
    EventCallback errorCallback_;
};

} // namespace webserver::net

#endif // WEBSERVER_NET_CHANNEL_H
