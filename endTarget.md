# WebServer 项目最终目标文档（End Target）

## 1. 项目愿景与定位

### 1.1 核心目标
基于现有的 TCP 目录（初级实现），在**保留核心功能**（单Reactor、epoll ET/LT触发、HTTP/1.1解析、线程池等）的基础上，进行**架构重构与工程化升级**，打造一个：
- **高可读性**：模块职责清晰，代码结构符合现代C++最佳实践
- **高可维护性**：低耦合、高内聚，易于扩展和测试
- **生产级质量**：完善的错误处理、日志、监控和配置管理

### 1.2 技术边界
- **核心自研**：网络层（Reactor+epoll）、HTTP协议解析、线程池、定时器
- **合理引入**：测试框架（GoogleTest）、日志库（spdlog）、JSON解析（nlohmann/json）、指标库（prometheus-cpp）
- **不重复造轮子**：避免重新实现成熟的基础设施组件

---

## 2. 现状分析（TCP目录）

### 2.1 现有优势
- ✅ 完整的单Reactor事件循环模型
- ✅ 支持epoll LT/ET双模式切换
- ✅ HTTP/1.1基础解析（GET/POST、Keep-Alive）
- ✅ 半同步/半反应堆线程池
- ✅ 基于升序链表的定时器
- ✅ 数据库连接池（MySQL）
- ✅ 同步/异步日志系统
- ✅ 压力测试工具集成（webbench）

### 2.2 存在问题
- ❌ **代码耦合严重**：`http_conn`类同时负责协议解析、业务逻辑、数据库操作
- ❌ **全局状态过多**：大量静态变量和全局函数（如`addfd`、`modfd`）
- ❌ **资源管理不规范**：手动内存管理（`new`/`delete`），缺少RAII封装
- ❌ **错误处理薄弱**：大量使用`assert`，缺乏优雅的错误恢复机制
- ❌ **测试覆盖不足**：无单元测试，难以保证重构安全性
- ❌ **配置硬编码**：端口、线程数等参数通过命令行传递，缺少配置文件支持
- ❌ **模块边界模糊**：网络、协议、业务逻辑混在一起

---

## 3. 重构目标架构

### 3.1 设计原则
1. **单一职责**：每个类/模块只负责一个明确的功能
2. **依赖倒置**：高层模块不依赖低层模块，都依赖抽象接口
3. **开闭原则**：对扩展开放，对修改关闭
4. **RAII资源管理**：所有资源通过对象生命周期自动管理
5. **测试驱动**：每个模块都有对应的单元测试

### 3.2 模块划分

```mermaid
graph TB
    subgraph "应用层"
        App[ServerApp<br/>服务生命周期管理]
        Router[HTTP Router<br/>路由分发]
    end
    
    subgraph "协议层"
        HttpRequest[HttpRequest<br/>请求解析]
        HttpResponse[HttpResponse<br/>响应构建]
        HttpContext[HttpContext<br/>连接状态管理]
    end
    
    subgraph "网络层"
        EventLoop[EventLoop<br/>事件循环]
        Acceptor[Acceptor<br/>连接接收]
        TcpConnection[TcpConnection<br/>连接管理]
        Channel[Channel<br/>事件封装]
        Epoller[Epoller<br/>epoll封装]
        Buffer[Buffer<br/>读写缓冲区]
    end
    
    subgraph "并发层"
        ThreadPool[ThreadPool<br/>线程池]
        BlockingQueue[BlockingQueue<br/>阻塞队列]
        TimerWheel[TimerWheel<br/>时间轮定时器]
    end
    
    subgraph "基础设施"
        Config[Config<br/>配置管理]
        Logger[Logger<br/>日志系统]
        Metrics[Metrics<br/>指标采集]
        DbPool[DbPool<br/>数据库连接池]
    end
    
    Client((Client)) --> Acceptor
    Acceptor --> EventLoop
    EventLoop --> TcpConnection
    TcpConnection --> HttpRequest
    HttpRequest --> Router
    Router --> ThreadPool
    ThreadPool --> DbPool
    ThreadPool --> HttpResponse
    HttpResponse --> TcpConnection
    TcpConnection --> EventLoop
    EventLoop --> Client
    
    Config --> App
    Logger --> App
    Logger --> EventLoop
    Metrics --> App
    TimerWheel --> EventLoop
```

