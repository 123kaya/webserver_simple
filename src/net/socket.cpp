#include "net/socket.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

namespace webserver::net
{

namespace
{
void setSockOpt(int fd, int level, int optname, int value)
{
    if (::setsockopt(fd, level, optname, &value, static_cast<socklen_t>(sizeof(value))) < 0)
    {
        throw std::runtime_error(std::string("setsockopt failed: ") + std::strerror(errno));
    }
}
} // namespace

Socket::Socket() : fd_(createNonblocking()) {}

Socket::Socket(const int fd) : fd_(fd)
{
    if (fd_ < 0)
    {
        throw std::invalid_argument("Socket fd must be non-negative");
    }
}

Socket::~Socket() noexcept
{
    close();
}

void Socket::close() noexcept
{
    if (fd_ >= 0)
    {
        ::close(fd_);
        fd_ = -1;
    }
}

void Socket::bindAddress(const std::string &ip, const uint16_t port) const
{
    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (::inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) <= 0)
    {
        throw std::runtime_error("inet_pton failed for ip: " + ip);
    }

    if (::bind(fd_, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)) < 0)
    {
        throw std::runtime_error(std::string("bind failed: ") + std::strerror(errno));
    }
}

void Socket::listen(const int backlog) const
{
    if (::listen(fd_, backlog) < 0)
    {
        throw std::runtime_error(std::string("listen failed: ") + std::strerror(errno));
    }
}

int Socket::accept(sockaddr_in *peeraddr) const
{
    sockaddr_in addr {};
    socklen_t len = sizeof(addr);
#ifdef SOCK_NONBLOCK
    const int connfd = ::accept4(fd_, reinterpret_cast<sockaddr *>(&addr), &len, SOCK_NONBLOCK | SOCK_CLOEXEC);
#else
    const int connfd = ::accept(fd_, reinterpret_cast<sockaddr *>(&addr), &len);
    if (connfd >= 0)
    {
        ::fcntl(connfd, F_SETFL, ::fcntl(connfd, F_GETFL, 0) | O_NONBLOCK);
    }
#endif

    if (connfd >= 0 && peeraddr != nullptr)
    {
        *peeraddr = addr;
    }
    return connfd;
}

void Socket::shutdownWrite() const
{
    if (::shutdown(fd_, SHUT_WR) < 0 && errno != ENOTCONN)
    {
        throw std::runtime_error(std::string("shutdown write failed: ") + std::strerror(errno));
    }
}

void Socket::setReuseAddr(const bool on) const
{
    setSockOpt(fd_, SOL_SOCKET, SO_REUSEADDR, on ? 1 : 0);
}

void Socket::setReusePort(const bool on) const
{
#ifdef SO_REUSEPORT
    setSockOpt(fd_, SOL_SOCKET, SO_REUSEPORT, on ? 1 : 0);
#else
    (void)on;
#endif
}

void Socket::setKeepAlive(const bool on) const
{
    setSockOpt(fd_, SOL_SOCKET, SO_KEEPALIVE, on ? 1 : 0);
}

void Socket::setTcpNoDelay(const bool on) const
{
    setSockOpt(fd_, IPPROTO_TCP, TCP_NODELAY, on ? 1 : 0);
}

int Socket::createNonblocking()
{
#ifdef SOCK_NONBLOCK
    const int sockfd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_TCP);
#else
    const int sockfd = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#endif
    if (sockfd < 0)
    {
        throw std::runtime_error(std::string("socket creation failed: ") + std::strerror(errno));
    }
#ifndef SOCK_NONBLOCK
    const int flags = ::fcntl(sockfd, F_GETFL, 0);
    if (flags < 0 || ::fcntl(sockfd, F_SETFL, flags | O_NONBLOCK) < 0)
    {
        ::close(sockfd);
        throw std::runtime_error(std::string("set nonblock failed: ") + std::strerror(errno));
    }
#endif
    return sockfd;
}

} // namespace webserver::net
