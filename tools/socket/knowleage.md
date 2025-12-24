# 服务器
## 大小端
- 大端：高位字节在前，低位字节在后。即，以高字节为开端。网络字节序
- 小端：低位字节在前，高位字节在后。即，以低字节为开端。主机字节序
## 绑定信息
```c++
unsigned short port = 8080;
if (argc > 1) { port = atoi(argv[1]);} // 如果有参数，则使用参数，否则使用默认值, ASII to integer
struct sockaddr_in saddr; // 服务器地址信息结构体
saddr.sin_family = AF_INET; // 协议族：IPv4
saddr.sin_port = htons(port); // 端口号：8080, host to network short
saddr.sin_addr.s_addr = htonl(INADDR_ANY); // 地址：任意地址

if (bind(sock, (struct sockaddr *)&saddr, sizeof(saddr)) < 0) {
	perror("bind");
}
```
### bind函数
函数原型：
```c++
int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
// const struct sockaddr *addr: 指向sockaddr结构体的指针，用于存放服务器地址信息
// socklen_t addrlen: 地址长度，用于存放sockaddr结构体的大小
```
强制类型转换和传入长度的原因：
```c++
struct sockaddr_in  saddr;   /* IPv4 */
struct sockaddr_in6 saddr6;  /* IPv6 */
struct sockaddr_un  saddr_u; /* Unix-domain */
```
实际地址类型可能是sockaddr_in、sockaddr_in6、sockaddr_un，不同类型长度不同，为了复用bind函数，需要强制类型转换和传入长度。

## 监听
将 socket 转换为被动模式，开始监听传入的连接请求
```c++
if (listen(sock, 10) < 0) {
    perror("listen");
}
```    
第二个参数是监听队列的长度，指定请求队列中允许的最大连接数。当队列满时，新的请求将被拒绝。

## 接受连接
```c++
struct sockaddr_in caddr; // 客户端地址信息结构体
socketlen_t caddr_len = sizeof(caddr);
int csock = accept(sock, (struct sockaddr *)&caddr, &caddr_len);
```
### accept函数
函数原型：
```c++
int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen);
// accept前已经完成了三次握手，仅仅会从listen队列中取出一个请求，并返回一个新的socket，用于和客户端通信
```
即使当前使用的是 IPv4，未来可能会扩展支持其他协议族，因此 accept 的设计保持了灵活性。
*addrlen用于接收客户端地址信息结构体的实际长度。可根据实际长度判断协议类型。
所以，若是将来使用IPv6，可以使用struct sockaddr_storage，而根据caddr_len判断协议类型。
### 查看客户端地址信息
```c++
printf("client: %s:%d\n", inet_ntoa(caddr.sin_addr), ntohs(caddr.sin_port));
```
inet_ntoa函数用于将网络字节序的IP地址转换为点分十进制字符串。

# 数据接收和发送
## 接收数据
```c++
char buf[1024] = {0};
int len = recv(csock, buf, sizeof(buf), 0);
```
第四个参数是标志位，用于控制接收数据的类型和方式。
flag：
- 0：默认值，阻塞式接收，直到有数据可读或出错
- MSG_PEEK：从输入队列中读取数据，但不从队列中移除数据。
- MSG_WAITALL：要求 recv 函数在返回之前必须读取到请求的全部数据，这会确保读取到 sizeof(buf) 字节的数据。
- MSG_DONTWAIT：即使没有数据可读，recv 也不会阻塞，而是立即返回。如果没有数据可读，recv 会返回 -1，并设置 errno 为 EAGAIN 或 EWOULDBLOCK。

## 发送数据
```c++
int len = send(csock, buf, sizeof(buf), 0);
```
第四个参数是标志位，用于控制发送数据的类型和方式。
flag:
- 0：默认值，阻塞式发送，直到数据全部发送或出错。
- MSG_DONTWAIT：非阻塞模式，即使数据无法立即发送，send 也不会阻塞，而是立即返回。如果数据无法发送，send 会返回 -1，并设置 errno 为 EAGAIN 或 EWOULDBLOCK。
- MSG_NOSIGNAL：在发送数据时，如果接收方已经关闭连接，send 不会产生 SIGPIPE 信号。使用 MSG_NOSIGNAL 标志可以防止 SIGPIPE 信号的产生，而是返回 -1 并设置 errno 为 EPIPE。
