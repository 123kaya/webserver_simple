# accelerate download
```bash
https://xuc.xi-xu.me/ 
```

# install qemu
```bash
git clone https://gitlab.com/qemu-project/qemu.git
cd qemu
./configure
make

apt install qemu-system
```

# uninstall vmware
```bash
sudo vmware-installer -u vmware-workstation
```

# 交叉编译
```bash
sudo apt install binutils-arm-none-eabi # 下载交叉编译工具链依赖
sudo apt install gcc-arm-none-eabi # 下载交叉编译工具链
```