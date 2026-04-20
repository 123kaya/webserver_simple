# C++ WebServer（Roadmap-Driven）

[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![Linux](https://img.shields.io/badge/Linux-pthread%20%2B%20epoll-orange.svg)](https://man7.org/linux/man-pages/man7/epoll.7.html)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

> 面向招聘展示与工程落地的 WebServer 项目。文档采用“当前状态（Current Status）+ 目标架构（Target Architecture）+ 可执行里程碑（Milestones with DoD）”组织，避免计划超前于代码。

---

## Project Positioning

这个项目用于同时覆盖校招与社招的核心评估点：

- **并发基础能力**：锁、条件变量、阻塞队列、线程池等底层抽象。
- **Linux 服务端能力**：后续实现 non-blocking I/O、`epoll`、连接生命周期管理。
- **工程质量能力**：测试驱动、边界处理、回归修复、文档与代码一致性。
- **迭代执行能力**：从最小可用内核到完整 HTTP 服务，按阶段验收推进。

---

## Current Status（严格对齐当前仓库）

当前已落地在 `src/common` 与 `tests/common`：

- `src/common/noncopyable.h`
- `src/common/mutex.h`
- `src/common/condition_variable.h`
- `src/common/blocking_queue.h`
- `src/common/thread_pool.h`
- `tests/common/Mutex_test.cpp`
- `tests/common/ConditionVariable_test.cpp`
- `tests/common/BlockingQueue_test.cpp`
- `tests/common/ThreadPool_test.cpp`

### 已实现能力

- RAII 同步组件：`Mutex`、`LockGuard`、`UniqueLock`
- 条件等待组件：`ConditionVariable`（含 `wait_for` / `wait_until`）
- 线程安全有界队列：`BlockingQueue`
- 固定线程池：`ThreadPool`（提交、等待、关闭）

---

## Tech Highlights（已验证）

- 修复了线程池计数与关闭竞态，避免 `wait()` 卡死和状态数据竞争。
- 增加非法参数防护：`ThreadPool(0)`、`BlockingQueue(0)` 明确拒绝。
- 梳理并发语义边界：阻塞与非阻塞接口职责清晰（`pop` vs `try_pop`）。
- 修复并发测试中的死锁场景，保证测试可稳定结束。

---

## Architecture: Now vs Target

### Now（当前）

```mermaid
flowchart LR
    tests[tests/common] --> common[src/common]
    common --> mutex[Mutex+UniqueLock]
    common --> cond[ConditionVariable]
    common --> queue[BlockingQueue]
    common --> pool[ThreadPool]
```

### Target（目标）

```mermaid
flowchart LR
    client[Client] --> net[Reactor+epoll]
    net --> http[HTTP parser/router]
    http --> biz[ThreadPool workers]
    biz --> storage[DB/Cache]
    biz --> resp[HTTP response]
    resp --> net
```

> 说明：`Target` 是规划，不代表已完成。

---

## Evidence Links（能力到代码的映射）

- 互斥与 RAII：`src/common/mutex.h`
- 条件等待：`src/common/condition_variable.h`
- 阻塞队列：`src/common/blocking_queue.h`
- 线程池实现：`src/common/thread_pool.h`
- 互斥测试：`tests/common/Mutex_test.cpp`
- 条件变量测试：`tests/common/ConditionVariable_test.cpp`
- 阻塞队列测试：`tests/common/BlockingQueue_test.cpp`
- 线程池测试：`tests/common/ThreadPool_test.cpp`

---

## Testing Strategy

### 当前可执行命令

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

### 覆盖重点

- `Mutex`：lock/unlock、try-lock、timed-lock、移动语义
- `ConditionVariable`：notify、timeout、多线程等待/唤醒
- `BlockingQueue`：容量边界、shutdown、并发生产消费
- `ThreadPool`：任务执行、异常隔离、关闭语义、参数校验

### 已知边界

- 当前为组件级测试，尚未引入网络层集成测试与端到端 HTTP 回归。

---

## Benchmark Plan（方法先行，结果后置）

当前仓库未进入完整 WebServer 压测阶段，因此先定义方法，不预设结果：

- **环境信息**：CPU/内存/内核版本/编译参数
- **压测工具**：`wrk`
- **请求模型**：短连接、Keep-Alive、不同并发等级
- **指标口径**：QPS、P95/P99 延迟、错误率、资源占用

当 `src/net` 与 `src/http` 完成后再填入“已测结果”。

---

## Milestones & DoD（可执行里程碑）

### M1 并发组件稳定化（已完成）
- 目标：`src/common` 可复用、语义清晰、测试稳定
- DoD：`ctest` 全通过；核心竞态/死锁已修复

### M2 网络内核（进行中）
- 范围：`src/net`（`socket`/`epoller`/`event_loop`/`tcp_connection`）
- DoD：可运行 Echo Server，支持并发连接与正确关闭

### M3 HTTP/1.1 最小可用（计划）
- 范围：请求解析、路由、响应、静态文件
- DoD：浏览器可访问静态资源；基础协议测试通过

### M4 工程化与可观测性（计划）
- 范围：日志、配置、监控、压测报告
- DoD：有固定压测脚本与基线报告，有已知限制说明

---

## Roadmap（下一步可直接开始）

1. 创建 `src/net` 基础目录与最小接口（不追求一次到位）。
2. 先实现 LT 模式事件循环，再演进到 ET。
3. 建立 Echo 集成测试，形成第一版端到端回归。
4. 在 M2 完成后补充第一版性能基线文档。

---

## Known Limitations（当前明确未完成）

- 尚未实现 `src/net` / `src/http` / `src/monitor` 实际代码。
- 尚无真实 HTTP 服务指标，不展示“已验证高并发性能”结论。
- 尚未接入 CI 持续集成流水线。

---

## Interview Notes（基于当前实现可解释）

- 为什么先做 `src/common`：并发基础正确性是网络层稳定性的前置条件。
- 为什么保留 `try_pop`：提供 non-blocking 语义，避免把调用方策略绑定到队列内部。
- 为什么要写 DoD：防止“做了很多但无法证明完成”。

---

## License

MIT License

---

**Doc Version**: v4.0  
**Last Updated**: 2026-04-20
