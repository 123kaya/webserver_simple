// 禁止赋值和拷贝

#ifndef NONCOPYABLE_H
#define NONCOPYABLE_H

namespace webserver::common
{
class noncopyable
{
  public:
    noncopyable() = default;
    ~noncopyable() = default;
    noncopyable(const noncopyable &) = delete;
    noncopyable &operator=(const noncopyable &) = delete;
};
} // namespace webserver::common
#endif