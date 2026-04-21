#ifndef WEBSERVER_STATUS_H
#define WEBSERVER_STATUS_H

#include <string>
#include <utility>

namespace webserver::common {

enum class StatusCode {
    // 成功状态
    OK = 0,

    // 通用错误
    UNKNOWN_ERROR = 1,
    INVALID_ARGUMENT = 2,
    PERMISSION_DENIED = 3,
    RESOURCE_EXHAUSTED = 4,
    UNAVAILABLE = 5,
    UNIMPLEMENTED = 6,
    INTERNAL_ERROR = 7,
    TIMEOUT = 8,
    CANCELLED = 9,

    // 网络相关错误
    NETWORK_ERROR = 100,
    CONNECTION_REFUSED = 101,
    CONNECTION_CLOSED = 102,
    SOCKET_ERROR = 103,
    BIND_ERROR = 104,
    LISTEN_ERROR = 105,
    ACCEPT_ERROR = 106,
    READ_ERROR = 107,
    WRITE_ERROR = 108,

    // HTTP 相关错误
    HTTP_PARSE_ERROR = 200,
    HTTP_INVALID_REQUEST = 201,
    HTTP_UNSUPPORTED_METHOD = 202,
    HTTP_RESOURCE_NOT_FOUND = 203,
    HTTP_VERSION_NOT_SUPPORTED = 204,
    HTTP_REQUEST_TIMEOUT = 205,
    HTTP_TOO_LARGE = 206,
    HTTP_SERVER_ERROR = 207,
    HTTP_FORBIDDEN = 208,
    
    // 数据库相关错误
    DATABASE_ERROR = 300,
    DATABASE_CONNECTION_FAILED = 301,
    DATABASE_QUERY_FAILED = 302,
    DATABASE_ACCESS_DENIED = 303,
    
    // 资源相关错误
    FILE_NOT_FOUND = 400,
    ACCESS_DENIED = 401,
    INSUFFICIENT_MEMORY = 402,
    OUT_OF_DISK_SPACE = 403,
    
    // 定时器相关错误
    TIMER_ADD_ERROR = 500,
    TIMER_CANCEL_ERROR = 501,
    
    // 连接和会话相关错误
    SESSION_EXPIRED = 600,
    TOO_MANY_CONNECTIONS = 601,
    
    // 认证授权相关错误
    AUTHENTICATION_FAILED = 700,
    AUTHORIZATION_FAILED = 701,
    
    // 任务相关错误
    TASK_QUEUE_FULL = 800,
    TASK_EXECUTION_FAILED = 801,
};

class Status {
public:
    // 默认构造函数 - OK 状态
    Status() noexcept : code_(StatusCode::OK), msg_("") {}

    // 构造函数 - 从状态码和消息创建
    Status(StatusCode code, std::string msg) : code_(code), msg_(std::move(msg)) {}
    
    // 拷贝构造函数
    Status(const Status& other) : code_(other.code_), msg_(other.msg_) {}
    
    // 移动构造函数
    Status(Status&& other) noexcept : code_(other.code_), msg_(std::move(other.msg_)) {}
    
    // 赋值操作符
    Status& operator=(const Status& other) {
        if (this != &other) {
            code_ = other.code_;
            msg_ = other.msg_;
        }
        return *this;
    }
    
    // 移动赋值操作符
    Status& operator=(Status&& other) noexcept {
        if (this != &other) {
            code_ = other.code_;
            msg_ = std::move(other.msg_);
        }
        return *this;
    }

    // 创建成功状态
    static Status OK() { return Status(); }

    // 通用错误工厂函数
    static Status UnknownError(const std::string& msg) {
        return Status(StatusCode::UNKNOWN_ERROR, msg);
    }

    static Status InvalidArgument(const std::string& msg) {
        return Status(StatusCode::INVALID_ARGUMENT, msg);
    }

    static Status PermissionDenied(const std::string& msg) {
        return Status(StatusCode::PERMISSION_DENIED, msg);
    }

    static Status ResourceExhausted(const std::string& msg) {
        return Status(StatusCode::RESOURCE_EXHAUSTED, msg);
    }

    static Status Unavailable(const std::string& msg) {
        return Status(StatusCode::UNAVAILABLE, msg);
    }

    static Status Unimplemented(const std::string& msg) {
        return Status(StatusCode::UNIMPLEMENTED, msg);
    }

    static Status InternalError(const std::string& msg) {
        return Status(StatusCode::INTERNAL_ERROR, msg);
    }

    static Status Timeout(const std::string& msg) {
        return Status(StatusCode::TIMEOUT, msg);
    }

    static Status Cancelled(const std::string& msg) {
        return Status(StatusCode::CANCELLED, msg);
    }

    // 网络相关错误工厂函数
    static Status NetworkError(const std::string& msg) {
        return Status(StatusCode::NETWORK_ERROR, msg);
    }

    static Status ConnectionRefused(const std::string& msg) {
        return Status(StatusCode::CONNECTION_REFUSED, msg);
    }

