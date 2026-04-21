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
    uint32_t events() const { return events_; }
    uint32_t revents() const { return revents_; }
    void setRevents(uint32_t revents) { revents_ = revents; }

    bool isNoneEvent() const { return events_ == kNoneEvent; }
    bool isWriting() const { return (events_ & kWriteEvent) != 0; }

    void enableReading();
    void disableReading();
    void enableWriting();
    void disableWriting();
    void disableAll();

  private:
    void update();

    static constexpr uint32_t kNoneEvent = 0;
    static constexpr uint32_t kReadEvent = EPOLLIN | EPOLLPRI | EPOLLRDHUP;
    static constexpr uint32_t kWriteEvent = EPOLLOUT;

    EventLoop *loop_{nullptr};
    int fd_{-1};
    uint32_t events_{kNoneEvent};
    uint32_t revents_{kNoneEvent};

    EventCallback readCallback_;
    EventCallback writeCallback_;
    EventCallback closeCallback_;
    EventCallback errorCallback_;
};

} // namespace webserver::net

#endif // WEBSERVER_NET_CHANNEL_H
