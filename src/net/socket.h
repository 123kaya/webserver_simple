#ifndef WEBSERVER_NET_SOCKET_H
#define WEBSERVER_NET_SOCKET_H

#include <netinet/in.h>

#include <string>

#include "common/noncopyable.h"

namespace webserver::net
{

class Socket final : public webserver::common::noncopyable
{
  public:
    Socket();
    explicit Socket(int fd);
    ~Socket() noexcept;

    int fd() const noexcept { return fd_; }
    void close() noexcept;

    void bindAddress(const std::string &ip, uint16_t port) const;
    void listen(int backlog = SOMAXCONN) const;
    int accept(sockaddr_in *peeraddr) const;
    void shutdownWrite() const;

    void setReuseAddr(bool on) const;
    void setReusePort(bool on) const;
    void setKeepAlive(bool on) const;
    void setTcpNoDelay(bool on) const;

    static int createNonblocking();

  private:
    int fd_{-1};
};

} // namespace webserver::net

#endif // WEBSERVER_NET_SOCKET_H
