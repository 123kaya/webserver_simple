# C++ 高性能 RPC 微服务网关项目 - 基础版本 (README_base.md)

## 一、项目目标与功能范围

### 1.1 项目目标
构建一个面向快速交付的 C++ 高性能 RPC 微服务网关基础版本（原型），基于开源组件快速实现端到端可用的转发与治理能力。项目强调"开源优先"，为后续自研组件替换奠定基础，最终目标是实现生产级高并发 RPC 网关，支持服务治理、可观测性和持续迭代。

### 1.2 核心功能（分阶段实现）

#### A. 网络与通信能力（现阶段：基于 brpc）
- 基于 brpc 的高性能 HTTP/BAIDU_RPC/gRPC 协议支持
- 长连接管理与连接池
- 非阻塞 I/O 与异步处理

#### B. RPC 调用能力（现阶段：brpc 转发）
- 请求-响应模型
- 同步/异步调用支持
- 请求超时控制与失败重试
- 调用上下文透传（trace_id 等）

#### C. 服务治理能力（逐步实现）
- 客户端负载均衡：轮询、随机、最少连接
- 限流：令牌桶算法
- 熔断：失败率阈值触发
- 健康检查：定期探测后端状态

#### D. 可观测性（现阶段：基础实现）
- 结构化日志（spdlog）
- 核心监控指标：QPS、错误率、延迟分位
- 基础链路追踪：trace_id 透传

#### E. 工程化能力
- 配置文件加载（JSON）
- 单元测试 + 集成测试（gtest）
- 压测脚本与性能验证
- CMake 构建与脚本化部署

---

## 二、技术栈

### 2.1 语言与标准
- C++11（主）
- 少量 Bash 脚本（构建、测试、压测）

### 2.2 操作系统与系统能力
- Linux（Ubuntu 20.04+ 或 CentOS 7+）
- GCC 9.0+ 或 Clang 10.0+
- CMake 3.16+、Ninja
- gdb、perf、valgrind（调试与性能分析）

### 2.3 已安装依赖（vcpkg）
- **brpc**: 百度开源的工业级 RPC 框架，支持多种协议
- **spdlog**: 高性能异步日志库
- **gtest**: Google Test 单元测试框架

### 2.4 推荐补充依赖
- **nlohmann-json**: JSON 序列化/解析
- **prometheus-cpp**: Prometheus 客户端库，用于监控指标
- **moodycamel-concurrentqueue**: 高性能并发队列

### 2.5 数据与协议
- 现阶段：HTTP/JSON（快速验证）
- 后续：自定义 RPC 二进制协议 + Protobuf 序列化

### 2.6 日志与监控
- 日志库：spdlog（结构化 JSON 日志）
- 监控方案：prometheus-cpp 或文本指标输出

---

## 三、需要学习的框架与开源组件

### 3.1 必学（现阶段重点）
1. **brpc**：学习工业级 RPC 框架的使用和架构思想
2. **spdlog**：高性能日志实践，结构化日志设计
3. **gtest**：测试用例组织、断言、测试夹具
4. **CMake**：现代 C++ 项目构建系统

### 3.2 强烈建议补充（为自研做准备）
1. **muduo**：学习 Reactor 线程模型和网络编程
2. **protobuf**：协议定义、编解码、版本兼容
3. **grpc**：理解标准化 RPC 生态
4. **prometheus-cpp**：指标采集与导出

### 3.3 学习重点建议
- 优先掌握架构思想而非 API 细节：
  - 网络线程与业务线程的职责边界
  - 请求生命周期管理（从接收到响应）
  - 异常、超时、重试的一致性处理
  - 可观测性埋点位置设计

---

## 四、整体架构设计

### 4.1 架构分层（借鉴自研设计，适配开源实现）

```
┌─────────────────────────────────────┐
│          客户端层 (Client)           │
│  • HTTP/REST API                    │
│  • RPC 客户端                       │
├─────────────────────────────────────┤
│        网关接入层 (Gateway Layer)    │
│  • brpc::Server (HTTP 服务器)       │
│  • 请求解析与路由                   │
├─────────────────────────────────────┤
│      服务治理层 (Governance Layer)  │
│  • 负载均衡 (LoadBalancer)          │
│  • 限流 (RateLimiter)               │
│  • 熔断 (CircuitBreaker)            │
│  • 健康检查 (HealthChecker)          │
├─────────────────────────────────────┤
│        后端调用层 (Backend Layer)    │
│  • brpc::Channel (RPC 客户端)       │
│  • 连接池管理                        │
│  • 异步调用支持                      │
├─────────────────────────────────────┤
│      可观测层 (Observability)        │
│  • 日志 (spdlog)                    │
│  • 指标 (prometheus-cpp)            │
│  • 链路追踪                          │
├─────────────────────────────────────┤
│        支撑层 (Infrastructure)       │
│  • 配置管理 (nlohmann-json)         │
│  • 错误码体系                        │
│  • 工具库                            │
└─────────────────────────────────────┘
```