    static Status ConnectionClosed(const std::string& msg) {
        return Status(StatusCode::CONNECTION_CLOSED, msg);
    }

    static Status SocketError(const std::string& msg) {
        return Status(StatusCode::SOCKET_ERROR, msg);
    }

    static Status BindError(const std::string& msg) {
        return Status(StatusCode::BIND_ERROR, msg);
    }

    static Status ListenError(const std::string& msg) {
        return Status(StatusCode::LISTEN_ERROR, msg);
    }

    static Status AcceptError(const std::string& msg) {
        return Status(StatusCode::ACCEPT_ERROR, msg);
    }

    static Status ReadError(const std::string& msg) {
        return Status(StatusCode::READ_ERROR, msg);
    }

    static Status WriteError(const std::string& msg) {
        return Status(StatusCode::WRITE_ERROR, msg);
    }

    // HTTP 相关错误工厂函数
    static Status HttpParseError(const std::string& msg) {
        return Status(StatusCode::HTTP_PARSE_ERROR, msg);
    }

    static Status HttpInvalidRequest(const std::string& msg) {
        return Status(StatusCode::HTTP_INVALID_REQUEST, msg);
    }

    static Status HttpUnsupportedMethod(const std::string& msg) {
        return Status(StatusCode::HTTP_UNSUPPORTED_METHOD, msg);
    }

    static Status HttpResourceNotFound(const std::string& msg) {
        return Status(StatusCode::HTTP_RESOURCE_NOT_FOUND, msg);
    }

    static Status HttpVersionNotSupported(const std::string& msg) {
        return Status(StatusCode::HTTP_VERSION_NOT_SUPPORTED, msg);
    }

    static Status HttpRequestTimeout(const std::string& msg) {
        return Status(StatusCode::HTTP_REQUEST_TIMEOUT, msg);
    }

    static Status HttpTooLarge(const std::string& msg) {
        return Status(StatusCode::HTTP_TOO_LARGE, msg);
    }

    static Status HttpServerError(const std::string& msg) {
        return Status(StatusCode::HTTP_SERVER_ERROR, msg);
    }

    static Status HttpForbidden(const std::string& msg) {
        return Status(StatusCode::HTTP_FORBIDDEN, msg);
    }

    // 数据库相关错误工厂函数
    static Status DatabaseError(const std::string& msg) {
        return Status(StatusCode::DATABASE_ERROR, msg);
    }

    static Status DatabaseConnectionFailed(const std::string& msg) {
        return Status(StatusCode::DATABASE_CONNECTION_FAILED, msg);
    }

    static Status DatabaseQueryFailed(const std::string& msg) {
        return Status(StatusCode::DATABASE_QUERY_FAILED, msg);
    }

    static Status DatabaseAccessDenied(const std::string& msg) {
        return Status(StatusCode::DATABASE_ACCESS_DENIED, msg);
    }

    // 资源相关错误工厂函数
    static Status FileNotFound(const std::string& msg) {
        return Status(StatusCode::FILE_NOT_FOUND, msg);
    }

    static Status AccessDenied(const std::string& msg) {
        return Status(StatusCode::ACCESS_DENIED, msg);
    }

    static Status InsufficientMemory(const std::string& msg) {
        return Status(StatusCode::INSUFFICIENT_MEMORY, msg);
    }

    static Status OutOfDiskSpace(const std::string& msg) {
        return Status(StatusCode::OUT_OF_DISK_SPACE, msg);
    }

    // 定时器相关错误工厂函数
    static Status TimerAddError(const std::string& msg) {
        return Status(StatusCode::TIMER_ADD_ERROR, msg);
    }

    static Status TimerCancelError(const std::string& msg) {
        return Status(StatusCode::TIMER_CANCEL_ERROR, msg);
    }

    // 连接和会话相关错误工厂函数
    static Status SessionExpired(const std::string& msg) {
        return Status(StatusCode::SESSION_EXPIRED, msg);
    }

    static Status TooManyConnections(const std::string& msg) {
        return Status(StatusCode::TOO_MANY_CONNECTIONS, msg);
    }

    // 认证授权相关错误工厂函数
    static Status AuthenticationFailed(const std::string& msg) {
        return Status(StatusCode::AUTHENTICATION_FAILED, msg);
    }

    static Status AuthorizationFailed(const std::string& msg) {
        return Status(StatusCode::AUTHORIZATION_FAILED, msg);
    }

    // 任务相关错误工厂函数
    static Status TaskQueueFull(const std::string& msg) {
        return Status(StatusCode::TASK_QUEUE_FULL, msg);
    }

    static Status TaskExecutionFailed(const std::string& msg) {
        return Status(StatusCode::TASK_EXECUTION_FAILED, msg);
    }

    // 检查状态是否为 OK
    bool ok() const { return code_ == StatusCode::OK; }

    // 获取状态码
    StatusCode code() const { return code_; }

    // 获取错误消息
    const std::string& message() const { return msg_; }

    // 获取错误消息的 C 字符串形式
    const char* c_str() const { return msg_.c_str(); }

