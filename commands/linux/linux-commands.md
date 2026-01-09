# compress and uncompress file
```bash
tar -[parameters] [target] [region] 
tar -[parameters] [region]

parameters:
-c: compress
-v: extract
-v: show the verbose information
-f: specify the file name
-z: with gzip
-j: with bzip2

zip -r [target] [region、file1、file2]
unzip [region]  -d [targetdir]
```

# linux's profile and bashrc
```bash
~/.bashrc  # will be used when you open a new terminal
~/.profile  # will be used when you login
/etc/profile  # will be used when you login
/etc/bash.bashrc # it is the bashrc file of the system
```

# linux manual and help
```bash
man [command] # show the manual of the command
help [command] # show the help of the command
```

# linux uninstall
```bash
dpkg --list | grep [package] # check the package is installed
apt list --installed | grep [package] # check the package is installed

dpkg -r [package] # uninstall the package
apt remove [package] # uninstall the package
apt autoremove # remove the unused packages
apt --fix-broken install # fix the broken packages
```

# 系统信息
```bash
lsb_release -a # show the linux distribution information
uname -a # show the system information

lscpu # show the cpu information
free -h # show the memory information
df -h # show the disk information
lspci # show the pci information
lsusb # usb 
```