1. **网关接入层**: 基于 brpc::Server 接收 HTTP 请求，解析并路由
2. **服务治理层**: 实现负载均衡、限流、熔断等治理功能
3. **后端调用层**: 使用 brpc::Channel 进行高效 RPC 调用
4. **可观测层**: 提供日志、指标、追踪
5. **支撑层**: 配置、错误码、工具函数

### 4.2 关键数据流
1. Client 发起 HTTP 请求到网关
2. 网关接入层完成请求解析
3. 治理层执行限流/熔断检查，选择后端
4. 后端调用层转发请求并等待响应（含超时重试）
5. 返回结果给 Client，并上报日志与指标

---

## 五、项目目录结构（推荐）

```
rpc-gateway/
├── CMakeLists.txt              # 主构建文件
├── vcpkg.json                  # vcpkg 依赖配置
├── README_base.md              # 本文档
├── config/
│   ├── gateway.json            # 网关配置示例
│   └── logging.json            # 日志配置
├── src/
│   ├── main.cpp                # 程序入口
│   ├── gateway/
│   │   ├── gateway_server.h/cpp    # 网关服务器 (brpc::Server)
│   │   ├── http_handler.h/cpp       # HTTP 请求处理器
│   │   └── route_config.h/cpp       # 路由配置
│   ├── governance/
│   │   ├── load_balancer.h/cpp      # 负载均衡器
│   │   ├── rate_limiter.h/cpp       # 限流器
│   │   ├── circuit_breaker.h/cpp    # 熔断器
│   │   └── health_checker.h/cpp     # 健康检查
│   ├── backend/
│   │   ├── rpc_client.h/cpp         # RPC 客户端 (brpc::Channel)
│   │   └── connection_pool.h/cpp    # 连接池
│   ├── observability/
│   │   ├── logger.h/cpp             # 日志组件 (spdlog)
│   │   ├── metrics.h/cpp            # 指标收集 (prometheus-cpp)
│   │   └── tracer.h/cpp             # 链路追踪
│   ├── common/
│   │   ├── config_loader.h/cpp      # 配置加载器 (nlohmann-json)
│   │   ├── error_code.h             # 错误码定义
│   │   ├── status.h                 # 状态类
│   │   └── utils.h/cpp              # 工具函数
│   └── concurrency/
│       ├── thread_pool.h/cpp        # 线程池 (可选自研)
│       └── blocking_queue.h/cpp     # 阻塞队列
├── tests/
│   ├── unit/                       # 单元测试
│   │   ├── gateway/
│   │   ├── governance/
│   │   └── backend/
│   └── integration/                # 集成测试
│       └── gateway_test.cpp
├── scripts/
│   ├── build.sh                    # 构建脚本
│   ├── run_gateway.sh              # 运行脚本
│   ├── run_backend_mock.sh         # 后端模拟服务
│   └── benchmark.sh                # 压测脚本
├── docs/                          # 文档目录
│   ├── architecture.md            # 架构详解
│   ├── api.md                     # API 文档
│   ├── benchmark.md               # 压测报告
│   └── deployment.md              # 部署指南
└── benchmark/
    ├── client_bench.cpp           # 压测客户端
    └── scenarios/                 # 压测场景
```

---

## 六、里程碑规划（8 周，从开源到自研）

### 第 1-2 周：环境搭建与基础原型
- [x] vcpkg 环境配置，安装 brpc、spdlog、gtest
- [ ] 基于 brpc 实现基础 HTTP 服务器（echo 服务）
- [ ] 实现基础 HTTP 网关（接收请求，转发到后端）
- [ ] 单元测试框架搭建与基础测试

### 第 3-4 周：核心功能实现
- [ ] 路由配置与后端管理（JSON 配置）
- [ ] 负载均衡（轮询、随机、最少连接）
- [ ] 超时控制与重试机制
- [ ] 基础限流（令牌桶算法）

