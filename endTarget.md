# WebServer 最终目标文档（End Target）

## 1. 项目最终目标（Final Objective）

构建一个基于 Linux 的高性能 C++ WebServer，采用 Reactor + non-blocking I/O + epoll 模型，支持 HTTP/1.1、WebSocket 与异步任务处理，具备生产级可观测性与可维护性。

技术边界：
- 核心模块尽量自研：网络层、协议层、线程池、任务调度、核心并发组件。
- 基础库可引入：测试框架、日志库、JSON 解析库、指标库。

---

## 2. 实现功能（按层级）

### 2.1 MVP 功能（必须先落地）

- HTTP/1.1 基础能力：
  - 支持 GET/POST
  - 支持 Keep-Alive
  - 支持静态资源访问
- 网络模型：
  - 单 Reactor 事件循环
  - `epoll` + non-blocking socket
  - 基础连接生命周期管理（建立、读写、关闭）
- 并发处理：
  - `ThreadPool` 执行业务任务
  - `BlockingQueue` 任务投递
- 工程能力：
  - CMake 构建
  - GTest 单元测试

### 2.2 生产级功能（项目可展示）

- 配置系统：
  - JSON/YAML 配置加载
  - 环境区分（dev/test/prod）
- 日志系统：
  - 分级日志（trace/debug/info/warn/error）
  - 文件滚动与异步写入
- 可观测性：
  - `/metrics` 指标暴露（请求数、错误率、延迟、连接数、队列长度）
- 资源池化：
  - DB 连接池
  - 可选内存池
- 稳定性能力：
  - 限流（连接/请求）
  - 超时与重试策略
  - 优雅启停（graceful shutdown）

### 2.3 高阶功能（竞争力加分项）

- WebSocket：
  - 握手流程
  - 文本/二进制帧处理
  - Ping/Pong 心跳与连接保活
- 异步任务系统：
  - 异步任务投递
  - 失败重试与死信队列（DLQ）
  - 定时任务（延时任务/周期任务）
- 服务治理扩展（可选）：
  - 认证与鉴权
  - 灰度发布/配置热更新策略

---

## 3. 项目模块功能（Module Responsibilities）

```mermaid
flowchart LR
    Client[Client] --> Net[net]
    Net --> Http[http]
    Http --> Server[server]
    Server --> Tasks[tasks]
    Server --> Storage[storage]
    Server --> Monitor[monitor]
    Config[config] --> Server
    Common[common] --> Net
    Common --> Http
    Common --> Tasks
```

### 3.1 `common`
- 输入：跨模块并发与基础能力需求
- 输出：锁、条件变量、队列、线程池、工具
- 边界：不感知业务协议与网络细节

### 3.2 `net`
- 输入：socket 事件
- 输出：连接事件、读写事件回调
- 边界：不处理 HTTP 语义，只处理字节流与连接

### 3.3 `http`
- 输入：字节流/请求上下文
- 输出：结构化请求与响应对象
- 边界：不直接管理线程与网络循环

### 3.4 `server`
- 输入：网络事件 + HTTP 请求
- 输出：业务结果与响应写回
- 边界：负责路由与控制流，不沉淀底层实现

### 3.5 `storage`
- 输入：业务读写请求
- 输出：DB/缓存访问结果
- 边界：管理连接池与访问策略

### 3.6 `tasks`
- 输入：异步执行请求
- 输出：任务执行结果/状态事件
- 边界：与 HTTP 主链路解耦，支持后台异步能力

### 3.7 `monitor`
- 输入：运行时统计指标
- 输出：指标端点与日志埋点
- 边界：只观测，不参与业务决策

### 3.8 `config`
- 输入：配置文件/环境变量
- 输出：统一配置对象
- 边界：配置解析与校验，不做业务逻辑

### 3.9 `security`
- 输入：请求上下文
- 输出：认证鉴权结果、安全策略执行结果
- 边界：独立于协议解析与网络收发

---

## 4. 目录结构（Top-Level Structure）

```text
webserver/
├── CMakeLists.txt
├── README.md
├── endTarget.md
├── docs/
│   ├── architecture.md
│   ├── benchmark.md
│   └── design-decisions.md
├── scripts/
│   ├── run_local.sh
│   ├── benchmark.sh
│   └── lint.sh
├── config/
│   ├── dev.json
│   ├── test.json
│   └── prod.json
├── src/
│   ├── common/
│   ├── net/
│   ├── http/
│   ├── server/
│   ├── storage/
│   ├── tasks/
│   ├── monitor/
│   ├── config/
│   ├── security/
│   └── main.cpp
├── tests/
│   ├── unit/
│   ├── integration/
│   └── e2e/
└── benchmarks/
    ├── wrk/
    └── reports/
```

---

## 5. 详细文件结构（Detailed File Map）

以下为第一版建议文件粒度，标注 `M` 为 MVP 必需，`P` 为生产级，`A` 为高阶扩展。