    // 获取错误的字符串表示
    std::string toString() const {
        switch (code_) {
            case StatusCode::OK:
                return "OK";
            case StatusCode::UNKNOWN_ERROR:
                return "Unknown error: " + msg_;
            case StatusCode::INVALID_ARGUMENT:
                return "Invalid argument: " + msg_;
            case StatusCode::PERMISSION_DENIED:
                return "Permission denied: " + msg_;
            case StatusCode::RESOURCE_EXHAUSTED:
                return "Resource exhausted: " + msg_;
            case StatusCode::UNAVAILABLE:
                return "Unavailable: " + msg_;
            case StatusCode::UNIMPLEMENTED:
                return "Unimplemented: " + msg_;
            case StatusCode::INTERNAL_ERROR:
                return "Internal error: " + msg_;
            case StatusCode::TIMEOUT:
                return "Timeout: " + msg_;
            case StatusCode::CANCELLED:
                return "Cancelled: " + msg_;
            case StatusCode::NETWORK_ERROR:
                return "Network error: " + msg_;
            case StatusCode::CONNECTION_REFUSED:
                return "Connection refused: " + msg_;
            case StatusCode::CONNECTION_CLOSED:
                return "Connection closed: " + msg_;
            case StatusCode::SOCKET_ERROR:
                return "Socket error: " + msg_;
            case StatusCode::BIND_ERROR:
                return "Bind error: " + msg_;
            case StatusCode::LISTEN_ERROR:
                return "Listen error: " + msg_;
            case StatusCode::ACCEPT_ERROR:
                return "Accept error: " + msg_;
            case StatusCode::READ_ERROR:
                return "Read error: " + msg_;
            case StatusCode::WRITE_ERROR:
                return "Write error: " + msg_;
            case StatusCode::HTTP_PARSE_ERROR:
                return "HTTP parse error: " + msg_;
            case StatusCode::HTTP_INVALID_REQUEST:
                return "HTTP invalid request: " + msg_;
            case StatusCode::HTTP_UNSUPPORTED_METHOD:
                return "HTTP unsupported method: " + msg_;
            case StatusCode::HTTP_RESOURCE_NOT_FOUND:
                return "HTTP resource not found: " + msg_;
            case StatusCode::HTTP_VERSION_NOT_SUPPORTED:
                return "HTTP version not supported: " + msg_;
            case StatusCode::HTTP_REQUEST_TIMEOUT:
                return "HTTP request timeout: " + msg_;
            case StatusCode::HTTP_TOO_LARGE:
                return "HTTP request too large: " + msg_;
            case StatusCode::HTTP_SERVER_ERROR:
                return "HTTP server error: " + msg_;
            case StatusCode::HTTP_FORBIDDEN:
                return "HTTP forbidden: " + msg_;
            case StatusCode::DATABASE_ERROR:
                return "Database error: " + msg_;
            case StatusCode::DATABASE_CONNECTION_FAILED:
                return "Database connection failed: " + msg_;
            case StatusCode::DATABASE_QUERY_FAILED:
                return "Database query failed: " + msg_;
            case StatusCode::DATABASE_ACCESS_DENIED:
                return "Database access denied: " + msg_;
            case StatusCode::FILE_NOT_FOUND:
                return "File not found: " + msg_;
            case StatusCode::ACCESS_DENIED:
                return "Access denied: " + msg_;
            case StatusCode::INSUFFICIENT_MEMORY:
                return "Insufficient memory: " + msg_;
            case StatusCode::OUT_OF_DISK_SPACE:
                return "Out of disk space: " + msg_;
            case StatusCode::TIMER_ADD_ERROR:
                return "Timer add error: " + msg_;
            case StatusCode::TIMER_CANCEL_ERROR:
                return "Timer cancel error: " + msg_;
            case StatusCode::SESSION_EXPIRED:
                return "Session expired: " + msg_;
            case StatusCode::TOO_MANY_CONNECTIONS:
                return "Too many connections: " + msg_;
            case StatusCode::AUTHENTICATION_FAILED:
                return "Authentication failed: " + msg_;
            case StatusCode::AUTHORIZATION_FAILED:
                return "Authorization failed: " + msg_;
            case StatusCode::TASK_QUEUE_FULL:
                return "Task queue full: " + msg_;
            case StatusCode::TASK_EXECUTION_FAILED:
                return "Task execution failed: " + msg_;
            default:
                return "Unknown error code (" + std::to_string(static_cast<int>(code_)) + "): " + msg_;
        }
    }

private:
    StatusCode code_;
    std::string msg_;
};

// 便捷宏定义
#define RETURN_IF_ERROR(status) \
    do { \
        const Status& _s = (status); \
        if (!_s.ok()) { \
            return _s; \
        } \
    } while (0)

#define ASSIGN_OR_RETURN(lhs, rexpr) \
    do { \
        auto _status = (rexpr); \
        if (!_status.ok()) { \
            return _status; \
        } \
        lhs = std::move(_status.value()); \
    } while (0)

}  // namespace webserver::common

#endif // WEBSERVER_STATUS_H