### 3.3 核心改进点

#### 3.3.1 网络层重构
**现状问题**：
- `addfd`、`modfd`、`removefd`是全局函数，缺乏封装
- `epoll_event`数组硬编码大小
- Socket操作分散在各处

**改进方案**：
```cpp
// 新增类
class Epoller {
    int epollfd_;
    std::vector<epoll_event> events_;
public:
    bool addFd(int fd, uint32_t events);
    bool modFd(int fd, uint32_t events);
    bool delFd(int fd);
    int wait(int timeout_ms);
    const epoll_event* getEvents() const;
};

class Channel {
    int fd_;
    uint32_t events_;      // 关注的事件
    uint32_t revents_;     // 实际发生的事件
    std::function<void()> readCallback_;
    std::function<void()> writeCallback_;
    std::function<void()> errorCallback_;
public:
    void handleEvent();    // 统一事件分发
    void setReadCallback(std::function<void()> cb);
    // ...
};

class TcpConnection : public std::enable_shared_from_this<TcpConnection> {
    EventLoop* loop_;
    std::string name_;
    State state_;
    Buffer inputBuffer_;
    Buffer outputBuffer_;
    std::shared_ptr<Channel> channel_;
    ConnectionCallback connectionCallback_;
    MessageCallback messageCallback_;
    CloseCallback closeCallback_;
public:
    void send(const std::string& data);
    void shutdown();       // 优雅关闭
    void forceClose();
};
```

#### 3.3.2 HTTP层重构
**现状问题**：
- `http_conn`类超过700行，职责混乱
- 数据库查询直接在HTTP解析中进行
- 硬编码HTML路径和业务逻辑

**改进方案**：
```cpp
// 分离关注点
class HttpRequest {
    Method method_;
    std::string path_;
    std::string version_;
    std::unordered_map<std::string, std::string> headers_;
    std::string body_;
public:
    bool parse(Buffer* buffer);  // 从缓冲区解析
    Method method() const;
    const std::string& path() const;
};

class HttpResponse {
    HttpStatusCode statusCode_;
    std::unordered_map<std::string, std::string> headers_;
    std::string body_;
public:
    void setStatusCode(HttpStatusCode code);
    void setBody(const std::string& body);
    std::string toString() const;  // 序列化为字符串
};

class HttpContext {
    HttpRequest request_;
    HttpResponse response_;
    ParseState state_;
public:
    bool parseRequest(Buffer* buffer, Timestamp receiveTime);
    bool isRequestComplete() const;
    HttpRequest& request();
    HttpResponse& response();
};

// 路由与业务逻辑分离
class Router {
    std::unordered_map<std::string, RequestHandler> routes_;
public:
    void addRoute(const std::string& path, RequestHandler handler);
    RequestHandler findHandler(const std::string& path) const;
};

// 业务逻辑独立
class UserController {
    DbPool* dbPool_;
public:
    HttpResponse login(const HttpRequest& req);
    HttpResponse register_(const HttpRequest& req);
};
```

#### 3.3.3 定时器升级
**现状问题**：
- 基于升序链表，插入/删除复杂度O(n)
- 信号处理与定时器耦合

**改进方案**：
```cpp
// 使用时间轮算法，O(1)复杂度
class TimerWheel {
    struct Slot {
        std::list<std::shared_ptr<Timer>> timers;
    };
    std::vector<Slot> wheel_;
    int currentIndex_;
    int tickInterval_;  // 每格时间间隔（秒）
    
public:
    void addTimer(std::shared_ptr<Timer> timer);
    void removeTimer(std::shared_ptr<Timer> timer);
    void onTick();  // 每次tick调用，处理到期定时器
};

class Timer : public std::enable_shared_from_this<Timer> {
    Timestamp expiration_;
    std::function<void()> callback_;
    bool repeat_;
    int interval_;
public:
    void run() const;
    bool isExpired() const;
    void restart();
};
```

#### 3.3.4 配置系统
**现状问题**：
- 命令行参数解析简陋
- 无配置文件支持

