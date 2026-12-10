#!/bin/bash
# 探测国内镜像/代码托管站可达性，为基准源码找可获取路径
set -uo pipefail
urls=(
  "https://mirrors.ustc.edu.cn"
  "https://mirrors.tuna.tsinghua.edu.cn"
  "https://gitee.com"
  "https://gitcode.com"
  "https://pypi.tuna.tsinghua.edu.cn"
  "https://mirrors.aliyun.com"
  "https://github.com"
  "https://codeload.github.com"
)
for u in "${urls[@]}"; do
  code=$(curl -sS -m 8 -o /dev/null -w "%{http_code}" "$u" 2>/dev/null)
  echo "$u -> ${code:-FAIL}"
done
