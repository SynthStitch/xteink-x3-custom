  # 1. 创建一个没有历史的新分支
  git checkout --orphan new_branch

  # 2. 添加所有文件
  git add -A

  # 3. 提交
  git commit -m "Initial commit"

  # 4. 删除原来的主分支
  git branch -D master

  # 5. 将新分支重命名为 main
  git branch -m master

  # 6. 强制推送到远程
  git push -f origin master
