#include <signal.h>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <unordered_map>

#include "net/acceptor.h"
#include "net/event_loop.h"
#include "net/tcp_connection.h"

int main(int argc, char **argv)
{
    ::signal(SIGPIPE, SIG_IGN);

    uint16_t port = 8080;
    if (argc > 1)
    {
        const int parsed = std::atoi(argv[1]);
        if (parsed <= 0 || parsed > 65535)
        {
            std::cerr << "Invalid port: " << argv[1] << '\n';
            return 1;
        }
        port = static_cast<uint16_t>(parsed);
    }

    webserver::net::EventLoop loop;
    webserver::net::Acceptor acceptor(&loop, "0.0.0.0", port, true);

    std::unordered_map<std::string, std::shared_ptr<webserver::net::TcpConnection>> connections;
    int conn_id = 0;

    acceptor.setNewConnectionCallback(
        [&](const int sockfd, const sockaddr_in &peeraddr)
        {
            std::string name = "conn-" + std::to_string(++conn_id);
            auto conn = std::make_shared<webserver::net::TcpConnection>(&loop, name, sockfd, peeraddr);

            conn->setMessageCallback(
                [](const std::shared_ptr<webserver::net::TcpConnection> &tcp_conn, webserver::net::Buffer *buffer)
                {
                    tcp_conn->send(buffer->retrieveAllAsString());
                });

            conn->setCloseCallback(
                [&](const std::shared_ptr<webserver::net::TcpConnection> &tcp_conn)
                {
                    connections.erase(tcp_conn->name());
                    tcp_conn->connectDestroyed();
                });

            connections[name] = conn;
            conn->connectEstablished();
        });

    std::cout << "Echo server listening on 0.0.0.0:" << port << '\n';
    acceptor.listen();
    loop.loop();
    return 0;
}
