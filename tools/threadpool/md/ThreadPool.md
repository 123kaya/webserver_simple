# 结构
1. Thread类，用于封装单个线程的操作
2. ThreadPool池
3. PoolMode枚举类，定义不同模式
4. Task抽象基类，使用多态为用户提供统一抽象接口。

# 线程池--FIXED
## 成员变量
1. std::vector<std::unique_ptr<Thread>> threads_;线程列表，使用Thread*指针，避免频繁的new和delete，同时使得其他类也可以使用该线程。而使用智能指针，方便自动析构。
2. size_t initThreadSize_;初始化线程数量
3. std::queue<std::shared_ptr<Task>> taskQue__;任务队列，不能使用Task类型，因为Task是抽象基类，需要使用指针实现多态。普通指针可能会有，用户只传来一个临时的对象，传给线程池后，会被析构，导致线程池的任务队列中，存在一个已经析构的对象，导致程序崩溃。所以使用智能指针，拉长任务生命周期，并且利于Task执行完成后，自动析构。
4. std::atomic_uint taskSize_;任务数量,mutex太臃肿，atomic_uint更轻量级
5. size_t taskQueThreshold_;任务队列上限阈值
6. Mutex mutex_;互斥锁，用于保护任务队列
7. ConditionVariable notFull_;任务队列不满条件变量
8. ConditionVariable notEmpty_;任务队列不空条件变量

## 成员函数
### 析构函数
```c++
~ThreadPool() {}
```
即使当前并不需要析构，也需要定义一个空的析构函数，方便以后扩展，能够析构资源。

### 提交任务--用户提交任务，而Thread使用ThreadFunc执行来消费任务

### 启动线程池
```c++
//启动线程池
void ThreadPool::start(int initThreadSize)
{
    //初始化线程数量
    initThreadSize_ = initThreadSize;

    //1. 创建线程--只创建而不启动，保证各个线程公平
    for (int i = 0; i < initThreadSize_; i++)
    {
        auto ptr = std::make_unique<Thread>(new Thread(std::bind(&ThreadPool::threadFunc, this)));
        //创建线程时，将线程定义函数给到thread线程对象
        //unique_ptr不允许拷贝，所以需要使用move
        threads_.emplace_back(std::move(ptr));
    }

    //2. 启动线程
    for (int i = 0; i < initThreadSize_; i++)
    {
        threads_[i]->start();
    }
}
```
unique_ptr不允许拷贝，所以需要使用move

### 线程函数
```c++
void ThreadPool::threadFunc()
{
    while (true)
    {
        std::shared_ptr<Task> task;
        {
            //1. 获取锁
            UniqueLock lock(taskQueMtx_);

            //2. 等待任务队列不为空
            notEmpty_.wait(lock, [&]()->bool {return taskQue_.size() > 0;});

            //若不空，则取出任务，执行任务
            task = taskQue_.front();
            taskQue_.pop();
            taskSize_--;

            //取完一个任务后，发现队列还有任务，可以通知其他线程来取任务
            if (taskQue_.size() > 0)
            {
                notEmpty_.notify_all();
            }
            //取出一个任务后，通知生产者，队列不满
            notFull_.notify_all();

        }//应当释放锁

        if (task != nullptr)
        {
            task->run();            
        }
    }
}
```
线程执行任务时，应当释放锁。避免只有一个线程执行任务，使得其他线程可以获取锁，访问任务队列取任务。

# 线程
## start
用于从任务队列中取出任务，执行任务。

但线程无法访问threadpool中的成员变量，所以可以在threadpool中定义线程函数

## detach
```c++
void Thread::start()
{
    //创建一个线程来执行func_
    std::thread t(func_);
    //分离线程，不等待线程结束
    t.detach();
}
```
std::thread::detach函数的作用是将线程与创建它的线程分离，使其成为一个独立的线程。

1. 当调用detach后，线程将不再与创建它的线程绑定。这意味着创建线程的线程可以继续执行自己的任务，而不会等待被分离的线程结束。
2. 如果不使用detach，创建线程的线程会等待新线程结束（通过join）。使用detach可以避免这种同步等待，使得程序的并发性更强。例如，在一些场景中，主线程需要快速返回，而新线程可能需要较长时间运行，使用detach可以让主线程快速继续执行其他任务。

上述代码将线程t分离，使其独立运行。此时，线程t将不再与start函数绑定，start函数可以快速返回，而线程t会在后台独立运行，直到func_执行完成。

## 函数对象
```c++
using ThreadFunc = std::function<void()>;
ThreadFunc func_;
```
ThreadFunc 是一个类型别名（Type Alias）

ThreadFunc 被定义为 std::function<void()>，表示它可以接受一个无参数且无返回值的函数或可调用对象。

1. std::function 是 C++ 标准库中的一个模板类，用于封装可调用对象。它可以存储、复制和调用任何可调用对象，包括普通函数、Lambda 表达式、函数对象、绑定表达式等。
2. 使用 std::bind 可以将成员函数或带参数的函数绑定到特定的参数上。由此，可以将某个类的成员函数作为参数传递给 std::function 对象。从而可以使用该对象来调用该成员函数。