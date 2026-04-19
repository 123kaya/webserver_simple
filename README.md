# C++ 高性能 RPC 微服务网关（插拔式架构）

## 📋 项目概述

### 1.1 项目愿景
构建一个**高性能、可扩展、插拔式**的 C++ RPC 微服务网关，基于 brpc 快速实现生产级 RPC 转发与服务治理能力。核心设计理念是**接口抽象化、模块解耦化**，使 RPC 框架、服务治理策略、可观测性组件等核心模块支持"即插即用"，为后续平滑替换为自研 RPC 框架/组件奠定基础。

### 1.2 核心价值
- **快速落地**：基于成熟的 brpc 生态，快速实现端到端 RPC 网关能力
- **灵活演进**：通过接口抽象和依赖注入，支持渐进式替换核心组件
- **生产就绪**：内置限流、熔断、负载均衡、监控等生产级特性
- **工程规范**：完善的测试体系、文档体系和性能基准

---

## 🎯 核心特性

| 维度 | 核心能力 | 插拔式设计体现 |
|------|----------|----------------|
| **网络通信** | HTTP/BAIDU_RPC/gRPC 协议支持、长连接管理、异步 I/O | 抽象 `IGatewayServer`/`IRpcClient` 接口，brpc 作为默认实现 |
| **RPC 调用** | 同步/异步调用、超时控制、重试、上下文透传 | 调用逻辑与 RPC 框架解耦，仅依赖抽象接口 |
| **服务治理** | 负载均衡（轮询/随机/最少连接）、令牌桶限流、熔断、健康检查 | 治理策略抽象为接口，支持动态替换实现 |
| **可观测性** | 结构化日志、Prometheus 指标、链路追踪 | 日志/指标接口抽象，适配不同采集组件 |
| **工程化** | 配置加载、模块化构建、全量测试 | 配置与业务解耦，模块依赖通过接口注入 |

---

## 🏗️ 系统架构设计

### 2.1 分层架构（抽象层 + 实现层）

整体架构分为"抽象接口层"和"具体实现层"，抽象层定义核心能力契约，实现层基于 brpc 等组件落地，后续替换自研组件仅需新增实现层，无需修改抽象层和核心逻辑。

```
┌─────────────────────────────────────────────────────────────────┐
│ 客户端层（Client）                                              │
│ - HTTP/REST 客户端 / RPC 客户端                                  │
├─────────────────────────────────────────────────────────────────┤
│ 网关接入层（Gateway Access Layer）                              │
│ ├─ 抽象层：IGatewayServer / IHttpRequestHandler                  │
│ └─ 实现层：BrpcGatewayServer（基于 brpc::Server）                 │
├─────────────────────────────────────────────────────────────────┤
│ 服务治理层（Service Governance Layer）                          │
│ ├─ 抽象层：ILoadBalancer / IRateLimiter / ICircuitBreaker       │
│ └─ 实现层：RoundRobinBalancer / TokenBucketLimiter / ...         │
├─────────────────────────────────────────────────────────────────┤
│ 后端调用层（Backend Call Layer）                                │
│ ├─ 抽象层：IRpcClient / IConnectionPool / IRetryStrategy         │
│ └─ 实现层：BrpcRpcClient（基于 brpc::Channel）                   │
├─────────────────────────────────────────────────────────────────┤
│ 可观测性层（Observability Layer）                                │
│ ├─ 抽象层：ILogger / IMetricsCollector / ITracer                │
│ └─ 实现层：SpdlogLogger / PrometheusMetrics / ...                │
├─────────────────────────────────────────────────────────────────┤
│ 基础支撑层（Infrastructure Layer）                               │
│ ├─ 抽象层：IConfigLoader / IErrorCode / IUtils                   │
│ └─ 实现层：JsonConfigLoader / BrpcErrorAdapter / ...             │
└─────────────────────────────────────────────────────────────────┘
```

### 2.2 核心数据流

1. 客户端发起 HTTP/RPC 请求至网关接入层
2. `IGatewayServer` 实现（BrpcGatewayServer）解析请求，透传上下文（trace_id 等）
3. 服务治理层通过抽象接口完成限流/熔断检查、负载均衡选路
4. 后端调用层通过 `IRpcClient` 实现（BrpcRpcClient）转发请求至后端服务，处理超时/重试
5. 响应回流至客户端，同时可观测性层通过抽象接口记录日志、上报指标
6. 所有核心逻辑仅依赖抽象接口，替换实现时数据流逻辑无变更

### 2.3 设计模式支撑

