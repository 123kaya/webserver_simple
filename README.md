# C++ WebServer

## 1. 这个项目是做什么的？

- 这是一个基于 Linux `epoll` 的 C++ WebServer。
- 项目采用**单 Reactor + 线程池**模型：
  - 主线程负责网络事件（接收连接、读写 socket）。
  - 工作线程负责业务逻辑（例如登录注册、文件上传下载等）。
- 项目已经具备可演示能力：HTTP/1.1、Keep-Alive、登录态、上传下载、监控指标、自动化测试。
- 当前还处于开发阶段，功能有待深度测试和完善

## 2. 你能学到什么？

- 如何用 `epoll` 搭建事件驱动服务器。
- 如何把“网络层”和“业务层”拆开，避免代码耦合。
- 如何用线程池提升吞吐并保证同连接响应顺序。
- 如何做基础工程化：配置、日志、指标、测试、压测脚本。

## 3. 先跑起来（最重要）

### 3.1 环境要求

- Linux（WSL 也可以）
- CMake >= 3.16
- C++17 编译器
- vcpkg（本项目依赖通过 `vcpkg.json` 管理）

### 3.2 配置 vcpkg

项目在 CMake 顶层会检查 `CMAKE_TOOLCHAIN_FILE` 或环境变量 `VCPKG_ROOT`。\
推荐设置 `VCPKG_ROOT`：

```bash
export VCPKG_ROOT=/path/to/vcpkg
```

### 3.3 编译

```bash
cd /home/djw/webserver
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
cmake --build build -j$(nproc)
```

### 3.4 启动服务

```bash
export WEBSERVER_DB_PASSWORD='你的密码'
./build/bin/webserver --config ./config/dev.json
```

看到这行说明启动成功：

```text
HTTP server listening on 0.0.0.0:8080
```

### 3.5 打开页面

- 浏览器访问：`http://127.0.0.1:8080/simple_index.html`
- 受保护页面（例如 `/welcome.html`）未登录会回到欢迎页。

![alt text](display/image.png)
![alt text](display/image1.png)
![alt text](display/image2.png)

### 3.6 运行测试

```bash
# 全部测试
ctest --test-dir build --output-on-failure
```

```Shell
# 查看测试文件
ctest --test-dir build -N 

# 执行单个测试
ctest --test-dir build -R "测试名字" --output-on-failure
```

<br />

### 3.7 运行压测矩阵

```bash
python3 ./scripts/benchmark_matrix.py --clients 10500 --seconds 5 --start-port 28080

# 单测
./TCP/test_pressure/webbench-1.5/webbench -c 10000 -t 10 http://127.0.0.1:8080
```

> 脚本会自动测试 Debug/Release 与 log/metrics 开关组合，并打印表格。

## 4. 常见问题（新手高频）

### 4.1 `vcpkg manifest mode requires CMAKE_TOOLCHAIN_FILE or VCPKG_ROOT`

- 原因：vcpkg 工具链没配置。
- 解决：设置 `VCPKG_ROOT` 或显式传 `-DCMAKE_TOOLCHAIN_FILE=...`。

### 4.2 `DB not configured`

- 原因：
  - `database.enabled=true` 但数据库不可用，或
  - 没提供密码环境变量。
- 解决：
  - 设置密码：`export WEBSERVER_DB_PASSWORD='你的密码'`
  - 或在配置里临时关闭 DB：`database.enabled=false`

### 4.3 benchmark 报 `server did not start normally`

- 常见原因：端口冲突、旧进程未退出、日志路径不可写。
- 建议：
  - 换端口段：`--start-port 28080`
  - 查看端口：`ss -ltnp | grep 28080`
  - 脚本现在会输出启动失败 stderr，可直接定位原因。

## 5. 配置文件怎么读？

项目主要配置在 `config/dev.json` 和 `config/bench.json`。

### 5.1 `server`

- `ip` / `port`：监听地址和端口。
- `doc_root`：静态资源根目录（默认 `./TCP/root`）。
- `listen_mode`：当前只支持 `LT`。
- `conn_mode`：当前只支持 `ET`。

> 注意：代码会校验这两个模式，配错会直接抛异常。

### 5.2 `log`

