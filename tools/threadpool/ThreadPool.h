#ifndef THREADPOOL_H_
#define THREADPOOL_H_

#include <iostream>
#include <random>

#include <stdio.h>
#include <vector>
#include <queue>
#include <memory>
#include <atomic>
#include <functional>
#include "Locker.h"
#include "ConditionVariable.h"
#include <thread>

const int TASK_MAX_THRESHOLD = 3;
/***********************************任务 */
//任务抽象基类
class Task
{
    public:
        //用户可以自定义任务类型，继承自Task，重run方法，实现自定义任务。
        virtual void run() = 0;

};

//模式
enum class PoolMode
{
    MODE_FIXED, //固定数量线程
    MODE_CACHED //动态增长
};

/***********************************线程 */
//线程类型
class Thread
{
    public:
        //线程函数对象类型
        using ThreadFunc = std::function<void()>;
        Thread(ThreadFunc func);
        ~Thread();
        void start();
    private:
        ThreadFunc func_;
};

Thread::Thread(ThreadFunc func)
:func_(func)
{}

Thread::~Thread()
{}

void Thread::start()
{
    //创建一个线程来执行func_
    std::thread t(func_);
    //分离线程，不等待线程结束
    t.detach();
}

/***********************************线程池 */
class ThreadPool
{
    public:
        ThreadPool();
        ~ThreadPool();

        //设置线程池模式
        void setMode(PoolMode mode);

        //设置task任务队列阈值
        void setTaskQueMaxThreshold(int threshold);

        //提交任务给线程池
        void submitTask(std::shared_ptr<Task> sp);

        //启动线程池
        void start(int initThreadSize = 4);

        //禁止拷贝和赋值
        ThreadPool(const ThreadPool&) = delete;
        ThreadPool& operator=(const ThreadPool&) = delete;

    private:
        //定义线程函数
        void threadFunc();
    private:
        std::vector<std::unique_ptr<Thread>> threads_; //线程列表
        int initThreadSize_; //初始化线程数量
        
        std::queue<std::shared_ptr<Task>> taskQue_; //任务队列
        std::atomic_int taskSize_; //任务数量
        int taskQueMaxThreshold_; //任务队列最大阈值

        Mutex taskQueMtx_; //互斥锁
        ConditionVariable notFull_; //非满条件变量
        ConditionVariable notEmpty_; //非空条件变量

        PoolMode poolmode_; //模式
};

ThreadPool::ThreadPool()
:initThreadSize_(0)
,taskSize_(0)
,taskQueMaxThreshold_(TASK_MAX_THRESHOLD)
,poolmode_(PoolMode::MODE_FIXED)
{}

ThreadPool::~ThreadPool()
{}

void ThreadPool::setMode(PoolMode mode)
{
    poolmode_ = mode;
}

void ThreadPool::setTaskQueMaxThreshold(int threshold)
{
    taskQueMaxThreshold_ = threshold;
}

//提交任务给线程池
void ThreadPool::submitTask(std::shared_ptr<Task> sp)
{
    //1. 获取锁--队列本身不是线程安全的，需要加锁
    UniqueLock lock(taskQueMtx_);

    //2. 线程通信，协调生产者和消费者
    //等待队列不满
    /**
     * wait_for --- 其功能无误后再使用
     * 用户提交任务，若阻塞时长大于1s，则应当向用户返回错误提示
     */
    bool ret =notFull_.wait_for(lock, 
                                std::chrono::seconds(1), 
                                [&]()->bool { return taskQue_.size() < (size_t)taskQueMaxThreshold_; });
    if (!ret) {
        std::cout << "submitTask failed, task que is full" << std::endl;
    }
    //notFull_.wait(lock, [&]()->bool { return taskQue_.size() < (size_t)taskQueMaxThreshold_; });

    // 如果有空余，则把任务放入队列
    taskQue_.emplace(sp);
    taskSize_++;

    // 队列不空，会通知消费者
    notEmpty_.notify_all();

}

//启动线程池
void ThreadPool::start(int initThreadSize)
{
    //初始化线程数量
    initThreadSize_ = initThreadSize;

    //1. 创建线程--只创建而不启动，保证各个线程公平
    for (int i = 0; i < initThreadSize_; i++)
    {
        auto ptr = std::make_unique<Thread>((std::bind(&ThreadPool::threadFunc, this)));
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

void ThreadPool::threadFunc()
{
    while (true)
    {
        std::shared_ptr<Task> task;
        {
            //1. 获取锁
            UniqueLock lock(taskQueMtx_);

            // 打印信息
            std::cout << "thread " << std::this_thread::get_id() << " is waiting" << std::endl;

            //2. 等待任务队列不为空
            notEmpty_.wait(lock, [&]()->bool {return taskQue_.size() > 0;});

            std::cout << "thread " << std::this_thread::get_id() << " has got task" << std::endl;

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
#endif //THREADPOOL_H_