- **接口隔离模式**：为不同能力维度定义细粒度接口（如 `ILoadBalancer`/`IRateLimiter`/`IRpcClient`）
- **策略模式**：服务治理策略（负载均衡/限流）基于策略接口动态切换
- **适配器模式**：将 brpc 等第三方组件适配到自定义抽象接口
- **工厂模式**：通过工厂类创建具体实现（如 `RpcClientFactory` 创建 brpc/自研 RPC 客户端）

---

## 📂 项目目录结构

遵循"接口与实现分离、模块化解耦"原则，目录结构设计如下：

```
rpc-gateway/
├── CMakeLists.txt                      # 主构建文件（接口库 + 实现库分离）
├── vcpkg.json                          # vcpkg 依赖配置
├── README.md                           # 项目文档（本文件）
├── README_architecture.md              # 架构设计详细文档
├── config/                             # 配置文件目录
│   ├── gateway.json                    # 网关核心配置（指定实现类、治理策略等）
│   ├── logging.json                    # 日志配置
│   └── metrics.json                    # 监控指标配置
├── include/                            # 抽象接口头文件（对外暴露，稳定）
│   ├── gateway/
│   │   ├── igateway_server.h           # IGatewayServer 接口
│   │   └── ihttp_handler.h             # IHttpRequestHandler 接口
│   ├── governance/
│   │   ├── iload_balancer.h            # ILoadBalancer 接口
│   │   ├── irate_limiter.h             # IRateLimiter 接口
│   │   ├── icircuit_breaker.h          # ICircuitBreaker 接口
│   │   └── ihealth_checker.h           # IHealthChecker 接口
│   ├── backend/
│   │   ├── irpc_client.h               # IRpcClient 接口
│   │   ├── iconnection_pool.h          # IConnectionPool 接口
│   │   └── iretry_strategy.h           # IRetryStrategy 接口
│   ├── observability/
│   │   ├── ilogger.h                   # ILogger 接口
│   │   ├── imetrics_collector.h        # IMetricsCollector 接口
│   │   └── itracer.h                   # ITracer 接口
│   ├── common/
│   │   ├── iconfig_loader.h            # IConfigLoader 接口
│   │   ├── status.h                    # 通用状态类
│   │   ├── error_code.h                # 通用错误码定义
│   │   └── request_context.h           # 请求上下文
│   └── factory/                        # 工厂接口（创建具体实现）
│       ├── irpc_client_factory.h
│       └── iload_balancer_factory.h
├── src/                                # 具体实现代码（可替换）
│   ├── impl/                           # 基于第三方组件的实现（brpc/spdlog 等）
│   │   ├── gateway/
│   │   │   ├── brpc_gateway_server.h
│   │   │   └── brpc_gateway_server.cpp
│   │   ├── governance/
│   │   │   ├── round_robin_balancer.h/cpp
│   │   │   ├── token_bucket_limiter.h/cpp
│   │   │   └── error_rate_circuit_breaker.h/cpp
│   │   ├── backend/
│   │   │   ├── brpc_rpc_client.h/cpp
│   │   │   └── brpc_connection_pool.h/cpp
│   │   ├── observability/
│   │   │   ├── spdlog_logger.h/cpp
│   │   │   └── prometheus_metrics.h/cpp
│   │   └── common/
│   │       ├── json_config_loader.h/cpp
│   │       └── utils.cpp
│   ├── core/                           # 核心业务逻辑（仅依赖抽象接口）
│   │   ├── gateway_core.h/cpp          # 网关核心逻辑（接入+治理+转发）
│   │   └── response_handler.h/cpp      # 响应处理逻辑
│   ├── factory/                        # 工厂实现（创建 brpc 版本的组件）
│   │   ├── brpc_rpc_client_factory.h/cpp
│   │   └── default_load_balancer_factory.h/cpp
│   └── main.cpp                        # 程序入口（通过工厂创建实现，注入核心逻辑）
├── tests/                              # 测试目录（针对抽象接口，适配不同实现）
│   ├── unit/
│   │   ├── gateway/                    # 接入层接口测试
│   │   ├── governance/                 # 治理层接口测试
│   │   ├── backend/                    # 后端调用层接口测试
│   │   └── common/                     # 通用组件测试
│   ├── integration/                    # 集成测试（基于 brpc 实现）
│   │   └── gateway_integration_test.cpp
│   └── mock/                           # 模拟实现（用于单元测试，替代 brpc）
│       ├── mock_rpc_client.h/cpp
│       └── mock_load_balancer.h/cpp
├── scripts/                            # 构建/运行/测试脚本
│   ├── build.sh                        # 模块化构建脚本（支持指定实现）
│   ├── run_gateway.sh                  # 运行网关
│   ├── run_mock_backend.sh             # 启动模拟后端
│   └── benchmark.sh                    # 压测脚本
├── docs/                               # 文档目录
│   ├── architecture.md                 # 架构设计文档
│   ├── api_interface.md                # 抽象接口文档
│   ├── replace_guide.md                # 自研组件替换指南
│   └── performance.md                  # 性能测试报告
└── benchmark/                          # 压测工具
    ├── client_bench.cpp                # 压测客户端
    └── scenarios/                      # 压测场景配置
```

