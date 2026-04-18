# C++ 高性能 RPC 微服务网关项目 - 基础版本 (README_base.md)

## 一、现有项目设计文档解析

### 核心目标与功能
- **目标**：构建生产级 C++ RPC 网关，强调工程可用性、高并发、服务治理、可观测性。
- **核心功能**：
  - 网络：epoll + 非阻塞 I/O、主从 Reactor、长连接管理、粘包拆包。
  - RPC：请求-响应、同步/异步调用、超时、重试、上下文透传。
  - 治理：负载均衡、限流、熔断、降级、健康检查。
  - 可观测：结构化日志、监控指标、链路追踪。
  - 工程：配置、测试、压测、CMake 构建。

### 技术栈
- C++11、Linux (epoll、pthread)、CMake、GoogleTest。
- 协议：自定义二进制 + JSON/Protobuf。
- 日志/监控：spdlog/Prometheus。

### 架构分层
1. 接入层：连接管理。
2. 协议层：编解码。
3. 路由治理层：服务发现、LB、限流等。
4. 调用执行层：线程池、超时重试。
5. 可观测层：日志指标。
6. 支撑层：配置、工具。

### 里程碑 (8 周)
- 周1-2：网络 + 协议。
- 周3-4：RPC 主流程。
- 周5：治理。
- 周6：可观测。
- 周7：压测调优。
- 周8：测试文档。

### 验收标准
- 稳定运行、压测、日志指标、测试、文档。

## 二、用户技术能力评估
- **单Reactor模式**：基础事件驱动，适合入门网络编程。
- **Linux网络编程**：TCP/UDP、socket API，epoll基础。
- **线程池、MySQL连接池**：并发控制、资源池化经验。
- **RAII、单例模式**：C++ 资源管理、设计模式。
- **epoll、非阻塞IO**：高并发网络核心技能。

**评估**：具备网络编程基础和并发控制能力，适合快速原型开发。但缺乏多Reactor、自定义协议、复杂治理经验。需借助开源组件加速。

## 三、基于用户能力的项目路线重构

### 重构原则
- **快速实现**：优先使用开源组件，避免从零实现复杂模块。
- **技能匹配**：利用现有 epoll/线程池能力，逐步扩展。
- **高可移植**：vcpkg 管理依赖，避免系统污染。
- **渐进式**：基础版本快速可用，后续补齐自研部分。

### 新路线规划 (6 周，聚焦快速落地)
#### 周1：环境搭建与基础网络
- 安装 vcpkg，配置 brpc、spdlog、gtest。
- 实现单Reactor + epoll 基础服务器（基于用户技能）。
- 集成 brpc 作为 RPC 框架，解析协议。

#### 周2：RPC 集成与线程池
- 使用 brpc 实现请求-响应、异步调用。
- 集成现有 ThreadPool，处理并发请求。
- 添加超时控制（brpc 自带）。

#### 周3：治理模块 (简化版)
- 实现轮询负载均衡（简单算法）。
- 添加基础限流（令牌桶，使用开源库）。
- 集成健康检查（brpc 内置）。

#### 周4：可观测性
- 集成 spdlog 异步日志。
- 添加基础指标（QPS、错误率，使用 brpc metrics）。
- 实现 trace_id 透传。

#### 周5：测试与压测
- 使用 gtest 编写单元测试。
- 压测脚本（wrk），输出报告。
- 修复性能瓶颈。

#### 周6：文档与优化
- 输出 README_base.md 和架构文档。
- 代码 review，添加注释。
- 准备演示和复盘。

### 技术栈调整
- **框架**：brpc (Apache 开源，工业级 RPC，支持 HTTP/自定义协议)。
- **协议**：使用 brpc 的内置协议，后续自定义。
- **依赖管理**：vcpkg (CMake 集成，自动下载)。
- **日志**：spdlog (异步，高性能)。
- **测试**：gtest (已集成)。
- **其他**：保持 epoll、线程池自研，学习价值高。

### 里程碑对比
| 原路线 | 新路线 | 理由 |
|--------|--------|------|
| 自研 Reactor | 单Reactor + brpc | 利用用户技能，加速开发 |
| 自定义协议 | brpc 协议 | 开源成熟，避免复杂编解码 |
| 全自研治理 | 简化治理 + 开源 | 快速实现，降低难度 |
| 8周 | 6周 | 借助开源，缩短周期 |

## 四、详细设计文档 (基础版本)

### 4.1 项目目标
快速实现一个基于 brpc 的 C++ RPC 网关，支持高并发请求转发、服务治理、可观测性。后端可扩展为自研 RPC 和自定义协议。

### 4.2 核心功能 (简化版)
- **网络**：单Reactor + epoll 长连接管理。
- **RPC**：brpc 集成，同步/异步调用，超时重试。
- **治理**：轮询 LB、基础限流、健康检查。
- **可观测**：spdlog 日志、基础指标。
- **工程**：vcpkg 依赖、gtest 测试、CMake 构建。

### 4.3 技术栈
- **语言**：C++11。
- **框架**：brpc (RPC 核心)。
- **网络**：epoll (自研单Reactor)。
- **并发**：ThreadPool (自研)、pthread。
- **日志**：spdlog。
- **测试**：gtest。
- **依赖**：vcpkg。
- **构建**：CMake。

