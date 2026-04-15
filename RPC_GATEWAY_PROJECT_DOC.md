# C++ 高性能 RPC 微服务网关项目文档

## 1. 项目目标与功能范围

### 1.1 项目目标
构建一个面向生产场景的 C++ 高性能 RPC 微服务网关，具备高并发接入、服务治理、可观测性和可扩展能力。项目强调“工程可用性”，不仅能跑通请求，还能完成压测、定位问题和持续迭代。

### 1.2 核心功能

#### A. 网络与通信能力
- 基于 Linux `epoll` + 非阻塞 I/O 实现高并发连接管理
- 主从 Reactor 事件驱动模型
- 长连接管理（连接建立、心跳检测、空闲回收、优雅关闭）
- 粘包拆包处理（自定义二进制协议）

#### B. RPC 调用能力
- 请求-响应模型
- 同步调用与异步回调调用
- 请求超时控制
- 失败重试（可配置重试次数、退避策略）
- 调用上下文透传（trace_id、用户标识、请求来源等）

#### C. 服务治理能力
- 客户端负载均衡：轮询、加权随机、最少连接
- 限流：令牌桶/漏桶（至少实现一种）
- 熔断：失败率阈值触发，半开恢复
- 降级：服务不可用时返回兜底结果
- 健康检查：定期探测后端节点状态

#### D. 可观测性
- 结构化日志（建议 JSON）
- 核心监控指标：QPS、错误率、延迟分位（P50/P95/P99）、连接数、线程池队列长度
- 基础链路追踪：trace_id 在网关和后端服务间透传

#### E. 工程化能力
- 配置文件加载与动态刷新（可选）
- 单元测试 + 集成测试
- 压测脚本与报告输出
- CMake 构建、脚本化启动与部署

---

## 2. 技术栈

### 2.1 语言与标准
- C++11（主）
- 少量 Bash 脚本（构建、测试、压测）

### 2.2 操作系统与系统能力
- Linux（建议 Ubuntu 22.04 或同等环境）
- `epoll`、`eventfd`、`timerfd`、`pthread`
- `gdb`、`perf`、`valgrind`（调试与性能分析）

### 2.3 构建与测试
- CMake + Make/Ninja
- GoogleTest（单元测试）
- 压测工具可选：wrk、hey、自研 benchmark 客户端

### 2.4 数据与协议
- 自定义 RPC 二进制协议（Header + Body）
- 可选序列化：
  - 第一阶段：JSON（快速验证）
  - 第二阶段：Protobuf（性能和协议稳定性更好）

### 2.5 日志与监控
- 日志库（推荐）：spdlog
- 监控方案（二选一）：
  - Prometheus 拉取 + 导出指标
  - 文本指标输出 + 本地可视化脚本

---

## 3. 需要学习的框架与开源组件

### 3.1 必学（建议先掌握）
1. muduo（学习其 Reactor + 线程模型设计思路）
2. protobuf（协议定义、编解码、版本兼容）
3. gtest（测试用例组织、断言、夹具）
4. spdlog（高性能日志实践）

### 3.2 强烈建议补充
1. brpc（学习工业级 RPC 的模块边界）
2. grpc（理解标准化 RPC 的生态和设计）
3. prometheus-cpp（指标采集与导出）
4. folly 或 boost（择需使用并发/工具组件）

### 3.3 学习重点建议
- 不追求把所有框架都“会用”，优先学架构思想：
  - 网络线程与业务线程的职责边界
  - 请求生命周期管理
  - 异常、超时、重试的一致性处理
  - 可观测性埋点位置设计

---

## 4. 整体架构设计

### 4.1 架构分层

1. 接入层（Connection Layer）
- 管理 TCP 连接、读写缓冲、心跳和关闭

2. 协议层（Protocol Layer）
- 负责编解码、消息边界识别、协议版本校验

3. 路由与治理层（Router & Governance Layer）
- 服务发现、负载均衡、限流、熔断、降级

4. 调用执行层（Invocation Layer）
- 请求派发、线程池执行、超时控制、重试控制

5. 可观测性层（Observability Layer）
- 日志、指标、追踪上下文

6. 支撑层（Infrastructure Layer）
- 配置管理、定时器、工具库、错误码体系