### 目录设计核心亮点

1. **`include/` 仅存放抽象接口**：无任何第三方组件依赖，作为项目"稳定契约"
2. **`src/impl/` 存放具体实现**：基于 brpc/spdlog 等的实现，后续替换自研组件时，仅需新增 `src/impl/self_rpc/` 等目录，无需修改核心逻辑
3. **`src/core/` 是网关核心业务逻辑**：仅依赖 `include/` 中的抽象接口，与具体实现解耦
4. **`tests/mock/` 提供接口的模拟实现**：单元测试不依赖第三方组件，保证测试稳定性
5. **工厂模式集中管理实现类创建**：入口函数仅通过工厂获取实现实例，无硬编码依赖

---

## 🔧 技术栈

### 3.1 核心依赖（已集成）

| 依赖名称 | 版本要求 | 用途 | 插拔式适配方式 |
|----------|----------|------|----------------|
| **brpc** | ≥ 1.6.0 | 基础 RPC 服务端/客户端、HTTP 协议处理 | 适配为 `IGatewayServer`/`IRpcClient` 接口实现 |
| **spdlog** | ≥ 1.11.0 | 高性能结构化日志 | 封装为 `ILogger` 接口，适配 JSON 日志格式 |
| **nlohmann-json** | ≥ 3.11.0 | 配置解析、结构化数据序列化 | 封装为 `IConfigLoader` 接口 |
| **prometheus-cpp** | ≥ 1.0.0 | 监控指标采集与导出 | 封装为 `IMetricsCollector` 接口 |
| **concurrentqueue** | ≥ 1.0.3 | 高性能并发队列，用于异步任务调度 | 封装为 `IConcurrentQueue` 接口 |
| **gtest** | ≥ 1.12.0 | 单元测试/集成测试框架 | 针对抽象接口编写测试，适配不同实现 |

### 3.2 语言与构建工具

- **语言**：C++17（强类型接口、constexpr、std::variant 等特性支撑模块化）
- **构建工具**：CMake 3.16+（支持模块化构建、接口库分离）
- **包管理**：vcpkg（统一管理第三方依赖）
- **系统**：Linux（Ubuntu 20.04+/CentOS 7+）、GCC 9.0+/Clang 10.0+

---

## 🚀 快速开始

### 4.1 环境准备

```bash
# 安装 vcpkg（如果未安装）
git clone https://github.com/microsoft/vcpkg.git ~/vcpkg
~/vcpkg/bootstrap-vcpkg.sh

# 克隆项目
git clone <your-repo-url>
cd rpc-gateway
```

### 4.2 构建项目

```bash
# 使用构建脚本（推荐）
./scripts/build.sh

# 或手动构建
mkdir -p build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=~/vcpkg/scripts/buildsystems/vcpkg.cmake
make -j$(nproc)
```

### 4.3 运行网关

```bash
# 启动模拟后端（用于测试）
./scripts/run_mock_backend.sh &

# 启动网关
./scripts/run_gateway.sh --config config/gateway.json
```

### 4.4 测试验证

```bash
# 单元测试（仅测试抽象接口，不依赖 brpc）
cd build && ctest -R unit_* -V

# 集成测试（基于 brpc 实现）
cd build && ctest -R integration_* -V

# 压测验证
./scripts/benchmark.sh --target http://localhost:8080/api/echo --duration 60s
```

---

## 📝 配置说明

### 5.1 网关核心配置（config/gateway.json）

```json
{
  "gateway": {
    "listen_port": 8080,
    "server_impl": "brpc",
    "thread_pool_size": 8,
    "max_connections": 10000
  },
  "rpc_client": {
    "impl": "brpc",
    "timeout_ms": 5000,
    "max_retries": 3,
    "connection_pool_size": 100
  },
  "governance": {
    "load_balancer": "round_robin",
    "rate_limit_qps": 1000,
    "circuit_breaker": {
      "enabled": true,
      "failure_threshold": 5,
      "recovery_timeout_ms": 30000
    }
  },
  "observability": {
    "logger_impl": "spdlog",
    "logger_level": "info",
    "metrics_impl": "prometheus",
    "metrics_port": 9090
  },
  "backends": [
    {
      "service_name": "user-service",
      "hosts": ["127.0.0.1:8081", "127.0.0.1:8082"],
      "protocol": "baidu_std"
    }
  ]
}
```