### 第 5 周：治理与可观测
- [ ] 熔断器实现（失败率触发）
- [ ] 健康检查机制
- [ ] 结构化日志集成（spdlog）
- [ ] 监控指标暴露（prometheus-cpp）

### 第 6 周：测试与优化
- [ ] 完整单元测试覆盖（gtest）
- [ ] 集成测试与 mock 后端
- [ ] 性能调优（连接池、异步处理）
- [ ] 压测脚本与基线测试

### 第 7-8 周：自研准备与文档
- [ ] 分析 brpc 实现，设计自研替换方案
- [ ] 实现基础自研组件（线程池、配置加载器）
- [ ] 输出架构文档、性能报告
- [ ] CI/CD 流水线搭建与文档完善

---

## 七、验收标准（项目可投递标准）

1. **稳定运行**: 能稳定运行并支撑分钟级持续压测（QPS 1000+）
2. **完整可观测**: 有结构化日志、核心指标和基础追踪能力
3. **测试覆盖**: 有单元测试和关键链路集成测试
4. **性能验证**: 有性能测试数据和优化前后对比
5. **规范文档**: 有架构、API、压测、部署等规范文档

达到以上 5 点，该项目即可作为大厂筛选阶段的核心项目。

---

## 八、简历可量化成果模板（示例）

- 基于 C++11 与 brpc 实现高性能 RPC 网关，支持 HTTP 转发、负载均衡、超时重试与服务治理。
- 在 8C16G 测试环境下实现稳定吞吐 X 万 QPS，P99 延迟 X ms，错误率低于 X%。
- 通过连接池优化与异步处理，将峰值吞吐提升 XX%，CPU 利用率下降 XX%。
- 引入限流和熔断机制，在下游故障场景下将请求失败扩散率降低 XX%。

---

## 九、开发环境与依赖安装

### 系统要求
- Linux (Ubuntu 20.04+ 或 CentOS 7+)
- GCC 9.0+ 或 Clang 10.0+
- CMake 3.16+
- 4GB+ RAM, 10GB+ 磁盘空间

### 环境搭建

```bash
# 1. 安装系统依赖
sudo apt update
sudo apt install -y build-essential cmake ninja-build git curl python3

# 2. 克隆项目
git clone <repository-url>
cd rpc-gateway

# 3. 安装 vcpkg（如果尚未安装）
git clone https://github.com/microsoft/vcpkg.git ./vcpkg
./vcpkg/bootstrap-vcpkg.sh

# 4. 安装项目依赖（已配置在 vcpkg.json 中）
./vcpkg/vcpkg install

# 5. 构建项目
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_TOOLCHAIN_FILE=./vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build
```

### 验证安装

```bash
# 运行测试验证
cd build
ctest --output-on-failure

# 检查可执行文件
ls -la bin/
# 应该看到 rpc_gateway 可执行文件
```

---

## 十、快速开始

### 1. 构建项目

```bash
# 确保依赖已安装
./vcpkg/vcpkg install

# 构建
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=./vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build
```

### 2. 配置网关

创建 `config/gateway.json`：

```json
{
  "gateway": {
    "listen_port": 8080,
    "thread_pool_size": 8
  },
  "routes": [
    {
      "path": "/api/echo",
      "method": "POST",
      "backend": [
        {
          "host": "127.0.0.1",
          "port": 9000,
          "protocol": "http"
        }
      ]
    }
  ],
  "governance": {
    "load_balancer": "round_robin",
    "rate_limit": {
      "qps": 1000
    }
  },
  "logging": {
    "level": "info",
    "format": "json"
  }
}
```

### 3. 启动 Mock 后端服务

```bash
# 使用 Python 启动简单 HTTP 服务
cd /tmp
python3 -c "
from http.server import HTTPServer, BaseHTTPRequestHandler
import json

class MockHandler(BaseHTTPRequestHandler):
    def do_POST(self):
        if self.path == '/api/echo':
            self.send_response(200)
            self.send_header('Content-type', 'application/json')
            self.end_headers()
            data = json.loads(self.rfile.read(int(self.headers['Content-Length'])).decode())
            response = {'result': data.get('message', ''), 'status': 'ok'}
            self.wfile.write(json.dumps(response).encode())
        else:
            self.send_response(404)
            self.end_headers()

server = HTTPServer(('127.0.0.1', 9000), MockHandler)
print('Mock backend running on port 9000')
server.serve_forever()
" &
```

