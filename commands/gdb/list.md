# 生成调试信息
```bash
g++ -g main.cpp -o main
```

# 启动调试器
```bash
gdb main
```

# 常用命令
```bash
run # 启动程序

break main # 在main函数中设置断点
break 10 # 在第10行设置断点

continue # 继续执行程序，直到下一个断点
next # 单步执行，不进入函数
step # 单步执行，进入函数
print a # 打印变量a的值
backtrace # 打印堆栈信息
```

# 高级调试
```bash
break 10 if a == 10 # 在第10行设置断点，如果a的值为10，则断点生效
watch a # 监视变量a的值，如果a的值发生变化，则打印变量a的值

catch syscall # 监视系统调用，如果系统调用发生变化，则打印系统调用信息
catch signal # 监视信号，如果信号发生变化，则打印信号信息
catch throw # 监视异常，如果异常发生变化，则打印异常信息

info threads # 显示所有线程
thread <id> # 切换到指定线程
thread apply all <command> # 对所有线程执行指定命令
```
