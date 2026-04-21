# C++ WebServer（重构升级版）

[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![Linux](https://img.shields.io/badge/Linux-pthread%20%2B%20epoll-orange.svg)](https://man7.org/linux/man-pages/man7/epoll.7.html)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

> **项目定位**：基于现有TCP目录（初级实现）进行架构重构与工程化升级，在保留核心功能（单Reactor、epoll ET触发等）的同时，提升代码可读性、可维护性和生产级质量。

---

## 📋 项目概述

### 为什么需要重构？

本项目基于一个功能完整但架构欠佳的WebServer实现（位于`TCP/`目录），该实现具备：
- ✅ 单Reactor事件循环
- ✅ epoll LT/ET双模式支持
- ✅ HTTP/1.1基础解析
- ✅ 线程池与定时器
- ✅ 数据库连接池

但存在以下问题：
- ❌ 代码耦合严重（`http_conn`类700+行，混合协议解析、业务逻辑、数据库操作）
- ❌ 全局状态过多（大量静态变量和全局函数）
- ❌ 资源管理不规范（手动`new`/`delete`）
- ❌ 测试覆盖不足（无单元测试）
- ❌ 配置硬编码（缺少配置文件支持）

**本项目的目标**：通过系统性重构，打造一个**高可读、高可维护、生产级**的WebServer。

---

## 🎯 核心目标

### 功能性目标
- ✅ 完整保留TCP目录的核心功能
- ✅ 支持HTTP/1.1 GET/POST/Keep-Alive
- ✅ 支持静态文件服务
- ✅ 支持epoll ET/LT模式切换

### 质量性目标
- ✅ 模块职责清晰（网络、协议、业务分离）
- ✅ RAII资源管理（智能指针、自动释放）
- ✅ 单元测试覆盖率>80%
- ✅ 无内存泄漏（valgrind验证）

### 工程性目标
- ✅ JSON配置文件支持
- ✅ 结构化日志（spdlog）
- ✅ Prometheus指标监控
- ✅ CMake构建系统

---

## 🏗️ 架构设计

### 重构前后对比

#### 重构前（TCP目录）
```mermaid
graph LR
    A[main.cpp] --> B[WebServer]
    B --> C[http_conn<br/>700+行巨型类]
    C --> D[MySQL查询]
    C --> E[HTML渲染]
    C --> F[业务逻辑]
    style C fill:#ff6b6b
```

**问题**：所有职责混在一起，难以维护和测试

#### 重构后（目标架构）
```mermaid
graph TB
    subgraph "网络层"
        EL[EventLoop] --> TC[TcpConnection]
        TC --> BUF[Buffer]
        EL --> CH[Channel]
        EL --> EP[Epoller]
    end
    
    subgraph "协议层"
        HR[HttpRequest] --> HC[HttpContext]
        HRS[HttpResponse] --> HC
        HC --> RT[Router]
    end
    
    subgraph "业务层"
        TP[ThreadPool] --> UC[UserController]
        TP --> SFC[StaticFileController]
    end
    
    EL --> HC
    RT --> TP
    UC --> DB[(Database)]
    
    style EL fill:#4ecdc4
    style HC fill:#4ecdc4
    style TP fill:#4ecdc4
```

**优势**：职责清晰，易于扩展和测试

---

## 📁 项目结构

```
webserver/
├── TCP/                    # 原始实现（参考）
│   ├── http/              # HTTP解析（待重构）
│   ├── threadpool/        # 线程池（待重构）
│   ├── timer/             # 定时器（待重构）
│   └── ...
│
├── src/                    # 新实现（重构目标）
│   ├── common/            # ✅ 通用组件（M1已完成）
│   │   ├── mutex.h
│   │   ├── blocking_queue.h
│   │   └── thread_pool.h
│   │
│   ├── net/               # 🔄 网络层（M2进行中）
│   │   ├── epoller.h      # epoll封装
│   │   ├── channel.h      # 事件通道
│   │   ├── event_loop.h   # 事件循环
│   │   └── tcp_connection.h
│   │
│   ├── http/              # ⏳ HTTP层（M3规划中）
│   │   ├── http_request.h
│   │   ├── http_response.h
│   │   └── http_router.h
│   │
│   ├── server/            # ⏳ 应用层
│   ├── storage/           # ⏳ 数据存储
│   ├── monitor/           # ⏳ 监控日志
│   └── config/            # ⏳ 配置管理
│
├── tests/                  # 测试代码
│   ├── unit/              # 单元测试
│   └── integration/       # 集成测试
│
├── config/                 # 配置文件
│   ├── dev.json
│   └── prod.json
│
└── benchmarks/             # 性能测试
    └── wrk/
```

---

## 🚀 快速开始

### 当前状态

#### ✅ 已完成（M1）
- 并发基础组件（`src/common/`）
  - `Mutex` / `LockGuard` / `UniqueLock`
  - `ConditionVariable`
  - `BlockingQueue`
  - `ThreadPool`

#### 🔄 进行中（M2）
- 网络层重构（`src/net/`）
  - `Epoller` 封装
  - `Channel` 事件分发
  - `EventLoop` 事件循环

#### ⏳ 规划中
- M3: HTTP协议层
- M4: 工程化增强
- M5: 性能优化

### 构建与测试

```bash
# 构建
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j$(nproc)

# 运行测试
ctest --test-dir build --output-on-failure

# 运行Echo Server（M2完成后）
./build/bin/echo_server
```

### 与TCP目录对比

```bash
# 旧版（TCP目录）
cd TCP && make && ./server -p 9006

# 新版（开发中）
cd build && ./bin/webserver --config ../config/dev.json
```

---

## 📊 里程碑

| 阶段 | 范围 | 状态 | DoD |
|------|------|------|-----|
| **M1** | 并发基础组件 | ✅ 完成 | 单元测试通过，竞态修复 |
| **M2** | 网络层重构 | 🔄 进行中 | Echo Server可运行，1000并发压测 |
| **M3** | HTTP协议层 | ⏳ 规划中 | 支持GET/POST/静态文件 |
| **M4** | 工程化增强 | ⏳ 规划中 | 配置/日志/监控完善 |
| **M5** | 性能优化 | ⏳ 规划中 | QPS不低于TCP基线 |

详细DoD参见 [endTarget.md](endTarget.md)

---

## 🔍 技术亮点

### 1. Reactor模式 + epoll ET
```cpp
// 边缘触发模式，减少系统调用
event.events = EPOLLIN | EPOLLET | EPOLLRDHUP;
epoll_ctl(epollfd, EPOLL_CTL_ADD, fd, &event);

// 必须一次性读完数据
while (true) {
    ssize_t n = read(fd, buffer, sizeof(buffer));
    if (n == -1 && errno == EAGAIN) break;
    if (n <= 0) return false;
}
```

### 2. 时间轮定时器（O(1)复杂度）
```cpp
// 相比TCP目录的升序链表O(n)，性能显著提升
class TimerWheel {
    std::vector<std::list<TimerPtr>> wheel_;
    void onTick();  // 每次tick处理到期定时器
};
```

### 3. RAII资源管理
```cpp
// 自动管理连接生命周期
auto conn = std::make_shared<TcpConnection>(loop, fd);
conn->onClose([]() { /* 自动清理 */ });
```

### 4. 配置驱动
```json
{
  "server": {
    "port": 9006,
    "epoll_mode": "ET",
    "thread_pool_size": 8
  }
}
```

---

## 📈 性能目标

| 指标 | TCP目录基线 | 新版目标 | 测量工具 |
|------|-------------|----------|----------|
| QPS | ~50,000 | ≥50,000 | webbench |
| P99延迟 | <20ms | <10ms | wrk |
| 并发连接 | 10,000+ | 10,000+ | 自定义测试 |
| 内存占用 | 稳定 | 稳定（无泄漏） | valgrind |

*注：具体数值待M3完成后实测填充*

---

## 🛠️ 技术栈

- **语言**：C++17
- **构建**：CMake 3.16+
- **包管理**：vcpkg
- **测试**：GoogleTest
- **日志**：spdlog（计划引入）
- **配置**：nlohmann-json（计划引入）
- **监控**：prometheus-cpp（计划引入）
- **平台**：Linux（epoll）

---

## 📚 文档

- **[endTarget.md](endTarget.md)** - 详细的目标架构与重构计划
- **docs/architecture.md** - 架构设计文档（待编写）
- **docs/api-reference.md** - API参考手册（待编写）
- **docs/benchmark.md** - 性能测试报告（待编写）

---

## 🤝 贡献指南

### 开发流程
1. 从`dev`分支创建功能分支
2. 实现功能并编写单元测试
3. 确保所有测试通过
4. 提交PR并等待代码审查

### 代码规范
- 遵循Google C++ Style Guide
- 使用`clang-format`格式化代码
- 每个公共API必须有注释
- 新功能必须包含测试

---

## 📝 许可证

MIT License

---

## 🙏 致谢

- 原始实现：[TinyWebServer](https://github.com/qinguoyi/TinyWebServer)
- 参考设计：Muduo网络库
- 灵感来源：Nginx、Netty

---

**最后更新**：2026-04-21  
**项目状态**：M2阶段进行中