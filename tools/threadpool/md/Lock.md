# 互斥锁

## 禁止拷贝
因为互斥锁是不能拷贝的，所以需要禁止拷贝
```c++
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;
```

## noexcept
noexcept 关键字用于指示函数不会抛出异常。如果确保函数不会抛出异常，则可以使用 noexcept 关键字来优化性能。
```c++
    void try_lock() noexcept;
```
1. 编译期，当函数被标记为noexcept时，编译器不会为该函数生成异常处理表，不用在调用函数位置插入异常检查和栈展开代码。
2. 运行期，当函数被标记为noexcept时，若产生异常，会直接调用std::terminate()函数，不再进行栈展开。

## lock 和 try_lock
- lock：阻塞式获取锁，直到获取到锁。如果锁当前被其他线程占用，则当前线程会被阻塞，直到锁被释放。
- try_lock：非阻塞式获取锁，如果锁当前被其他线程占用，则当前线程会立即返回，并返回false。


## RAII锁守卫机制
- explicit：禁止隐式类型转换。防止不经意间发生类型转换，难以发现错误。
### 作用
#### 1. 自动加锁和解锁  
* 自动加锁：在进入作用域时自动获取锁。
* 自动解锁：在离开作用域时自动释放锁。
* 这种机制可以有效避免忘记解锁导致的死锁问题。
#### 2. 异常安全
* 如果在持有锁的情况下发生异常，RAII 锁守卫可以确保锁被正确释放。
* 这是通过析构函数的自动调用来实现的，即使在异常抛出的情况下，析构函数也会被调用。
#### 3. 代码简洁性
* 使用 RAII 锁守卫可以减少手动管理锁的代码量，使代码更加简洁和易于维护。
#### 4. 减少错误
* 手动管理锁的代码容易出现错误，如忘记解锁、解锁错误等。
```c++
void thread_function(Mutex& mutex) {
    {
        LockGuard<Mutex> lock(mutex); // 自动加锁
        std::cout << "Thread " << std::this_thread::get_id() << " is running\n";
        // 在这里执行需要线程安全的操作
    } // 自动解锁
}
```

## UniqueLock一种互斥锁管理机制
具有RAII锁守卫机制，但是可以延迟加锁，尝试加锁，释放锁的所有权，与条件变量结合，移动语义，release使用场景
### 作用
#### 1/延迟加锁
假设你有一个函数，需要根据条件来决定是否加锁。如果使用 LockGuard，它会在构造时立即加锁，无法延迟加锁。而 UniqueLock 支持延迟加锁。如果使用 LockGuard，你必须在函数开头就加锁，即使你不需要锁，这会导致不必要的锁开销。
```c++
void maybeDoSomething(Mutex& mutex) {
    UniqueLock<Mutex> lock(mutex, true); // 延迟加锁
    if (needToLock()) {
        lock.lock(); // 显式加锁
        // 执行需要加锁的操作
    }
}
```
#### 2/尝试加锁
有时候，你希望尝试加锁，但不希望阻塞等待。LockGuard 不支持尝试加锁，而 UniqueLock 支持。
```c++
void tryToDoSomething(Mutex& mutex) {
    UniqueLock<Mutex> lock(mutex, true); // 延迟加锁
    if (lock.try_lock()) {
        // 成功加锁，执行操作
    } else {
        // 加锁失败，执行其他操作
    }
}
```
#### 3/释放锁的所有权
在某些复杂场景下，你可能需要将锁的所有权释放给其他线程或对象。LockGuard 不支持释放锁的所有权，而 UniqueLock 支持。
```c++
void transferLock(Mutex& mutex) {
    UniqueLock<Mutex> lock(mutex);
    // 执行一些操作
    lock.unlock(); // 解锁
    Mutex* raw_mutex = lock.release(); // 释放锁的所有权
    // 现在 raw_mutex 可以被其他线程或对象使用
}
```
#### 4/与条件变量结合
条件变量需要能够解锁和重新加锁。LockGuard 不支持解锁和重新加锁，而 UniqueLock 支持。
```c++
void waitForCondition(Mutex& mutex, std::condition_variable& cv) {
    UniqueLock<Mutex> lock(mutex);
    cv.wait(lock, [] { return condition_met; }); // 解锁并等待条件变量
    // 条件满足后，重新加锁并执行操作
}
```
#### 5/移动语义
在某些情况下，你可能需要将锁的所有权转移给其他对象。LockGuard 不支持移动语义，而 UniqueLock 支持。
```c++
UniqueLock::UniqueLock(UniqueLock&& other) noexcept 
: mutex_(other.mutex_), owns_lock_(other.owns_lock_) {
    other.mutex_ = nullptr;
    other.owns_lock_ = false;
}

UniqueLock& UniqueLock::operator=(UniqueLock&& other) noexcept {
    if (this != &other) {
        if (owns_lock_) {
            unlock();
        }
        mutex_ = other.mutex_;
        owns_lock_ = other.owns_lock_;
        other.mutex_ = nullptr;
        other.owns_lock_ = false;
    }
    return *this;
}

void transferLock(Mutex& mutex) {
    UniqueLock<Mutex> lock1(mutex);
    UniqueLock<Mutex> lock2 = std::move(lock1); // 将 lock1 的所有权转移给 lock2
    // 现在 lock2 持有锁
}
```

#### 6/release使用场景
##### 1. 手动管理锁
在某些情况下，你可能需要手动管理锁的生命周期，而不是依赖 UniqueLock 的自动管理。release 方法允许你将锁的所有权从 UniqueLock 转移出来，手动管理锁。
```c++
void manualLockManagement(Mutex& mutex) {
    UniqueLock<Mutex> lock(mutex);
    lock.lock(); // 加锁

    // 执行一些需要加锁的操作
    std::cout << "Lock is held by UniqueLock\n";

    // 释放锁的所有权
    Mutex* raw_mutex = lock.release();
    std::cout << "Lock ownership released from UniqueLock\n";

    // 手动解锁
    raw_mutex->unlock();
}
```
##### 2. 转移锁的所有权给其他线程
在多线程环境中，你可能需要将锁的所有权从一个线程转移到另一个线程。release 方法允许你将锁的所有权转移给其他线程，而不需要重新加锁。
```c++
void transferLockToThread(Mutex& mutex) {
    UniqueLock<Mutex> lock(mutex);
    lock.lock(); // 加锁

    // 创建一个新线程，并将锁的所有权转移给新线程
    std::thread t([mutex]() {
        // 新线程接管锁的所有权
        std::cout << "Lock ownership transferred to new thread\n";
        mutex.unlock(); // 手动解锁
    });

    // 释放锁的所有权
    lock.release();

    t.join();
}
```
##### 3. 配合条件变量使用
在使用条件变量时，你可能需要在等待条件变量时释放锁，并在条件满足后重新加锁。release 方法允许你在等待条件变量时释放锁的所有权，而不需要重新加锁。
```c++
void waitForCondition(Mutex& mutex, std::condition_variable& cv) {
    UniqueLock<Mutex> lock(mutex);
    // 等待条件变量
    cv.wait(lock, [] { return condition_met; });

    // 条件满足后，重新加锁
    std::cout << "Condition met, lock is held again\n";
}
```


# 原子操作
std::atomic<T> a;是一个类模板，用于原子操作。

对于简单的互斥操作，使用mutex太过臃肿，而使用原子操作，操作系统底层会自动加锁，确保线程安全。且执行速度比mutex快。

例如，一个简单的计数器count，使用mutex需要加锁，解锁，而使用原子操作，只需要一个原子操作++count。