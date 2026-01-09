# ubuntu 清理桌面
```bash
# 查找软件名
dpkg --list | grep [package]
# 查找看快捷方式
ls -l ~/.local/share/applications/ # 用户级
ls -l /usr/share/applications/ # 系统级
# 查看详细信息是否为要删除的
cat ~/.local/share/applications/[package].desktop
# 删除快捷方式
rm ~/.local/share/applications/[package].desktop
# 更新桌面
update-desktop-database ~/.local/share/applications/
```

## 方法二
```bash
sudo apt install alacarte
```

## wine
```bash
wine uninstaller
# 卸载器无效时
rm -rf ~/.wine/drive_c/Program\ Files/[package]
```