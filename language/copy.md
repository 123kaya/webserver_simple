# 浅拷贝
浅拷贝是指创建一个新对象，而使用原对象进行逐位复制。

尤其对于指针类型，仅仅是复制指针地址，而不是复制指针指向的内容。因此新对象和原对象指向同一块内存。**在某些情况下，两个对象尝试释放同一块，造成“双重释放”**
即，释放后的内存会归还给操作系统，再次释放，该进程尝试操作已不属于当前进程的内存，出于安全这不被操作系统允许，会导致程序崩溃。

# 深拷贝
深拷贝是指创建一个新对象，在复制对象的同时，也会将指针指向的资源也复制一份。这样新对象和原对象指向的资源就互不影响了。

## 拷贝赋值
| 维度       | 拷贝构造函数<br>`T(const T&)`   | 拷贝赋值运算符<br>`T& operator=(const T&)`         |
| -------- | ------------------------- | ------------------------------------------- |
| 触发时机     | **从无到有**创建新对象，并用同型对象初始化它  | **两个已存在**的对象之间赋值                            |
| 对象状态     | 构造前内存/资源不存在               | 赋值前对象已经构造好，可能已持有资源                          |
| 典型任务     | 1. 分配新资源<br>2. 把源对象数据复制进来 | 1. **先释放旧资源**<br>2. 再分配新资源<br>3. 把源对象数据复制进来 |
| 是否需自赋值检查 | 不需要（不可能自己给自己构造）           | **必须**检查 `if (this != &rhs)`，防止自赋值时先删后读     |
| 返回值      | 无（构造函数没有返回值）              | 返回 `*this` 的引用，支持链式赋值 `a = b = c;`          |
| 编译器默认版本  | 位-wise 浅拷贝                | 位-wise 浅拷贝                                  |
| 深拷贝语义    | 你可以把资源“重新分配+复制”放在这里       | 你也可以把资源“重新分配+复制”放在这里，但多了“先清理旧资源”这一步         |


```c++
class Shallow {
public:
    char* data;
    Shallow(const char* s) {
        data = new char[strlen(s)+1];
        strcpy(data, s);
    }
    // 没写拷贝构造 / 拷贝赋值 → 编译器自动生成“浅拷贝”版本
    ~Shallow() { delete[] data; }
};

class Deep {
public:
    char* data;
    Deep(const char* s) {
        data = new char[strlen(s)+1];
        strcpy(data, s);
    }
    // 深拷贝拷贝构造
    Deep(const Deep& rhs) {
        data = new char[strlen(rhs.data)+1];
        strcpy(data, rhs.data);
    }
    // 深拷贝拷贝赋值
    Deep& operator=(const Deep& rhs) {
        if (this != &rhs) {
            delete[] data;                // 释放旧资源
            data = new char[strlen(rhs.data)+1];
            strcpy(data, rhs.data);       // 复制新资源
        }
        return *this;
    }
    ~Deep() { delete[] data; }
};

int main() {
    {
        Shallow a("hello");
        Shallow b(a);   // 浅拷贝：a.data == b.data
    }                   // 会 double-free，未定义行为

    {
        Deep a("hello");
        Deep b(a);      // 深拷贝：两份独立内存
        b = a;          // 拷贝赋值，也是深拷贝
    }                   // 安全
}
```