### 4. 运行网关

```bash
# 启动网关
./build/bin/rpc_gateway --config config/gateway.json
```

### 5. 测试请求

```bash
# 发送测试请求
curl -X POST http://localhost:8080/api/echo \
  -H "Content-Type: application/json" \
  -d '{"message": "Hello, RPC Gateway!"}'

# 预期响应
{
  "result": "Hello, RPC Gateway!",
  "status": "ok"
}
```

---

## 十一、核心实现示例

### 基于 brpc 的网关服务器

```cpp
#include <brpc/server.h>
#include <brpc/restful.h>
#include "gateway/gateway_server.h"

class GatewayService : public brpc::RestfulService {
public:
    GatewayService(RouteConfig* config, LoadBalancer* lb)
        : route_config_(config), load_balancer_(lb) {}

    void ProcessHttpRequest(const brpc::Controller* cntl,
                           brpc::RestfulRequest* request,
                           brpc::RestfulResponse* response) override {
        // 1. 解析请求
        std::string path = request->path();
        std::string method = request->method();

        // 2. 查找路由
        auto route = route_config_->find_route(path, method);
        if (!route) {
            response->set_status_code(404);
            return;
        }

        // 3. 选择后端
        auto backend = load_balancer_->select_backend(route->backends);
        if (!backend) {
            response->set_status_code(503);
            return;
        }

        // 4. 转发请求
        brpc::Channel channel;
        brpc::ChannelOptions options;
        options.protocol = brpc::PROTOCOL_HTTP;
        options.timeout_ms = 5000;

        if (channel.Init(backend->host.c_str(), backend->port, &options) != 0) {
            response->set_status_code(502);
            return;
        }

        brpc::Controller rpc_cntl;
        rpc_cntl.http_request().uri() = path;
        rpc_cntl.http_request().set_method(brpc::HTTP_METHOD_POST);
        rpc_cntl.request_attachment() = cntl->request_attachment();

        channel.CallMethod(NULL, &rpc_cntl, NULL, NULL, NULL);

        if (rpc_cntl.Failed()) {
            response->set_status_code(502);
            return;
        }

        // 5. 返回响应
        response->set_content_type("application/json");
        response->set_status_code(rpc_cntl.http_response().status_code());
        response->set_body(rpc_cntl.response_attachment().to_string());
    }

private:
    RouteConfig* route_config_;
    LoadBalancer* load_balancer_;
};
```

### 负载均衡器实现

```cpp
class LoadBalancer {
public:
    enum Algorithm { ROUND_ROBIN, RANDOM, LEAST_CONNECTIONS };

    LoadBalancer(Algorithm algo = ROUND_ROBIN) : algorithm_(algo), current_(0) {}

    std::shared_ptr<Backend> select_backend(const std::vector<std::shared_ptr<Backend>>& backends) {
        if (backends.empty()) return nullptr;

        switch (algorithm_) {
            case ROUND_ROBIN:
                return round_robin_select(backends);
            case RANDOM:
                return random_select(backends);
            case LEAST_CONNECTIONS:
                return least_connections_select(backends);
            default:
                return backends[0];
        }
    }

private:
    std::shared_ptr<Backend> round_robin_select(const std::vector<std::shared_ptr<Backend>>& backends) {
        size_t index = current_.fetch_add(1) % backends.size();
        return backends[index];
    }

    std::shared_ptr<Backend> random_select(const std::vector<std::shared_ptr<Backend>>& backends) {
        size_t index = rand() % backends.size();
        return backends[index];
    }

    std::shared_ptr<Backend> least_connections_select(const std::vector<std::shared_ptr<Backend>>& backends) {
        auto min_it = std::min_element(backends.begin(), backends.end(),
            [](const auto& a, const auto& b) { return a->active_connections < b->active_connections; });
        return *min_it;
    }

    Algorithm algorithm_;
    std::atomic<size_t> current_;
};
```

---

## 十二、测试策略

### 单元测试

