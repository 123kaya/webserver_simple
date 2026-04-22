#include "net/tcp_connection.h"

#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/uio.h>

#include "monitor/logger.h"
#include "net/event_loop.h"

namespace webserver::net
{

namespace
{
constexpr size_t kFileStreamChunkSize = 64 * 1024;
}

TcpConnection::TcpConnection(EventLoop *loop, std::string name, const int sockfd, const sockaddr_in &peer_addr, const bool edge_triggered)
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
    channel_->setEdgeTriggered(edge_triggered);
    channel_->setOneShot(true);
}

TcpConnection::~TcpConnection()
{
    clearFileSendState();
    clearFileStreamState();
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

void TcpConnection::sendFile(const std::string &header, const std::string &file_path)
{
    if (!connected())
    {
        return;
    }
    loop_->assertInLoopThread();
    sendFileInLoop(header, file_path);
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
        if (connected())
        {
            channel_->rearm();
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
        if (connected())
        {
            channel_->rearm();
        }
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

    if (file_send_.active)
    {
        if (!writeFileInLoop())
        {
            return;
        }
        if (!file_send_.active && output_buffer_.readableBytes() == 0)
        {
            channel_->disableWriting();
            if (state_ == State::kDisconnecting)
            {
                shutdownInLoop();
            }
            else if (connected())
            {
                channel_->rearm();
            }
        }
        return;
    }

    int saved_errno = 0;
    if (output_buffer_.readableBytes() > 0)
    {
        const ssize_t n = output_buffer_.writeFd(channel_->fd(), &saved_errno);
        if (n > 0)
        {
            output_buffer_.retrieve(static_cast<size_t>(n));
        }
        else if (saved_errno == EAGAIN || saved_errno == EWOULDBLOCK)
        {
            if (connected())
            {
                channel_->rearm();
            }
            return;
        }
        else if (saved_errno != 0)
        {
            handleError();
            return;
        }
    }

    if (output_buffer_.readableBytes() == 0 && file_stream_.active)
    {
        fillFileStreamChunk();
    }

    if (output_buffer_.readableBytes() == 0 && !file_stream_.active)
    {
        channel_->disableWriting();
        if (state_ == State::kDisconnecting)
        {
            shutdownInLoop();
        }
        return;
    }

    if (connected())
    {
        if (connected())
        {
            channel_->rearm();
        }
        return;
    }
}

void TcpConnection::handleClose()
{
    if (state_ == State::kDisconnected)
    {
        return;
    }
    clearFileSendState();
    clearFileStreamState();
    state_ = State::kDisconnected;
    channel_->disableAll();
    if (closeCallback_)
    {
        closeCallback_(shared_from_this());
    }
}

void TcpConnection::handleError()
{
    int err = 0;
    socklen_t len = sizeof(err);
    if (::getsockopt(channel_->fd(), SOL_SOCKET, SO_ERROR, &err, &len) < 0)
    {
        err = errno;
    }
    if (err == 0 || err == EAGAIN || err == EWOULDBLOCK || err == EINTR || err == ENOTCONN || err == EBADF)
    {
        handleClose();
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

    const size_t buffered = output_buffer_.readableBytes();
    const bool direct_write = !channel_->isWriting();
    ssize_t nwrote = 0;

    if (direct_write)
    {
        iovec vec[2];
        int vec_cnt = 0;
        if (buffered > 0)
        {
            vec[vec_cnt].iov_base = const_cast<char *>(output_buffer_.peek());
            vec[vec_cnt].iov_len = buffered;
            ++vec_cnt;
        }
        if (!data.empty())
        {
            vec[vec_cnt].iov_base = const_cast<char *>(data.data());
            vec[vec_cnt].iov_len = data.size();
            ++vec_cnt;
        }
        if (vec_cnt > 0)
        {
            nwrote = ::writev(channel_->fd(), vec, vec_cnt);
            if (nwrote < 0)
            {
                if (errno != EAGAIN && errno != EWOULDBLOCK)
                {
                    handleError();
                    return;
                }
                nwrote = 0;
            }
        }
    }

    size_t consumed = static_cast<size_t>(nwrote);
    if (consumed > 0 && buffered > 0)
    {
        const size_t consume_buf = std::min(consumed, buffered);
        output_buffer_.retrieve(consume_buf);
        consumed -= consume_buf;
    }

    if (consumed < data.size())
    {
        output_buffer_.append(data.data() + consumed, data.size() - consumed);
        if (!channel_->isWriting())
        {
            channel_->enableWriting();
        }
    }
    else if (connected())
    {
        channel_->rearm();
    }
}

void TcpConnection::sendFileInLoop(const std::string &header, const std::string &file_path)
{
    if (state_ == State::kDisconnected)
    {
        return;
    }

    // Fallback: if current connection is already busy writing, keep compatibility with buffered send path.
    if (file_send_.active || output_buffer_.readableBytes() > 0 || channel_->isWriting())
    {
        const int fd = ::open(file_path.c_str(), O_RDONLY | O_CLOEXEC);
        if (fd < 0)
        {
            sendInLoop(header);
            return;
        }
        struct stat st {};
        if (::fstat(fd, &st) < 0 || st.st_size < 0)
        {
            ::close(fd);
            sendInLoop(header);
            return;
        }
        sendInLoop(header);
        if (!connected())
        {
            ::close(fd);
            return;
        }
        if (st.st_size <= 0)
        {
            ::close(fd);
            return;
        }
        clearFileStreamState();
        file_stream_.active = true;
        file_stream_.fd = fd;
        file_stream_.file_size = static_cast<size_t>(st.st_size);
        file_stream_.file_sent = 0;
        if (file_stream_.chunk.empty())
        {
            file_stream_.chunk.resize(kFileStreamChunkSize);
        }
        if (!channel_->isWriting())
        {
            channel_->enableWriting();
        }
        return;
    }

    const int fd = ::open(file_path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
    {
        sendInLoop(header);
        return;
    }
    struct stat st {};
    if (::fstat(fd, &st) < 0 || st.st_size < 0)
    {
        ::close(fd);
        sendInLoop(header);
        return;
    }

    void *mapped = nullptr;
    if (st.st_size > 0)
    {
        mapped = ::mmap(nullptr, static_cast<size_t>(st.st_size), PROT_READ, MAP_PRIVATE, fd, 0);
        if (mapped == MAP_FAILED)
        {
            ::close(fd);
            sendInLoop(header);
            return;
        }
    }

    file_send_.active = true;
    file_send_.fd = fd;
    file_send_.mapped = mapped;
    file_send_.file_size = static_cast<size_t>(st.st_size);
    file_send_.file_sent = 0;
    file_send_.header = header;
    file_send_.header_sent = 0;

    if (!writeFileInLoop())
    {
        if (!channel_->isWriting())
        {
            channel_->enableWriting();
        }
        return;
    }

    if (!file_send_.active)
    {
        if (connected())
        {
            channel_->rearm();
        }
        return;
    }

    if (!channel_->isWriting())
    {
        channel_->enableWriting();
    }
}

bool TcpConnection::writeFileInLoop()
{
    if (!file_send_.active)
    {
        return true;
    }

    iovec vec[2];
    int vec_cnt = 0;
    if (file_send_.header_sent < file_send_.header.size())
    {
        vec[vec_cnt].iov_base = const_cast<char *>(file_send_.header.data() + file_send_.header_sent);
        vec[vec_cnt].iov_len = file_send_.header.size() - file_send_.header_sent;
        ++vec_cnt;
    }
    if (file_send_.file_sent < file_send_.file_size)
    {
        vec[vec_cnt].iov_base = static_cast<char *>(file_send_.mapped) + file_send_.file_sent;
        vec[vec_cnt].iov_len = file_send_.file_size - file_send_.file_sent;
        ++vec_cnt;
    }
    if (vec_cnt == 0)
    {
        clearFileSendState();
        return true;
    }

    const ssize_t n = ::writev(channel_->fd(), vec, vec_cnt);
    if (n < 0)
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK)
        {
            return false;
        }
        handleError();
        return false;
    }

    size_t consumed = static_cast<size_t>(n);
    const size_t header_left = file_send_.header.size() - file_send_.header_sent;
    const size_t header_consumed = std::min(consumed, header_left);
    file_send_.header_sent += header_consumed;
    consumed -= header_consumed;
    if (consumed > 0)
    {
        file_send_.file_sent += consumed;
    }

    if (file_send_.header_sent == file_send_.header.size() && file_send_.file_sent == file_send_.file_size)
    {
        clearFileSendState();
        return true;
    }
    return false;
}

void TcpConnection::clearFileSendState()
{
    if (file_send_.mapped != nullptr && file_send_.mapped != MAP_FAILED)
    {
        ::munmap(file_send_.mapped, file_send_.file_size);
    }
    if (file_send_.fd >= 0)
    {
        ::close(file_send_.fd);
    }
    file_send_ = FileSendState();
}

bool TcpConnection::fillFileStreamChunk()
{
    if (!file_stream_.active)
    {
        return false;
    }
    if (file_stream_.file_sent >= file_stream_.file_size)
    {
        clearFileStreamState();
        return false;
    }
    if (file_stream_.fd < 0)
    {
        clearFileStreamState();
        return false;
    }
    if (file_stream_.chunk.empty())
    {
        file_stream_.chunk.resize(kFileStreamChunkSize);
    }

    while (file_stream_.file_sent < file_stream_.file_size)
    {
        const size_t left = file_stream_.file_size - file_stream_.file_sent;
        const size_t want = std::min(left, file_stream_.chunk.size());
        const ssize_t n = ::read(file_stream_.fd, file_stream_.chunk.data(), want);
        if (n > 0)
        {
            output_buffer_.append(file_stream_.chunk.data(), static_cast<size_t>(n));
            file_stream_.file_sent += static_cast<size_t>(n);
            if (file_stream_.file_sent >= file_stream_.file_size)
            {
                clearFileStreamState();
            }
            return true;
        }
        if (n == 0)
        {
            clearFileStreamState();
            return false;
        }
        if (errno == EINTR)
        {
            continue;
        }
        webserver::monitor::Logger::error(std::string("file stream read failed: ") + std::strerror(errno));
        clearFileStreamState();
        handleClose();
        return false;
    }
    clearFileStreamState();
    return false;
}

void TcpConnection::clearFileStreamState()
{
    if (file_stream_.fd >= 0)
    {
        ::close(file_stream_.fd);
    }
    file_stream_.active = false;
    file_stream_.fd = -1;
    file_stream_.file_size = 0;
    file_stream_.file_sent = 0;
}

void TcpConnection::shutdownInLoop()
{
    if (!channel_->isWriting())
    {
        socket_.shutdownWrite();
    }
}

} // namespace webserver::net
