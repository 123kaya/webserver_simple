# 生成SSH公钥
```bash
ssh-keygen -t ed25519 -C "Gitee SSH Key" # -t 指定密钥类型，-C 指定注释
ls ~/.ssh/
cat ~/.ssh/id_ed25519.pub # 复制公钥
ssh -T git@gitee.com # 测试十分连通
```

# 关联项目到远程仓库
```bash
git init
git add .
git commit -m "init" # 初始化本地仓库
git remote add origin [address] # 关联远程仓库; origin 是默认的远程仓库名称(可以自定义)
git push -u origin master # 推送到远程仓库, -u 建立跟踪关系
```

# 常用命令
```bash
git status # 查看状态
git add  # 添加工作区文件到暂存区
git commit -m "message" # 提交暂存区文件到本地仓库
git push # 推送本地仓库到远程仓库, 检查无误再向远程仓库推送
```

# 各阶段修改的回退
```bash
git checkout -- [file] # 工作区修改回退, 利用本地仓库覆盖工作区代码
git reset HEAD [file] # 将暂存区修改回退, 即回退到未add前。 但工作区的修改仍然存在
git log # 查看提交历史，方便本地和远程仓库的版本对比
git reset --hard [commit_id] # 将本地仓库修改回退到指定commit版本；但未删除本地仓库commit，仅仅是将HEAD指针指向指定commit
git reflog # 查看本地仓库的所有操作记录，包括commit; 可以再通过git reset --hard [commit_id] 回退到指定commit
```

# 代码冲突
```bash
git pull # 拉取远程仓库更新， 会将远程代码合并到本地仓库
git diff HEAD -- [file] # 查看工作区和本地仓库的差异
# 使用git pull自动合并产生冲突时，需要手动修改冲突文件，对内容进行取舍
```