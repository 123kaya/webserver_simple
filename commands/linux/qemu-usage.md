# 创建虚拟硬盘
```bash
qemu-img create -f qcow2 ubuntu.qcow2 20G
```
创建一个20GB大小的名为ubuntu.qcow2的虚拟硬盘文件。

# 启动虚拟机
```bash
qemu-system-x86_64 -enable-kvm \
	               -cpu qemu64,+vmx \
                   -m 4G \
	               -smp cores=4 \
				   -hda embeddedOS.vmdk \
				   -net nic \
				   -net user \
				   -usbdevice keyboard \
				   -usbdevice mouse

```
- m 4G：
    分配给虚拟机的内存大小为 4GB。
- cpu host：
    让虚拟机使用主机的 CPU 特性。这意味着虚拟机会利用主机 CPU 的所有特性（如指令集扩展等），以获得更好的性能。
- smp cores=4：
    设置虚拟机的 CPU 核心数为 4 个核心。-smp 参数用于指定虚拟机的 CPU 配置，cores=4 表示虚拟机有 4 个核心。
- hda ubuntu.qcow2：
    指定虚拟机的硬盘镜像文件为 ubuntu.qcow2。-hda 参数用于指定第一个硬盘设备，这里使用的是 QEMU 的 qcow2 格式镜像文件。
- cdrom ubuntu.iso：
    指定虚拟机的 CD-ROM 镜像文件为 ubuntu.iso。这通常用于安装操作系统或提供额外的软件包。
- boot d：
    设置虚拟机的启动顺序，d 表示从 CD-ROM 启动。这通常用于安装操作系统时，让虚拟机从 CD-ROM 镜像启动。
- net nic：
    添加一个网络接口卡（NIC）到虚拟机。这会为虚拟机创建一个虚拟的网络接口，用于网络通信。
- net user,hostfwd=tcp::2222-:22：
    配置用户模式网络，并设置端口转发规则。
        user 模式表示使用 QEMU 的用户模式网络，这种模式不需要配置复杂的网络环境，但功能有限。
        hostfwd=tcp::2222-:22 表示将主机的 2222 端口转发到虚拟机的 22 端口（默认的 SSH 端口）。这意味着你可以通过主机的 2222 端口访问虚拟机的 SSH 服务。


# 创建ARM环境
## 创建硬件环境
```bash
dd if=/dev/zero of=flash.img bs=1M count=64
```
## QEMU 启动命令
```bash
qemu-system-arm \
    -M vexpress-a9 \
    -m 512MB \
    -no-reboot \
    -nographic \
    -monitor telnet:127.0.0.1:1235,server,nowait \ 
    -kernel testos.elf \
    -sd sdcard.img,format=raw \ 
    -serial stdio \
```
-M vexpress-a9： 指定模拟器使用的硬件平台为 vexpress-a9。
-m 512MB： 指定模拟器使用的内存为 512MB。
-no-reboot： 禁止模拟器重启。
-nographic： 禁止图形界面。
-monitor telnet:127.0.0.1:1235,server,nowait： 启用 telnet 监听器，监听 127.0.0.1:1235 端口，并以服务器模式运行。
-kernel testos.elf： 指定内核镜像文件为 testos.elf。
-sd sdcard.img,format=raw： 指定 SD 卡镜像文件为 sdcard.img，并以 raw 格式读取。
-serial stdio： 将串口输出重定向到标准输出。