#include "net/buffer.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <sys/uio.h>
#include <unistd.h>

namespace webserver::net
{

Buffer::Buffer(const size_t initial_size) : buffer_(kCheapPrepend + initial_size) {}

size_t Buffer::readableBytes() const
{
    return writer_index_ - reader_index_;
}

size_t Buffer::writableBytes() const
{
    return buffer_.size() - writer_index_;
}

size_t Buffer::prependableBytes() const
{
    return reader_index_;
}

const char *Buffer::peek() const
{
    return begin() + reader_index_;
}

void Buffer::retrieve(const size_t len)
{
    if (len < readableBytes())
    {
        reader_index_ += len;
    }
    else
    {
        retrieveAll();
    }
}

void Buffer::retrieveAll()
{
    reader_index_ = kCheapPrepend;
    writer_index_ = kCheapPrepend;
}

std::string Buffer::retrieveAllAsString()
{
    std::string result(peek(), readableBytes());
    retrieveAll();
    return result;
}

void Buffer::append(const char *data, const size_t len)
{
    ensureWritableBytes(len);
    std::copy(data, data + len, beginWrite());
    hasWritten(len);
}

void Buffer::append(const std::string &str)
{
    append(str.data(), str.size());
}

void Buffer::ensureWritableBytes(const size_t len)
{
    if (writableBytes() < len)
    {
        makeSpace(len);
    }
}

ssize_t Buffer::readFd(const int fd, int *saved_errno)
{
    char extra_buf[65536];
    iovec vec[2];

    const size_t writable = writableBytes();
    vec[0].iov_base = begin() + writer_index_;
    vec[0].iov_len = writable;
    vec[1].iov_base = extra_buf;
    vec[1].iov_len = sizeof(extra_buf);

    const ssize_t n = ::readv(fd, vec, 2);
    if (n < 0)
    {
        if (saved_errno != nullptr)
        {
            *saved_errno = errno;
        }
    }
    else if (static_cast<size_t>(n) <= writable)
    {
        writer_index_ += static_cast<size_t>(n);
    }
    else
    {
        writer_index_ = buffer_.size();
        append(extra_buf, static_cast<size_t>(n) - writable);
    }
    return n;
}

ssize_t Buffer::writeFd(const int fd, int *saved_errno) const
{
    const ssize_t n = ::write(fd, peek(), readableBytes());
    if (n < 0 && saved_errno != nullptr)
    {
        *saved_errno = errno;
    }
    return n;
}

char *Buffer::begin()
{
    return buffer_.data();
}

const char *Buffer::begin() const
{
    return buffer_.data();
}

void Buffer::makeSpace(const size_t len)
{
    if (writableBytes() + prependableBytes() < len + kCheapPrepend)
    {
        buffer_.resize(writer_index_ + len);
    }
    else
    {
        const size_t readable = readableBytes();
        std::copy(begin() + reader_index_, begin() + writer_index_, begin() + kCheapPrepend);
        reader_index_ = kCheapPrepend;
        writer_index_ = reader_index_ + readable;
    }
}

char *Buffer::beginWrite()
{
    return begin() + writer_index_;
}

const char *Buffer::beginWrite() const
{
    return begin() + writer_index_;
}

void Buffer::hasWritten(const size_t len)
{
    writer_index_ += len;
}

} // namespace webserver::net