- `enabled`：日志开关。
- `level`：日志级别。
- `file_path`：日志基准文件名（实际写入会追加时间戳并轮转）。

### 5.3 `metrics`

- `enabled`：是否开启指标。
- `path`：指标路径，默认 `/metrics`。

### 5.4 `database`

- `enabled`：是否启用数据库能力。
- `host/port/username/database/protocol/pool_size`：连接参数。
- `password_env`：从哪个环境变量读取密码。

### 5.5 `worker_pool`

- `enabled`：是否启用线程池。
- `size`：线程数。
- `queue_limit`：队列上限，防止任务无限堆积。

## 6. 已实现接口（按“能直接试”来理解）

| 方法   | 路径                                  | 说明                    | 是否需要登录 |
| ---- | ----------------------------------- | --------------------- | ------ |
| POST | `/echo`                             | 回显请求体                 | 否      |
| GET  | `/metrics`（可配）                      | 导出 Prometheus 格式文本    | 否（开启时） |
| POST | `/2CGISQL.cgi`                      | 登录                    | 否      |
| POST | `/3CGISQL.cgi`                      | 注册                    | 否      |
| GET  | `/download?name=example_readme.txt` | 下载白名单文件               | 是      |
| POST | `/upload-text`                      | 上传文本（form-urlencoded） | 是      |
| GET  | `/uploads-list`                     | 查看上传文件列表              | 是      |

上传限制：

- 最大 1MB。
- 文件名长度和路径安全校验。
- 仅允许 `.txt` / `.md` 后缀。

## 7. 项目目录（初学者导览）

```text
webserver/
├── CMakeLists.txt
├── vcpkg.json
├── README.md
├── endTarget.md
├── product.md
├── task_future.md
├── config/
├── scripts/
├── src/
├── tests/
└── TCP/
```

### 7.1 根目录文件

- `CMakeLists.txt`：顶层构建入口，检查 vcpkg 工具链，加载 `src/` 与 `tests/`。
- `vcpkg.json`：第三方依赖列表。
- `endTarget.md`：项目终态目标与待补齐清单。
- `product.md`：面试问答文档。
- `task_future.md`：阶段任务计划。

### 7.2 `src/`（核心代码）

- `main.cpp`：程序入口（读配置、初始化日志/DB/线程池、启动服务器、优雅退出）。
- `echo_server_main.cpp`：简化版 echo 示例入口。

#### `src/common/`

- 并发基础组件：锁、条件变量、阻塞队列、线程池、时间轮、状态码。

#### `src/net/`

- 网络层封装：`Socket`、`Epoller`、`Channel`、`EventLoop`、`Acceptor`、`TcpConnection`、`Buffer`。
- 这里是 Reactor 主链路核心。

#### `src/http/`

- HTTP 解析与响应：`HttpRequest`、`HttpResponse`、`HttpContext`。
- `HttpRouter` 负责路由映射。
- `HttpServer` 负责业务编排（鉴权、上传下载、登录注册、线程池调度、顺序回写）。

#### `src/storage/`

- `DbPool`：数据库连接池（RAII Handle）。
- `MySqlxConnection`：MySQL X 协议连接实现。

#### `src/monitor/`

- `Logger`：日志系统（开关、异步、轮转）。
- `Metrics`：指标计数与导出文本。

#### `src/config/`

- 统一读取 JSON 配置并做字段合法性校验。

## 8. 测试现状

- `ctest -N` 可看到当前总计 26 个测试。
- 覆盖方向包括：
  - 并发基础组件。
  - 网络层组件。
  - HTTP 解析与路由。
  - 集成链路（登录注册、线程池顺序性、触发模式、metrics、net echo）。

## 9. 性能结果如何看？

- 当前项目提供 `scripts/benchmark_matrix.py` 做矩阵压测。
- 重点不是“单一 QPS 数字”，而是“在相同口径下比较构建模式和开关影响”。
- 你可以重点观察：
  - Debug vs Release
  - `log` 关
  - `metrics` 关
  - failed 请求数是否为 0

<br />

最后更新：2026-04-21

### 参照作品
---
[TinyWebServer](https://github.com/qinguoyi/TinyWebServer) - 功能更丰富，代码质量很高，适合进行学习。