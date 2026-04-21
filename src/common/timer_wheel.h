//
// Created by djw on 2026/4/20.
//

#ifndef WEBSERVER_TIMER_WHEEL_H
#define WEBSERVER_TIMER_WHEEL_H

#include <chrono>
#include <functional>
#include <list>
#include <memory>
#include <stdexcept>
#include <vector>

#include "mutex.h"
#include "noncopyable.h"

namespace webserver::common
{

// 定时器节点结构体
struct TimerNode
{
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    using Callback = std::function<void()>;

    TimePoint expire_time; // 绝对过期时间
    Callback callback;     // 回调函数
    bool canceled;         // 是否取消
    size_t rounds;         // 轮次字段，解决超大超时值问题

    // 构造函数
    TimerNode(TimePoint exp, Callback cb, size_t round = 0)
        : expire_time(exp), callback(std::move(cb)), canceled(false), rounds(round)
    {
    }
};

class TimerWheel final : public noncopyable
{
  public:
    // tick_interval_ms: 每个槽代表的时间
    // slot_count: 槽数量
    explicit TimerWheel(size_t slot_count = 60, size_t tick_interval_ms = 1000)
        : slot_count_(slot_count), tick_interval_ms_(tick_interval_ms), current_slot_(0), slots_(slot_count)
    {
        if (slot_count == 0 || tick_interval_ms == 0)
        {
            throw std::invalid_argument("TimerWheel: slot_count and tick_interval_ms must be positive");
        }
    }

    ~TimerWheel() noexcept
    {
        UniqueLock lock(mutex_);
        clear_unlocked();
    }

    // 添加定时器：timeout_ms 超时毫秒数
    std::shared_ptr<TimerNode> add_timer(size_t timeout_ms, std::function<void()> callback)
    {
        if (!callback)
        {
            return nullptr;
        }

        auto now = TimerNode::Clock::now();
        auto expire_time = now + std::chrono::milliseconds(timeout_ms);
        auto node = std::make_shared<TimerNode>(expire_time, std::move(callback), 0);

        UniqueLock lock(mutex_);
        add_timer_internal(node);
        return node;
    }

    // 取消指定定时器
    void cancel_timer(const std::shared_ptr<TimerNode> &node)
    {
        if (!node)
        {
            return;
        }
        UniqueLock lock(mutex_);
        node->canceled = true;
    }

    // 时间轮转动一格（核心函数）
    void tick()
    {
        // 获取当前时间
        auto now = TimerNode::Clock::now();

        // 存储需要执行的回调函数，以便在锁外执行
        std::vector<TimerNode::Callback> callbacks_to_execute;

        {
            UniqueLock lock(mutex_);
            auto &slot_list = slots_[current_slot_];
            auto it = slot_list.begin();

            while (it != slot_list.end())
            {
                auto node = *it;

                // 已取消：直接删除
                if (node->canceled)
                {
                    it = slot_list.erase(it);
                    continue;
                }

                // 轮次 > 0：扣减轮次，保留
                if (node->rounds > 0)
                {
                    node->rounds--;
                    ++it;
                    continue;
                }

                // FIX: 修复时间判断，不提前执行
                if (now >= node->expire_time)
                {
                    // 将回调函数复制到向量中，准备在锁外执行
                    if (node->callback)
                    {
                        callbacks_to_execute.push_back(node->callback);
                    }
                    it = slot_list.erase(it);
                }
                else
                {
                    // 防御性迭代
                    ++it;
                }
            }

            // 移动到下一个槽位
            current_slot_ = (current_slot_ + 1) % slot_count_;
        }

        // 在锁外执行所有收集到的回调函数
        for (const auto &callback : callbacks_to_execute)
        {
            try
            {
                callback();
            }
            catch (...)
            {
                // 忽略回调异常，保证时间轮不崩溃
            }
        }
    }

    // 获取定时器数量（近似值）
    size_t size() const
    {
        UniqueLock lock(mutex_);
        size_t count = 0;
        for (const auto &slot : slots_)
        {
            count += slot.size();
        }
        return count;
    }

    // 清空所有定时器
    void clear()
    {
        UniqueLock lock(mutex_);
        clear_unlocked();
    }

  private:
    void clear_unlocked()
    {
        // FIX: 必须先标记所有节点 canceled，防止外部节点误用
        for (auto &slot : slots_)
        {
            for (auto &node : slot)
            {
                node->canceled = true;
            }
            slot.clear();
        }
    }

    // 内部添加定时器：计算槽位和轮次
    void add_timer_internal(const std::shared_ptr<TimerNode> &node)
    {
        auto now = TimerNode::Clock::now();
        auto diff = node->expire_time - now;

        // FIX: 已过期定时器，直接执行，不放入槽中（保证定时精度）
        if (diff <= std::chrono::milliseconds(0))
        {
            if (node->callback && !node->canceled)
            {
                try
                {
                    node->callback();
                }
                catch (...)
                {
                }
            }
            return;
        }

        // 安全转换为毫秒
        auto diff_ms = std::chrono::duration_cast<std::chrono::milliseconds>(diff).count();
        if (diff_ms <= 0)
        {
            return;
        }

        // FIX: 统一使用 size_t，避免溢出
        size_t total_ticks = static_cast<size_t>(diff_ms) / tick_interval_ms_;

        // 计算轮次与目标槽位
        node->rounds = total_ticks / slot_count_;
        size_t target_slot = (current_slot_ + total_ticks) % slot_count_;

        slots_[target_slot].push_back(node);
    }

    size_t slot_count_;                                        // 总槽数
    size_t tick_interval_ms_;                                  // 每个槽的时间(ms)
    size_t current_slot_;                                      // 当前槽位
    std::vector<std::list<std::shared_ptr<TimerNode>>> slots_; // 槽列表
    mutable Mutex mutex_;                                      // 互斥锁
};

} // namespace webserver::common

#endif // WEBSERVER_TIMER_WHEEL_H