### 5.2 配置驱动的实现选择

所有实现类选择、策略切换均通过配置文件完成，示例：

```json
{
  // 当前使用 brpc 实现
  "rpc_client": { "impl": "brpc" },
  
  // 未来替换为自研 RPC 时，只需修改配置
  // "rpc_client": { "impl": "self_rpc" }
}
```

---

## 🔄 自研组件替换路线

基于插拔式架构，自研组件替换遵循"接口兼容、渐进替换、灰度验证"原则，分三阶段实施：

### 6.1 阶段 1：外围组件替换（低风险）

**目标**：替换日志、配置、指标等非核心组件

**步骤**：
1. 基于 `ILogger` 接口实现自研日志组件，配置文件中指定 `logger_impl: self`
2. 基于 `IConfigLoader` 实现自研配置中心客户端（如 ETCD 适配）
3. 基于 `IMetricsCollector` 实现自研监控指标采集

**验证**：核心逻辑无修改，仅替换实现类，通过全量单元测试

### 6.2 阶段 2：服务治理组件替换（中风险）

**目标**：替换负载均衡、限流、熔断等治理组件

**步骤**：
1. 基于 `ILoadBalancer`/`IRateLimiter` 实现自研治理策略
2. 通过工厂模式动态切换治理策略（如配置 `load_balancer: self_least_conn`）
3. 灰度验证：部分流量使用自研策略，对比性能/稳定性

**验证**：治理策略替换后，网关转发逻辑无异常，性能不劣于 brpc 版本

### 6.3 阶段 3：核心 RPC 组件替换（高风险）

**目标**：替换 brpc 为自研 RPC 框架

**步骤**：
1. 基于 `IGatewayServer`/`IRpcClient` 实现自研 RPC 服务端/客户端
2. 搭建双版本网关集群，自研版本承接 10% 流量
3. 逐步提升自研版本流量占比，对比 QPS、延迟、错误率等指标
4. 全量切换后，保留 brpc 实现作为降级方案

**关键保障**：抽象接口兼容，核心逻辑（请求转发、治理、可观测性）无需修改

---

## 📊 性能目标

| 指标 | 基准值（brpc 版本） | 自研版本要求 |
|------|---------------------|--------------|
| **单机 QPS** | ≥ 10000（8C16G） | ≥ 9000（不劣于90%） |
| **延迟** | P95 < 10ms，P99 < 50ms | 与基准值持平 |
| **并发连接** | ≥ 10000 | ≥ 10000 |
| **错误率** | < 0.1%（正常场景） | < 0.1% |
| **内存占用** | < 500MB（稳定状态） | < 600MB |

---

## ✅ 最佳实践

### 7.1 开发规范

1. **接口稳定性**：`include/` 目录下的抽象接口一旦发布，禁止频繁修改，如需扩展采用"接口继承"方式
2. **依赖管理**：通过 CMake 接口库（`INTERFACE`）隔离抽象层与实现层依赖，避免实现层依赖渗透到核心逻辑
3. **测试覆盖**：针对抽象接口编写 100% 覆盖率的单元测试，具体实现仅需补充集成测试
4. **配置驱动**：所有实现类选择、策略切换均通过配置文件完成，无硬编码
5. **灰度验证**：自研组件替换后，先小流量验证，对比性能/稳定性指标，再全量切换

### 7.2 调试与优化

- 使用 `gdb` 调试核心逻辑，重点关注线程池和异步回调
- 使用 `perf` 分析热点函数，优化 CPU 密集型路径
- 使用 `valgrind` 检测内存泄漏，确保长期运行稳定性
- 定期执行压测，建立性能基线，监控性能退化

---

## 📚 相关文档

- [架构设计详解](docs/architecture.md)
- [抽象接口文档](docs/api_interface.md)
- [自研组件替换指南](docs/replace_guide.md)
- [性能测试报告](docs/performance.md)

---

## 🤝 贡献指南

欢迎提交 Issue 和 Pull Request！在贡献代码前，请确保：

1. 新增功能有对应的抽象接口定义
2. 单元测试覆盖率 ≥ 80%
3. 通过所有 CI 检查
4. 更新相关文档

---

## 📄 License

本项目采用 MIT License，详见 [LICENSE](LICENSE) 文件。

---

## 👥 联系方式

- 项目维护者：[Your Name]
- 邮箱：[your.email@example.com]
- 问题反馈：[GitHub Issues](https://github.com/your-repo/issues)
