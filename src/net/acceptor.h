#ifndef WEBSERVER_NET_ACCEPTOR_H
#define WEBSERVER_NET_ACCEPTOR_H

#include <netinet/in.h>

#include <functional>
#include <memory>
#include <string>

#include "common/noncopyable.h"
#include "net/channel.h"
#include "net/socket.h"

namespace webserver::net
{

class EventLoop;

class Acceptor final : public webserver::common::noncopyable
{
  public:
    using NewConnectionCallback = std::function<void(int sockfd, const sockaddr_in &)>;

    Acceptor(EventLoop *loop, const std::string &listen_ip, uint16_t listen_port, bool reuse_port = true);

    void setNewConnectionCallback(NewConnectionCallback cb) { newConnectionCallback_ = std::move(cb); }

    void listen();
    void stop();
    bool listening() const { return listening_; }

  private:
    void handleRead() const;

    EventLoop *loop_{nullptr};
    Socket accept_socket_;
    std::shared_ptr<Channel> accept_channel_;
    NewConnectionCallback newConnectionCallback_;
    bool listening_{false};
};

} // namespace webserver::net

#endif // WEBSERVER_NET_ACCEPTOR_H
