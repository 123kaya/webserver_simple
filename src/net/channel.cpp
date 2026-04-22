#include "net/channel.h"

#include "net/event_loop.h"

namespace webserver::net
{

Channel::Channel(EventLoop *loop, const int fd) : loop_(loop), fd_(fd) {}

void Channel::handleEvent() const
{
    if ((revents_ & EPOLLHUP) && !(revents_ & EPOLLIN))
    {
        if (closeCallback_)
        {
            closeCallback_();
        }
    }

    if (revents_ & EPOLLERR)
    {
        if (errorCallback_)
        {
            errorCallback_();
        }
    }

    if (revents_ & (EPOLLIN | EPOLLPRI | EPOLLRDHUP))
    {
        if (readCallback_)
        {
            readCallback_();
        }
    }

    if (revents_ & EPOLLOUT)
    {
        if (writeCallback_)
        {
            writeCallback_();
        }
    }
}

void Channel::enableReading()
{
    events_ |= kReadEvent;
    update();
}

void Channel::disableReading()
{
    events_ &= ~kReadEvent;
    update();
}

void Channel::enableWriting()
{
    events_ |= kWriteEvent;
    update();
}

void Channel::disableWriting()
{
    events_ &= ~kWriteEvent;
    update();
}

void Channel::disableAll()
{
    events_ = kNoneEvent;
    update();
}

void Channel::rearm()
{
    if (one_shot_ && !isNoneEvent())
    {
        update();
    }
}

void Channel::update()
{
    if (loop_ != nullptr)
    {
        loop_->updateChannel(this);
    }
}

} // namespace webserver::net