**改进方案**：
```cpp
// config/server.json
{
    "server": {
        "port": 9006,
        "thread_pool_size": 8,
        "max_connections": 65536,
        "epoll_mode": "ET",  // 或 "LT"
        "linger_timeout": 0
    },
    "database": {
        "host": "localhost",
        "port": 3306,
        "username": "root",
        "password": "root",
        "database": "dtcp",
        "pool_size": 8
    },
    "log": {
        "level": "info",
        "file_path": "./logs",
        "async_write": true,
        "max_file_size_mb": 100,
        "max_files": 10
    }
}

class Config {
    nlohmann::json config_;
public:
    static Config& getInstance();
    void loadFromFile(const std::string& path);
    void loadFromEnv();
    
    int getServerPort() const;
    int getThreadPoolSize() const;
    std::string getDbHost() const;
    // ...
};
```

---

## 4. 详细文件结构

```
webserver/
├── CMakeLists.txt
├── README.md
├── endTarget.md              # 本文档
├── docs/
│   ├── architecture.md       # 架构设计文档
│   ├── api-reference.md      # API参考手册
│   └── benchmark.md          # 性能测试报告
├── config/
│   ├── dev.json              # 开发环境配置
│   ├── test.json             # 测试环境配置
│   └── prod.json             # 生产环境配置
├── src/
│   ├── main.cpp              # 程序入口
│   │
│   ├── common/               # 通用基础组件（已完成M1）
│   │   ├── noncopyable.h
│   │   ├── mutex.h
│   │   ├── condition_variable.h
│   │   ├── blocking_queue.h
│   │   ├── thread_pool.h
│   │   ├── timer_wheel.h     # 待实现
│   │   └── status.h          # 统一错误码
│   │
│   ├── net/                  # 网络层（重构重点）
│   │   ├── socket.h/.cpp     # Socket封装
│   │   ├── epoller.h/.cpp    # Epoll封装
│   │   ├── channel.h/.cpp    # 事件通道
│   │   ├── event_loop.h/.cpp # 事件循环
│   │   ├── acceptor.h/.cpp   # 连接接收器
│   │   ├── tcp_connection.h/.cpp # TCP连接
│   │   └── buffer.h/.cpp     # 读写缓冲区
│   │
│   ├── http/                 # HTTP协议层（重构重点）
│   │   ├── http_request.h/.cpp   # 请求解析
│   │   ├── http_response.h/.cpp  # 响应构建
│   │   ├── http_context.h/.cpp   # 连接上下文
│   │   ├── http_router.h/.cpp    # 路由匹配
│   │   └── http_server.h/.cpp    # HTTP服务器
│   │
│   ├── server/               # 应用层
│   │   ├── server_app.h/.cpp     # 服务生命周期
│   │   ├── request_handler.h/.cpp # 请求处理器接口
│   │   └── controllers/          # 业务控制器
│   │       ├── user_controller.h/.cpp
│   │       └── static_file_controller.h/.cpp
│   │
│   ├── storage/              # 数据存储
│   │   ├── db_pool.h/.cpp    # 数据库连接池
│   │   └── query_builder.h   # SQL构建器（可选）
│   │
│   ├── monitor/              # 监控与日志
│   │   ├── logger.h/.cpp     # 日志系统（封装spdlog）
│   │   ├── metrics.h/.cpp    # 指标采集
│   │   └── metrics_exporter.h/.cpp # Prometheus导出
│   │
│   └── config/               # 配置管理
│       ├── config.h/.cpp     # 配置加载器
│       └── config_schema.h   # 配置结构定义
│
├── tests/                    # 测试代码
│   ├── unit/                 # 单元测试
│   │   ├── net/
│   │   │   ├── epoller_test.cpp
│   │   │   ├── channel_test.cpp
│   │   │   └── buffer_test.cpp
│   │   ├── http/
│   │   │   ├── http_request_test.cpp
│   │   │   └── http_response_test.cpp
│   │   └── common/           # 已有
│   │
│   └── integration/          # 集成测试
│       └── http_server_test.cpp
│
├── benchmarks/               # 性能测试
│   ├── wrk/
│   │   ├── short_connection.lua
│   │   └── keepalive.lua
│   └── reports/
│       └── baseline.md
│
└── scripts/                  # 辅助脚本
    ├── build.sh
    ├── run.sh
    └── benchmark.sh
```

---

## 5. 迁移策略（从TCP到新版）

### 5.1 阶段性重构计划

#### Phase 1: 基础设施准备（1-2周）
**目标**：搭建新架构骨架，确保编译通过