### 5.1 `src/common/`
- `noncopyable.h` (M)：禁拷贝基类
- `mutex.h` (M)：`Mutex` / `LockGuard` / `UniqueLock`
- `condition_variable.h` (M)：条件等待封装
- `blocking_queue.h` (M)：有界阻塞队列
- `thread_pool.h` (M)：线程池
- `timer_wheel.h` (P)：定时器轮
- `status.h` (P)：统一错误码/状态

### 5.2 `src/net/`
- `socket.h/.cpp` (M)：socket 生命周期与基础选项
- `epoller.h/.cpp` (M)：epoll 封装
- `channel.h/.cpp` (M)：fd 事件与回调绑定
- `event_loop.h/.cpp` (M)：事件循环
- `acceptor.h/.cpp` (M)：连接接入
- `tcp_connection.h/.cpp` (M)：连接对象与收发缓冲
- `buffer.h/.cpp` (M)：网络缓冲区

### 5.3 `src/http/`
- `http_request.h/.cpp` (M)：请求解析
- `http_response.h/.cpp` (M)：响应构建
- `http_context.h/.cpp` (M)：连接级 HTTP 状态
- `http_router.h/.cpp` (P)：路由匹配
- `http_server.h/.cpp` (M)：HTTP 服务器入口
- `websocket_server.h/.cpp` (A)：WebSocket 协议支持

### 5.4 `src/server/`
- `server_app.h/.cpp` (M)：服务生命周期控制
- `request_dispatcher.h/.cpp` (M)：请求分发到业务/任务
- `graceful_shutdown.h/.cpp` (P)：优雅关闭流程

### 5.5 `src/storage/`
- `db_pool.h/.cpp` (P)：数据库连接池
- `cache_client.h/.cpp` (P)：缓存客户端封装
- `repository/` (P)：数据访问层

### 5.6 `src/tasks/`
- `task_queue.h/.cpp` (A)：异步任务队列
- `task_executor.h/.cpp` (A)：任务执行器
- `retry_policy.h/.cpp` (A)：重试策略
- `scheduler.h/.cpp` (A)：定时/周期任务调度

### 5.7 `src/monitor/`
- `metrics_registry.h/.cpp` (P)：指标注册与采集
- `metrics_exporter.h/.cpp` (P)：指标导出接口
- `request_tracer.h/.cpp` (P)：请求级追踪信息

### 5.8 `src/config/`
- `config_loader.h/.cpp` (P)：配置加载
- `config_schema.h` (P)：配置结构定义
- `config_validator.h/.cpp` (P)：配置合法性校验

### 5.9 `src/security/`
- `auth_middleware.h/.cpp` (P)：认证中间件
- `rate_limiter.h/.cpp` (P)：限流器
- `tls_context.h/.cpp` (A)：TLS 上下文管理

### 5.10 `tests/`
- `tests/unit/common/*` (M)
- `tests/unit/net/*` (M)
- `tests/unit/http/*` (M)
- `tests/integration/http_server_test.cpp` (P)
- `tests/e2e/websocket_e2e_test.cpp` (A)

### 5.11 `benchmarks/`
- `benchmarks/wrk/http_short_conn.lua` (P)
- `benchmarks/wrk/http_keepalive.lua` (P)
- `benchmarks/wrk/websocket_broadcast.lua` (A)
- `benchmarks/reports/*.md` (P)

---

## 6. 里程碑与 DoD（M1-M6）

### M1 并发基础稳定化（已完成）
- DoD：`common` 单测通过，关键竞态与边界问题修复完成

### M2 网络内核打通
- DoD：可运行 Echo Server，支持 1k 并发连接压测无崩溃

### M3 HTTP MVP
- DoD：支持 GET/POST/静态文件/Keep-Alive，具备基础集成测试

### M4 生产级增强
- DoD：配置、日志、监控、连接池、优雅启停完整可用

### M5 WebSocket + 异步任务
- DoD：WebSocket 心跳稳定；任务重试与调度可用

### M6 性能与工程化收敛
- DoD：形成压测报告、已知限制清单、上线级运维手册

---

## 7. 非功能目标（NFR）

- 性能：支持高并发连接，关键接口具备稳定 P99 延迟
- 稳定性：异常路径可恢复，长期运行无明显资源泄漏
- 可观测性：关键指标可采集、可导出、可分析
- 安全性：具备认证、限流与基本输入校验能力
- 可维护性：模块解耦，文档和代码同步演进

---

## 8. 第三方库引入原则（核心尽量自研）

允许引入的库（建议）：
- 测试：GoogleTest
- 日志：spdlog
- 配置解析：nlohmann/json 或 yaml-cpp
- 指标：prometheus-cpp

引入原则：
- 不替代核心网络与协议实现
- 仅用于提升工程效率与可维护性
- 每个引入都需有“收益 > 复杂度”的说明
