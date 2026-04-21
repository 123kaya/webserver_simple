#ifndef WEBSERVER_NET_EVENT_LOOP_H
#define WEBSERVER_NET_EVENT_LOOP_H

#include <atomic>
#include <thread>
#include <unordered_map>

#include "common/noncopyable.h"
#include "net/epoller.h"

namespace webserver::net
{

class Channel;

class EventLoop final : public webserver::common::noncopyable
{
  public:
    EventLoop();

    void loop();
    void quit();

    void updateChannel(Channel *channel);
    void removeChannel(Channel *channel);
    bool hasChannel(const Channel *channel) const;

    void assertInLoopThread() const;
    bool isInLoopThread() const;

  private:
    void abortNotInLoopThread() const;

    std::atomic<bool> looping_{false};
    std::atomic<bool> quit_{false};
    const std::thread::id threadId_;
    Epoller epoller_;
    std::unordered_map<int, Channel *> channels_;
};

} // namespace webserver::net

#endif // WEBSERVER_NET_EVENT_LOOP_H