**任务**：
1. 创建`src/net/`、`src/http/`等新目录结构
2. 实现`Epoller`、`Channel`、`Buffer`基础类
3. 实现最小`EventLoop`（仅支持echo）
4. 编写单元测试（覆盖率>80%）

**验收标准**：
- ✅ Echo Server可运行
- ✅ 所有单元测试通过
- ✅ 支持1000并发连接压测无崩溃

#### Phase 2: 网络层完整实现（2-3周）
**目标**：完成网络层重构，替代TCP目录中的网络代码

**任务**：
1. 实现`TcpConnection`完整生命周期管理
2. 实现`Acceptor`接受新连接
3. 实现读写缓冲区管理
4. 集成定时器（时间轮）
5. 实现优雅关闭机制

**验收标准**：
- ✅ 完整TCP连接管理（建立、读写、关闭）
- ✅ 支持ET和LT模式切换
- ✅ 定时器正确清理非活跃连接
- ✅ 内存泄漏检测通过（valgrind）

#### Phase 3: HTTP层重构（2-3周）
**目标**：解耦HTTP协议解析与业务逻辑

**任务**：
1. 实现`HttpRequest`、`HttpResponse`、`HttpContext`
2. 实现`Router`路由匹配
3. 迁移HTTP解析逻辑（从`http_conn.cpp`）
4. 实现静态文件服务
5. 分离业务控制器（UserController等）

**验收标准**：
- ✅ 支持GET/POST请求
- ✅ 支持Keep-Alive
- ✅ 静态文件访问正常
- ✅ 浏览器可访问

#### Phase 4: 工程化增强（1-2周）
**目标**：提升生产级能力

**任务**：
1. 实现配置系统（JSON加载）
2. 集成spdlog日志系统
3. 实现Prometheus指标导出
4. 完善数据库连接池
5. 添加限流器（可选）

**验收标准**：
- ✅ 配置文件可动态加载
- ✅ 分级日志输出正常
- ✅ `/metrics`端点可访问
- ✅ 数据库连接池工作正常

#### Phase 5: 性能优化与文档（1周）
**目标**：达到生产级性能，完善文档

**任务**：
1. 性能 profiling 与优化
2. 编写压测报告
3. 完善API文档
4. 编写部署指南

**验收标准**：
- ✅ QPS达到预期指标（对比TCP目录基线）
- ✅ P99延迟<10ms（本地测试）
- ✅ 完整的README和架构文档

### 5.2 兼容性保证

**并行运行策略**：
```bash
# 旧版（TCP目录）
cd TCP && make && ./server -p 9006

# 新版（src目录）
cd build && cmake .. && ./bin/webserver --config ../config/dev.json
```

**功能对照表**：
| 功能 | TCP目录 | 新版 | 状态 |
|------|---------|------|------|
| epoll LT/ET | ✅ | ✅ | 保持兼容 |
| HTTP/1.1 | ✅ | ✅ | 保持兼容 |
| Keep-Alive | ✅ | ✅ | 保持兼容 |
| 线程池 | ✅ | ✅ | 重构优化 |
| 定时器 | ✅ | ✅ | 升级为时间轮 |
| 数据库连接池 | ✅ | ✅ | 保持兼容 |
| 日志系统 | ✅ | ✅ | 替换为spdlog |
| 配置文件 | ❌ | ✅ | 新增 |
| 单元测试 | ❌ | ✅ | 新增 |
| 指标监控 | ❌ | ✅ | 新增 |

---

## 6. 里程碑与DoD

### M1: 并发基础稳定化 ✅ 已完成
**范围**：`src/common/`
**DoD**：
- [x] 所有单元测试通过
- [x] 关键竞态条件已修复
- [x] 代码审查通过

### M2: 网络内核重构 🔄 进行中
**范围**：`src/net/`
**DoD**：
- [ ] Echo Server可运行
- [ ] 支持1000并发连接压测
- [ ] valgrind无内存泄漏
- [ ] 单元测试覆盖率>80%

### M3: HTTP协议层重构 ⏳ 规划中
**范围**：`src/http/`
**DoD**：
- [ ] 支持GET/POST/静态文件
- [ ] 支持Keep-Alive
- [ ] 浏览器可访问
- [ ] 集成测试通过

