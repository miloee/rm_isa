#!/bin/bash
# 一键发布 rm-isa 到 GitHub（miloee/rm-isa）。
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

REPO="${GH_REPO:-miloee/rm_isa}"
REMOTE="git@github.com:${REPO}.git"

echo "==== 发布 $REPO ===="
if [ -z "${GH_TOKEN:-}" ]; then
  cat <<'EOF'
未设置 GH_TOKEN，无法自动创建仓库。请先：
  1. 打开 https://github.com/settings/tokens/new
  2. 勾 repo（完整仓库权限），生成 token
  3. export GH_TOKEN=ghp_xxx
然后再运行本脚本。
（已有仓库的话不需要 token，脚本会直接推送。）
EOF
fi

if ! timeout 30 git ls-remote "$REMOTE" >/dev/null 2>&1; then
  if [ -z "${GH_TOKEN:-}" ]; then
    echo "ERROR: 远端仓库不存在且未设置 GH_TOKEN" >&2
    exit 1
  fi
  echo "创建 GitHub 仓库 $REPO ..."
  curl -sS -f -X POST https://api.github.com/user/repos \
    -H "Authorization: token $GH_TOKEN" \
    -H "Accept: application/vnd.github+json" \
    -d "{"name":"${REPO#*/}","description":"RM (RISC-V MILO) ISA, LLVM toolchain, musl port and simulators","private":false,"has_issues":true}" \
    >/dev/null
fi

git remote set-url origin "$REMOTE"
echo "推送 main ..."
git push -u origin main

TAG="$(git describe --tags --abbrev=0 2>/dev/null || true)"
if [ "$TAG" != "v1.3.1" ]; then
  echo "创建 tag v1.3.1 ..."
  git tag -a v1.3.1 -m "RM encoding spec v1.3.1: 300 instructions, full toolchain + musl + dynamic linking"
  git push origin v1.3.1
fi

echo "==== 发布完成: https://github.com/$REPO ===="
