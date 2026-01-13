# 备份
```bash
sudo cp /etc/apt/sources.list /etc/apt/sources.list.bak
```

# 一键安装源列表
```bash
bash <(curl -sSL https://linuxmirrors.cn/main.sh)
```

# 指定aliyun
```bash
deb https://mirrors.aliyun.com/ubuntu/ noble main restricted universe multiverse
# deb-src https://mirrors.aliyun.com/ubuntu/ noble main restricted universe multiverse

deb https://mirrors.aliyun.com/ubuntu/ noble-security main restricted universe multiverse
# deb-src https://mirrors.aliyun.com/ubuntu/ noble-security main restricted universe multiverse

deb https://mirrors.aliyun.com/ubuntu/ noble-updates main restricted universe multiverse
# deb-src https://mirrors.aliyun.com/ubuntu/ noble-updates main restricted universe multiverse

# deb https://mirrors.aliyun.com/ubuntu/ noble-proposed main restricted universe multiverse
# deb-src https://mirrors.aliyun.com/ubuntu/ noble-proposed main restricted universe multiverse

deb https://mirrors.aliyun.com/ubuntu/ noble-backports main restricted universe multiverse
# deb-src https://mirrors.aliyun.com/ubuntu/ noble-backports main restricted universe multiverse
```
* de为二进制包，deb-src为源码包。仅当要自己编译时才需要源码包。普通用户可以不使用deb-src。

| 代号 | 含义 |
| --- | --- |
| main | 核心包，包含linux内核，systemd等 |
| restricted | 受限包，包含一些不允许安装的包 |
| universe | 通用包，包含一些常用的包 |

* noble：noble为ubuntu的代号，对应的版本为20.04.3 LTS
* noble-security：noble-security为ubuntu的代号，对应的版本为20.04.3 LTS的安全更新
* noble-updates：noble-updates为ubuntu的代号，对应的版本为20.04.3 LTS的更新包
* noble-proposed：noble-proposed为ubuntu的代号，对应的版本为20.04.3 LTS的预发布包
* noble-backports：回溯包，仅当需要新版本软件，但不想升级系统。

预发步包正在测试，不稳定，建议关闭。会产生兼容性问题


