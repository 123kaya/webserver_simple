# M2 网络内核阶段逐文件任务单

## 目标

在现有 `src/common` 并发基础上，完成 `src/net` 最小可用网络内核，实现：

- 单 Reactor 事件循环
- `epoll` 驱动的连接事件处理
- Echo Server 最小闭环（可接收连接、回显、关闭）
- 可重复执行的基础集成测试

---

## 范围与原则

- 先保证正确性与可调试性，再做性能优化。
- 先 LT（Level Trigger）跑通，再演进 ET（Edge Trigger）。
- 任何阶段都要满足“可编译 + 可运行 + 可验证”。

---

## 推荐目录与文件（M2）

```text
src/net/
├── socket.h
├── socket.cpp
├── epoller.h
├── epoller.cpp
├── channel.h
├── channel.cpp
├── event_loop.h
├── event_loop.cpp
├── acceptor.h
├── acceptor.cpp
├── tcp_connection.h
├── tcp_connection.cpp
└── buffer.h / buffer.cpp（可选：若暂不引入可先在 connection 内用 string）
```

```text
tests/integration/
└── net_echo_integration_test.cpp
```

---

## 任务拆分（建议 7 天）

## Day 1：脚手架与编译链路

### 文件
- `src/net/socket.h/.cpp`
- `src/net/epoller.h/.cpp`
- `src/CMakeLists.txt`

### 任务
- 建立 `net` 模块基本类与头文件保护。
- 在 CMake 中把 `src/net/*.cpp` 纳入构建。
- 封装 `Socket`（fd 生命周期、`setNonBlocking`、`setReuseAddr`）。
- 封装 `Epoller`（`add/mod/del/wait`）。

### 验收（DoD）
- 项目可编译。
- `Epoller::wait()` 能返回事件列表。

---

## Day 2：Channel 事件分发抽象

### 文件
- `src/net/channel.h/.cpp`

### 任务
- `Channel` 绑定 fd 与回调：`readCallback`、`writeCallback`、`closeCallback`、`errorCallback`。
- 管理关注事件位（读/写）和当前触发事件。

### 验收（DoD）
- 事件触发后能按类型调用对应回调。
- 无回调时行为安全（空函数保护）。

---

## Day 3：EventLoop 主循环

### 文件
- `src/net/event_loop.h/.cpp`

### 任务
- 实现 `loop()` / `quit()`。
- 在 `loop()` 中执行 `epoller.wait()` 并分发给 `Channel`。
- 引入线程归属检查（仅创建线程可运行 loop）。

### 验收（DoD）
- 启动 loop 后能稳定阻塞等待事件。
- 调用 `quit()` 能退出循环，无泄漏。

---

## Day 4：Acceptor 与新连接接入

### 文件
- `src/net/acceptor.h/.cpp`

### 任务
- 创建监听 socket，完成 `bind`、`listen`。
- 当监听 fd 可读时循环 `accept`（先 LT 可单次 accept，建议直接循环以兼容 ET）。
- 通过回调把新连接 fd 交给上层。

### 验收（DoD）
- 本地 `nc 127.0.0.1 <port>` 能触发接入回调。
- 多次短连接接入稳定。

---

## Day 5：TcpConnection 读写闭环（Echo）

### 文件
- `src/net/tcp_connection.h/.cpp`
- （可选）`src/net/buffer.h/.cpp`

### 任务
- 维护连接状态与读写逻辑。
- 读到数据后直接回写（Echo）。
- 处理对端关闭（`read=0`）与错误关闭。

### 验收（DoD）
- `nc` 输入任意字符串可原样回显。
- 客户端断开后连接对象释放，无 fd 泄漏。

---

## Day 6：最小 Server 组装与回归

### 文件
- `src/main.cpp`（临时组装）
- 或 `src/server/server_app.*`（若你想提前抽象）

### 任务
- 组装 `EventLoop + Acceptor + TcpConnection`。
- 运行在固定端口（如 8080）。
- 打通“接入 -> 读 -> 回写 -> 关闭”全链路。

### 验收（DoD）
- 单客户端、并发多客户端均可 Echo。
- 异常输入不会导致进程崩溃。

---

## Day 7：集成测试与文档更新

### 文件
- `tests/integration/net_echo_integration_test.cpp`
- `README.md`（M2 进度更新）

### 任务
- 编写集成测试：启动服务、建立 socket、发送消息、校验回显。
- 增加基础压力脚本（可选）：100~500 并发短连接。
- 更新 README 的 `Current Status` 与 `Milestones`。

### 验收（DoD）
- 集成测试可在本地稳定通过。
- M2 完成项和未完成项在文档中可见。

---

## 风险点与规避

- **风险 1：ET 模式下读不尽导致假死**  
  规避：先 LT，ET 阶段统一改为 `while(read until EAGAIN)`。

- **风险 2：连接生命周期错乱（悬垂引用）**  
  规避：统一连接所有权策略（`shared_ptr` + weak 回调）。

- **风险 3：循环线程安全问题**  
  规避：事件循环线程隔离，跨线程操作走任务队列（后续可加 `runInLoop`）。

---

## M2 完成定义（最终 DoD）

满足以下条件即视为 M2 完成：

1. `src/net` 核心组件齐备并通过编译。
2. Echo 服务可稳定运行，支持并发连接。
3. 至少 1 个集成测试覆盖完整链路。
4. 文档已同步：已实现能力、限制、下一阶段计划明确。

---

## M2 完成后立即进入 M3

M3（HTTP MVP）建议第一批任务：

- 在 `TcpConnection` 上接入 HTTP 请求解析状态机。
- 支持 `GET /` 与静态文件返回。
- 增加 Keep-Alive 与超时关闭策略。