```cpp
// tests/unit/governance/load_balancer_test.cpp
#include <gtest/gtest.h>
#include "governance/load_balancer.h"

TEST(LoadBalancerTest, RoundRobinSelection) {
    LoadBalancer lb(LoadBalancer::ROUND_ROBIN);

    std::vector<std::shared_ptr<Backend>> backends = {
        std::make_shared<Backend>("host1", 9000),
        std::make_shared<Backend>("host2", 9001),
        std::make_shared<Backend>("host3", 9002)
    };

    // 测试轮询选择
    auto b1 = lb.select_backend(backends);
    auto b2 = lb.select_backend(backends);
    auto b3 = lb.select_backend(backends);
    auto b4 = lb.select_backend(backends);

    EXPECT_EQ(b1->host, "host1");
    EXPECT_EQ(b2->host, "host2");
    EXPECT_EQ(b3->host, "host3");
    EXPECT_EQ(b4->host, "host1");
}
```

### 集成测试

```bash
# scripts/run_integration_test.sh
#!/bin/bash

# 启动 mock 后端
./scripts/run_backend_mock.sh &
BACKEND_PID=$!

# 启动网关
./build/bin/rpc_gateway --config config/test_gateway.json &
GATEWAY_PID=$!

# 等待服务启动
sleep 2

# 运行测试
cd build
ctest -R integration

# 清理
kill $GATEWAY_PID $BACKEND_PID
```

---

## 十三、自研替换路线图

### 阶段 1：基础组件自研（低风险）
- [ ] 自研线程池替代 std::thread 简单封装
- [ ] 自研配置加载器替代 nlohmann-json
- [ ] 自研日志组件替代 spdlog（学习目的）

### 阶段 2：网络层自研（中风险）
- [ ] 自研 HTTP 解析器替代 brpc HTTP 处理
- [ ] 自研连接池管理（基于 epoll）
- [ ] 自研异步框架（muduo 风格）

### 阶段 3：RPC 协议自研（高风险）
- [ ] 自研 RPC 协议替代 brpc 协议
- [ ] 自研序列化机制（Protobuf）
- [ ] 自研服务发现机制

### 替换原则
1. **渐进式替换**：从外围组件开始，核心功能最后替换
2. **兼容性保证**：通过接口抽象保持 API 兼容
3. **性能对比**：每次替换后进行性能测试，确保不下降
4. **回滚能力**：保留旧实现，支持快速回滚

---

## 十四、性能目标

### 基准性能指标
- **QPS**: 10,000+ (单机, 8 核 CPU)
- **延迟**: P95 < 10ms, P99 < 50ms
- **并发连接**: 10,000+
- **内存使用**: < 500MB (稳定状态)
- **CPU 使用**: < 70% (峰值负载)

### 压测命令示例

```bash
# 使用 wrk 进行 HTTP 压测
wrk -t8 -c200 -d60s \
  -H "Content-Type: application/json" \
  -s post.lua \
  http://localhost:8080/api/echo

# post.lua
request = function()
    return wrk.format("POST", "/api/echo", {["Content-Type"] = "application/json"},
                     '{"message": "performance test"}')
end
```

---

## 十五、注意事项与最佳实践

- **依赖管理**: 使用 vcpkg 管理所有第三方依赖，确保版本一致性
- **编译优化**: Release 模式下启用 -O3 优化，开启 LTO (Link Time Optimization)
- **内存管理**: 注意 brpc 的内存池使用，避免内存泄漏
- **异步编程**: 熟悉 brpc 的异步调用模式，正确处理回调
- **错误处理**: 完善错误码体系，提供清晰的错误信息
- **日志规范**: 使用结构化日志，便于问题排查和监控

---

## 十六、学习建议

1. **brpc 官方文档**: 深入理解 brpc 的架构和使用模式
2. **muduo 网络库**: 学习 Reactor 线程模型，为自研做准备
3. **网络编程**: 掌握 epoll、异步 I/O、连接管理
4. **RPC 系统**: 理解 RPC 协议设计、服务治理原理
5. **高性能编程**: 掌握零拷贝、内存池、锁优化等技术
6. **测试驱动**: 编写高质量的单元测试和集成测试

---

## 十七、贡献与反馈

欢迎提交 Issue 和 Pull Request！

- **Issue**: 报告 bug、提出功能建议
- **PR**: 提交代码改进，请确保通过所有测试
- **讨论**: 技术问题可以在 Issue 中讨论

---

**下一步建议**:
1. 实现基础的 brpc HTTP 服务器
2. 添加路由配置和后端管理
3. 集成负载均衡功能
4. 添加单元测试覆盖

项目正在快速发展中，欢迎参与贡献！