### 4.4 架构设计
#### 分层架构
1. **接入层**：TcpConnection + epoll (自研)。
2. **协议层**：brpc 编解码。
3. **治理层**：LB、限流 (简化)。
4. **调用层**：brpc 客户端 + ThreadPool。
5. **可观测层**：spdlog + 指标。
6. **支撑层**：配置、工具。

#### 数据流
1. Client 请求 → 接入层接收。
2. 协议层解码 → 治理层选择后端。
3. 调用层转发 (brpc) → 等待响应。
4. 返回结果 + 日志指标。

### 4.5 目录结构 (调整版)
```
rpc-gateway/
├── CMakeLists.txt
├── README_base.md
├── vcpkg.json  # vcpkg 配置
├── src/
│   ├── main.cpp
│   ├── common/  # Mutex, ConditionVariable, ThreadPool
│   ├── net/     # EventLoop, TcpConnection (单Reactor)
│   ├── rpc/     # BrpcClient, BrpcServer
│   ├── governance/  # LoadBalancer, RateLimiter
│   └── observability/  # Logger (spdlog), Metrics
├── tests/  # gtest 用例
└── scripts/  # 构建、运行脚本
```

### 4.6 实现指南
#### 环境搭建
```bash
# 安装 vcpkg (推荐固定版本以确保一致性)
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
git checkout 2023.11.20  # 固定版本，避免移植时版本不一致
./bootstrap-vcpkg.sh
export VCPKG_ROOT=/path/to/vcpkg

# 安装依赖 (使用 manifest 文件锁定版本)
vcpkg install --triplet x64-linux
```

#### vcpkg 版本一致性与移植
- **问题**：不同系统 vcpkg 版本可能导致库版本不一致，编译失败。
  - **解决方案**：
    - 使用 `git checkout <tag>` 固定 vcpkg 版本（如 2023.11.20）。
    - 创建 `vcpkg.json` manifest 文件，锁定依赖版本。
    - 示例 `vcpkg.json`：
    ```json
    {
        "$schema": "https://raw.githubusercontent.com/microsoft/vcpkg-tool/main/docs/vcpkg.schema.json",
        "name": "rpc-gateway",
        "version-string": "1.0.0",
        "builtin-baseline": "a42af01b72c28a8e1d7b48107b33e4f286a55ef6",
        "dependencies": [
          "gtest",
          "spdlog",
          "brpc"
        ]
    }  
```

  - 移植时，复制整个 vcpkg 目录，或在新系统重新安装相同版本。
- **为什么不放在 third_party**：vcpkg 是包管理工具，不是源码库。放在项目内会增加仓库大小，且不利于版本控制。推荐系统级安装，或提供安装脚本。
- **安装位置**：vcpkg 将库安装到其 own `installed/` 目录，不会污染系统路径（如 /usr/lib）。库文件位于 `$VCPKG_ROOT/installed/x64-linux/` 等，不会影响系统其他程序。

#### 可选：将 vcpkg 放在项目内 (不推荐)
如果坚持项目内管理：
```bash
# 在项目根目录
git clone https://github.com/Microsoft/vcpkg.git third_party/vcpkg
cd third_party/vcpkg
git checkout 2023.11.20
./bootstrap-vcpkg.sh
./vcpkg install brpc spdlog gtest --triplet x64-linux

# CMake 中设置
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_SOURCE_DIR}/third_party/vcpkg/scripts/buildsystems/vcpkg.cmake")
```
但这会使仓库臃肿，不推荐。最好使用系统安装。

#### 使用 vcpkg 管理的第三方库
- **设置 CMake Toolchain**：
  ```bash
  # 在项目根目录运行 CMake
  cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
  ```
- **CMake 中链接库**：
  ```cmake
  # CMakeLists.txt
  find_package(brpc CONFIG REQUIRED)
  find_package(spdlog CONFIG REQUIRED)
  find_package(GTest CONFIG REQUIRED)

  add_executable(my_app src/main.cpp)
  target_link_libraries(my_app brpc::brpc spdlog::spdlog GTest::gtest_main)
  ```
- **头文件包含**：
  ```cpp
  #include <brpc/server.h>
  #include <spdlog/spdlog.h>
  #include <gtest/gtest.h>
  ```
- **运行时路径**：vcpkg 库通常静态链接，无需额外设置。动态库时，确保 LD_LIBRARY_PATH 包含 vcpkg installed 目录。

#### 构建
```cmake
# 完整 CMakeLists.txt 示例
cmake_minimum_required(VERSION 3.10)
project(rpc_gateway)

set(CMAKE_CXX_STANDARD 11)

# 设置 vcpkg toolchain (如果未全局设置)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE STRING "")
endif()

find_package(brpc CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(GTest CONFIG REQUIRED)

add_executable(gateway src/main.cpp)
target_link_libraries(gateway brpc::brpc spdlog::spdlog)

# 测试
add_executable(gateway_test tests/test_main.cpp)
target_link_libraries(gateway_test GTest::gtest_main)
```
