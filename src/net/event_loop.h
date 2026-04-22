#ifndef WEBSERVER_NET_EVENT_LOOP_H
#define WEBSERVER_NET_EVENT_LOOP_H

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include "common/noncopyable.h"
#include "net/epoller.h"

namespace webserver::net
{

class Channel;

class EventLoop final : public webserver::common::noncopyable
{
  public:
    EventLoop();
    ~EventLoop() noexcept;

    void loop();
    void quit();

    void updateChannel(Channel *channel);
    void removeChannel(Channel *channel);
    bool hasChannel(const Channel *channel) const;
    void runInLoop(std::function<void()> fn);
    void queueInLoop(std::function<void()> fn);

    void assertInLoopThread() const;
    bool isInLoopThread() const;

  private:
    void wakeup();
    void handleWakeupRead();
    void doPendingFunctors();
    void abortNotInLoopThread() const;

    std::atomic<bool> looping_{false};
    std::atomic<bool> quit_{false};
    const std::thread::id threadId_;
    Epoller epoller_;
    std::unordered_map<int, Channel *> channels_;
    int wakeup_fd_{-1};
    std::unique_ptr<Channel> wakeup_channel_;
    std::mutex pending_mutex_;
    std::vector<std::function<void()>> pending_functors_;
    std::atomic<bool> calling_pending_functors_{false};
};

} // namespace webserver::net

#endif // WEBSERVER_NET_EVENT_LOOP_H
