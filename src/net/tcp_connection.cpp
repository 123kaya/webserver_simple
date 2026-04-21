#include "net/tcp_connection.h"

#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>

#include "monitor/logger.h"
#include "net/event_loop.h"

namespace webserver::net
{

TcpConnection::TcpConnection(EventLoop *loop, std::string name, const int sockfd, const sockaddr_in &peer_addr)
    : loop_(loop), name_(std::move(name)), socket_(sockfd), channel_(std::make_shared<Channel>(loop, sockfd)),
      peer_addr_(peer_addr)
{
    if (loop_ == nullptr)
    {
        throw std::invalid_argument("TcpConnection requires a valid EventLoop");
    }

    channel_->setReadCallback([this]() { handleRead(); });
    channel_->setWriteCallback([this]() { handleWrite(); });
    channel_->setCloseCallback([this]() { handleClose(); });
    channel_->setErrorCallback([this]() { handleError(); });
}

void TcpConnection::send(const std::string &data)
{
    if (!connected())
    {
        return;
    }
    loop_->assertInLoopThread();
    sendInLoop(data);
}

void TcpConnection::shutdown()
{
    if (state_ == State::kConnected)
    {
        state_ = State::kDisconnecting;
        shutdownInLoop();
    }
}

void TcpConnection::forceClose()
{
    if (state_ == State::kConnected || state_ == State::kDisconnecting)
    {
        handleClose();
    }
}

void TcpConnection::connectEstablished()
{
    loop_->assertInLoopThread();
    state_ = State::kConnected;
    channel_->enableReading();
    if (connectionCallback_)
    {
        connectionCallback_(shared_from_this());
    }
}

void TcpConnection::connectDestroyed()
{
    loop_->assertInLoopThread();
    if (state_ == State::kConnected)
    {
        state_ = State::kDisconnected;
        channel_->disableAll();
        if (connectionCallback_)
        {
            connectionCallback_(shared_from_this());
        }
    }
    loop_->removeChannel(channel_.get());
}

void TcpConnection::handleRead()
{
    int saved_errno = 0;
    const ssize_t n = input_buffer_.readFd(channel_->fd(), &saved_errno);
    if (n > 0)
    {
        if (messageCallback_)
        {
            messageCallback_(shared_from_this(), &input_buffer_);
        }
        return;
    }
    if (n == 0)
    {
        handleClose();
        return;
    }
    if (saved_errno == EAGAIN || saved_errno == EWOULDBLOCK)
    {
        return;
    }
    handleError();
}

void TcpConnection::handleWrite()
{
    if (!channel_->isWriting())
    {
        return;
    }

    int saved_errno = 0;
    const ssize_t n = output_buffer_.writeFd(channel_->fd(), &saved_errno);
    if (n > 0)
    {
        output_buffer_.retrieve(static_cast<size_t>(n));
        if (output_buffer_.readableBytes() == 0)
        {
            channel_->disableWriting();
            if (state_ == State::kDisconnecting)
            {
                shutdownInLoop();
            }
        }
        return;
    }

    if (saved_errno != EAGAIN && saved_errno != EWOULDBLOCK)
    {
        handleError();
    }
}

void TcpConnection::handleClose()
{
    if (state_ == State::kDisconnected)
    {
        return;
    }
    state_ = State::kDisconnected;
    channel_->disableAll();
    if (closeCallback_)
    {
        closeCallback_(shared_from_this());
    }
}

void TcpConnection::handleError()
{
    const int err = errno;
    if (err == EAGAIN || err == EWOULDBLOCK || err == EINTR)
    {
        return;
    }
    webserver::monitor::Logger::error(std::string("TcpConnection error: ") + std::strerror(err));
    handleClose();
}

void TcpConnection::sendInLoop(const std::string &data)
{
    if (state_ == State::kDisconnected)
    {
        return;
    }

    ssize_t nwrote = 0;
    if (!channel_->isWriting() && output_buffer_.readableBytes() == 0)
    {
        nwrote = ::write(channel_->fd(), data.data(), data.size());
        if (nwrote < 0)
        {
            if (errno != EAGAIN && errno != EWOULDBLOCK)
            {
                throw std::runtime_error(std::string("send write failed: ") + std::strerror(errno));
            }
            nwrote = 0;
        }
    }

    if (static_cast<size_t>(nwrote) < data.size())
    {
        output_buffer_.append(data.data() + nwrote, data.size() - static_cast<size_t>(nwrote));
        if (!channel_->isWriting())
        {
            channel_->enableWriting();
        }
    }
}

void TcpConnection::shutdownInLoop()
{
    if (!channel_->isWriting())
    {
        socket_.shutdownWrite();
    }
}

} // namespace webserver::net
