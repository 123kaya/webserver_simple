#ifndef WEBSERVER_NET_BUFFER_H
#define WEBSERVER_NET_BUFFER_H

#include <cstddef>
#include <string>
#include <vector>

namespace webserver::net
{

class Buffer
{
  public:
    explicit Buffer(size_t initial_size = 1024);

    size_t readableBytes() const;
    size_t writableBytes() const;
    size_t prependableBytes() const;

    const char *peek() const;

    void retrieve(size_t len);
    void retrieveAll();
    std::string retrieveAllAsString();

    void append(const char *data, size_t len);
    void append(const std::string &str);

    void ensureWritableBytes(size_t len);

    ssize_t readFd(int fd, int *saved_errno);
    ssize_t writeFd(int fd, int *saved_errno) const;

  private:
    char *begin();
    const char *begin() const;

    void makeSpace(size_t len);
    char *beginWrite();
    const char *beginWrite() const;
    void hasWritten(size_t len);

    static constexpr size_t kCheapPrepend = 8;
    std::vector<char> buffer_;
    size_t reader_index_{kCheapPrepend};
    size_t writer_index_{kCheapPrepend};
};

} // namespace webserver::net

#endif // WEBSERVER_NET_BUFFER_H
