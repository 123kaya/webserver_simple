#ifndef WEBSERVER_NET_TCP_CONNECTION_H
#define WEBSERVER_NET_TCP_CONNECTION_H

#include <netinet/in.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "common/noncopyable.h"
#include "net/buffer.h"
#include "net/channel.h"
#include "net/socket.h"

namespace webserver::net
{

class EventLoop;

class TcpConnection final : public std::enable_shared_from_this<TcpConnection>, public webserver::common::noncopyable
{
  public:
    using TcpConnectionPtr = std::shared_ptr<TcpConnection>;
    using ConnectionCallback = std::function<void(const TcpConnectionPtr &)>;
    using MessageCallback = std::function<void(const TcpConnectionPtr &, Buffer *)>;
    using CloseCallback = std::function<void(const TcpConnectionPtr &)>;

    enum class State
    {
        kConnecting,
        kConnected,
        kDisconnecting,
        kDisconnected
    };

    TcpConnection(EventLoop *loop, std::string name, int sockfd, const sockaddr_in &peer_addr, bool edge_triggered = false);
    ~TcpConnection();

    EventLoop *getLoop() const { return loop_; }
    const std::string &name() const { return name_; }
    int fd() const { return channel_->fd(); }
    bool connected() const { return state_ == State::kConnected; }

    void setConnectionCallback(ConnectionCallback cb) { connectionCallback_ = std::move(cb); }
    void setMessageCallback(MessageCallback cb) { messageCallback_ = std::move(cb); }
    void setCloseCallback(CloseCallback cb) { closeCallback_ = std::move(cb); }

    void send(const std::string &data);
    void sendFile(const std::string &header, const std::string &file_path);
    void shutdown();
    void forceClose();

    void connectEstablished();
    void connectDestroyed();

  private:
    void handleRead();
    void handleWrite();
    void handleClose();
    void handleError();

    void sendInLoop(const std::string &data);
    void sendFileInLoop(const std::string &header, const std::string &file_path);
    bool writeFileInLoop();
    void clearFileSendState();
    bool fillFileStreamChunk();
    void clearFileStreamState();
    void shutdownInLoop();

    EventLoop *loop_{nullptr};
    std::string name_;
    State state_{State::kConnecting};
    Socket socket_;
    std::shared_ptr<Channel> channel_;
    sockaddr_in peer_addr_ {};

    Buffer input_buffer_;
    Buffer output_buffer_;

    struct FileSendState
    {
        bool active{false};
        int fd{-1};
        void *mapped{nullptr};
        size_t file_size{0};
        size_t file_sent{0};
        std::string header;
        size_t header_sent{0};
    } file_send_;

    struct FileStreamState
    {
        bool active{false};
        int fd{-1};
        size_t file_size{0};
        size_t file_sent{0};
        std::vector<char> chunk;
    } file_stream_;

    ConnectionCallback connectionCallback_;
    MessageCallback messageCallback_;
    CloseCallback closeCallback_;
};

} // namespace webserver::net

#endif // WEBSERVER_NET_TCP_CONNECTION_H