### M4: 工程化完善 ⏳ 规划中
**范围**：配置、日志、监控、数据库
**DoD**：
- [ ] JSON配置加载
- [ ] spdlog日志集成
- [ ] Prometheus指标导出
- [ ] 数据库连接池工作

### M5: 性能优化与发布 ⏳ 规划中
**范围**：性能测试、文档
**DoD**：
- [ ] 压测报告完成
- [ ] QPS不低于TCP目录基线
- [ ] 完整文档交付

---

## 7. 技术决策记录

### 7.1 为什么选择时间轮而非升序链表？
**背景**：TCP目录使用升序链表实现定时器，插入/删除复杂度O(n)

**决策**：采用时间轮算法
- **理由**：
  - 添加/删除定时器O(1)复杂度
  - 适合大量短连接场景
  - 工业界广泛使用（Netty、Kafka等）
- **代价**：
  - 实现复杂度略高
  - 内存占用稍大（固定大小的wheel数组）

### 7.2 为什么引入spdlog而非自研日志？
**背景**：TCP目录有自研同步/异步日志系统

**决策**：引入spdlog
- **理由**：
  - 性能优异（异步模式下可达百万级QPS）
  - 功能完善（滚动、格式化、多后端）
  - 减少维护成本
- **原则**：基础设施组件优先使用成熟库

### 7.3 为什么保留epoll ET模式？
**背景**：ET模式编程复杂度高，但性能更好

**决策**：同时支持ET和LT，默认ET
- **理由**：
  - ET模式减少epoll_wait调用次数
  - 配合边缘触发语义，避免重复通知
  - 作为技术亮点展示
- **注意**：必须一次性读完数据，正确处理EAGAIN

---

## 8. 风险评估与应对

### 8.1 技术风险
| 风险 | 概率 | 影响 | 应对措施 |
|------|------|------|----------|
| epoll ET模式bug | 中 | 高 | 充分单元测试，对比LT模式行为 |
| 内存泄漏 | 中 | 高 | 定期valgrind检查，使用智能指针 |
| 性能回退 | 低 | 中 | 持续压测，建立基线对比 |
| 第三方库兼容 | 低 | 低 | vcpkg统一管理，锁定版本 |

### 8.2 进度风险
| 风险 | 应对措施 |
|------|----------|
| 重构工作量超预期 | 分阶段交付，每阶段都可独立运行 |
| 测试用例编写耗时 | 优先核心路径测试，逐步覆盖边界 |
| 性能优化困难 | 早期profiling，针对性优化 |

---

## 9. 成功标准

### 9.1 功能性标准
- ✅ 完整替代TCP目录功能
- ✅ 支持HTTP/1.1 GET/POST/Keep-Alive
- ✅ 支持静态文件服务
- ✅ 数据库登录/注册功能正常

### 9.2 质量性标准
- ✅ 单元测试覆盖率>80%
- ✅ 无内存泄漏（valgrind验证）
- ✅ 无死锁/竞态条件（ThreadSanitizer验证）
- ✅ 代码审查通过率100%

### 9.3 性能性标准
- ✅ QPS不低于TCP目录基线（webbench压测）
- ✅ P99延迟<10ms（本地1000并发）
- ✅ CPU利用率<80%（正常负载下）
- ✅ 内存占用稳定（无持续增长）

### 9.4 工程性标准
- ✅ CMake构建系统完善
- ✅ 配置文件支持多环境
- ✅ 日志分级输出
- ✅ 指标可监控（Prometheus）
- ✅ 完整文档（README、架构、API）

---

## 10. 附录

### 10.1 参考资料
- 《Linux多线程服务端编程》- 陈硕
- Muduo网络库源码
- Nginx架构设计
- Netty时间轮实现

### 10.2 工具链
- 构建：CMake 3.16+
- 包管理：vcpkg
- 测试：GoogleTest
- 压测：wrk / webbench
- 性能分析：perf / valgrind
- 代码格式：clang-format

### 10.3 术语表
- **Reactor**：事件驱动架构模式
- **ET/LT**：Edge-Triggered / Level-Triggered
- **RAII**：Resource Acquisition Is Initialization
- **DoD**：Definition of Done

---

**文档版本**：v2.0  
**最后更新**：2026-04-21  
**维护者**：WebServer项目组