### 4.2 关键数据流
1. Client 发起 RPC 请求到网关
2. 网关接入层完成连接与事件处理
3. 协议层完成解码，路由层选择后端实例
4. 治理层执行限流/熔断检查
5. 调用层转发请求并等待响应（含超时与重试）
6. 返回结果给 Client，并上报日志与指标

---

## 5. 项目目录结构（推荐）

```text
rpc-gateway/
├── CMakeLists.txt
├── README.md
├── cmake/
│   └── modules/
├── config/
│   ├── gateway.yaml
│   └── log.yaml
├── docs/
│   ├── architecture.md
│   ├── protocol.md
│   ├── benchmark.md
│   └── ops.md
├── scripts/
│   ├── build.sh
│   ├── run_gateway.sh
│   ├── run_backend_demo.sh
│   └── benchmark.sh
├── third_party/
├── src/
│   ├── main.cpp
│   ├── common/
│   │   ├── Status.h
│   │   ├── ErrorCode.h
│   │   ├── NonCopyable.h
│   │   ├── TimeUtil.h
│   │   └── ConfigLoader.h
│   ├── net/
│   │   ├── EventLoop.h
│   │   ├── Channel.h
│   │   ├── PollerEpoll.h
│   │   ├── TcpConnection.h
│   │   ├── Acceptor.h
│   │   └── Buffer.h
│   ├── protocol/
│   │   ├── RpcMessage.h
│   │   ├── Codec.h
│   │   └── Serializer.h
│   ├── rpc/
│   │   ├── RpcServer.h
│   │   ├── RpcClient.h
│   │   ├── RequestContext.h
│   │   ├── ServiceRegistry.h
│   │   └── MethodInvoker.h
│   ├── governance/
│   │   ├── LoadBalancer.h
│   │   ├── RateLimiter.h
│   │   ├── CircuitBreaker.h
│   │   ├── RetryPolicy.h
│   │   └── HealthChecker.h
│   ├── concurrency/
│   │   ├── ThreadPool.h
│   │   ├── BlockingQueue.h
│   │   └── TimerQueue.h
│   ├── observability/
│   │   ├── Logger.h
│   │   ├── Metrics.h
│   │   └── Tracer.h
│   └── app/
│       ├── GatewayApp.h
│       └── GatewayApp.cpp
├── tests/
│   ├── net/
│   ├── protocol/
│   ├── governance/
│   └── rpc/
└── benchmark/
    ├── client_bench.cpp
    └── scenarios/
```

---

## 6. 里程碑规划（8 周）

### 第 1-2 周：网络与协议基建
- 完成 EventLoop + epoll + TcpConnection
- 完成消息协议编解码和粘包拆包

### 第 3-4 周：RPC 主流程
- 完成请求派发、线程池执行、同步/异步调用
- 完成超时控制和基础重试

### 第 5 周：治理模块
- 接入负载均衡、限流、熔断
- 完成后端健康检查机制

### 第 6 周：可观测性
- 接入结构化日志
- 完成核心指标采集和暴露

### 第 7 周：压测与调优
- 建立基线压测场景
- 优化热点路径（锁竞争、内存分配、系统调用）

### 第 8 周：测试与文档沉淀
- 增加单测/集成测试
- 输出架构文档、性能报告、故障案例分析

---

## 7. 简历可量化成果模板（示例）

- 基于 C++11 与 epoll 实现高性能 RPC 网关，支持长连接、多路复用、超时重试与服务治理。
- 在 8C16G 测试环境下实现稳定吞吐 XX 万 QPS，P99 延迟 XX ms，错误率低于 X%。
- 通过线程模型优化与批量发送策略，将峰值吞吐提升 XX%，CPU 利用率下降 XX%。
- 引入限流和熔断机制，在下游故障场景下将请求失败扩散率降低 XX%。

---

## 8. 验收标准（用于判断项目是否达到“可投递”）

1. 能稳定运行并支撑分钟级持续压测
2. 有完整日志、指标和基本追踪能力
3. 有单测和关键链路集成测试
4. 有性能优化前后对比数据
5. 有规范文档（架构、协议、压测、复盘）

达到以上 5 点，该项目即可作为大厂筛选阶段的核心项目之一。
