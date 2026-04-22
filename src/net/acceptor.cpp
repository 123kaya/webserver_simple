#include "net/acceptor.h"

#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

#include "monitor/logger.h"
#include "net/event_loop.h"

namespace webserver::net
{

Acceptor::Acceptor(EventLoop *loop, const std::string &listen_ip, const uint16_t listen_port, const bool reuse_port)
    : loop_(loop), accept_socket_(), accept_channel_(std::make_shared<Channel>(loop, accept_socket_.fd()))
{
    if (loop_ == nullptr)
    {
        throw std::invalid_argument("Acceptor requires a valid EventLoop");
    }

    accept_socket_.setReuseAddr(true);
    accept_socket_.setReusePort(reuse_port);
    accept_socket_.bindAddress(listen_ip, listen_port);
    accept_channel_->setReadCallback([this]() { handleRead(); });
}

void Acceptor::listen()
{
    loop_->assertInLoopThread();
    listening_ = true;
    accept_socket_.listen();
    accept_channel_->enableReading();
}

void Acceptor::stop()
{
    loop_->assertInLoopThread();
    if (!listening_)
    {
        return;
    }
    listening_ = false;
    accept_channel_->disableAll();
    loop_->removeChannel(accept_channel_.get());
    accept_socket_.close();
}

void Acceptor::handleRead() const
{
    while (true)
    {
        sockaddr_in peeraddr {};
        const int connfd = accept_socket_.accept(&peeraddr);
        if (connfd >= 0)
        {
            if (newConnectionCallback_)
            {
                newConnectionCallback_(connfd, peeraddr);
            }
            else
            {
                ::close(connfd);
            }
            continue;
        }

        if (errno == EAGAIN || errno == EWOULDBLOCK)
        {
            break;
        }
        if (errno == EINTR)
        {
            continue;
        }
        webserver::monitor::Logger::error(std::string("accept failed: ") + std::strerror(errno));
        break;
    }
}

} // namespace webserver::net
