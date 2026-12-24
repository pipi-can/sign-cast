#!/usr/bin/env bash
# @brief: 检查提交历史里的 Cooperate-block 是否合法。需要时手动跑；默认检查 HEAD 可达的所有提交。
# @param: $1 可选，git rev-list 的范围，例如 origin/main..HEAD
# @retval: 0 全部通过；1 有错误；2 参数不对

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,4p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

ASSETS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CHECK="$ASSETS/coop-check-commit-msg.sh"

if (( $# > 1 )); then
  echo "用法: coop-check-history.sh [提交范围]" >&2
  exit 2
fi

range="${1:-HEAD}"

if ! git rev-parse --verify HEAD >/dev/null 2>&1; then
  echo "还没有提交，跳过提交说明检查。"
  exit 0
fi

if ! shas="$(git rev-list --reverse "$range" 2>/dev/null)"; then
  printf '不是合法的提交范围: %s\n' "$range" >&2
  exit 2
fi

tmp="$(mktemp "${TMPDIR:-/tmp}/coop-msg.XXXXXX")"
err="${tmp}.err"
trap 'rm -f "$tmp" "$err"' EXIT

errors=0
count=0
while IFS= read -r sha; do
  [[ -z "$sha" ]] && continue
  count=$(( count + 1 ))
  git log -1 --format=%B "$sha" > "$tmp"
  if ! bash "$CHECK" "$tmp" >/dev/null 2>"$err"; then
    printf '提交 %s 的说明不合法：\n' "$sha" >&2
    sed 's/^/  /' "$err" >&2
    errors=$(( errors + 1 ))
  fi
done <<< "$shas"

if (( errors > 0 )); then
  printf '发现 %s 笔提交的 Cooperate-block 不合法。\n' "$errors"
  exit 1
fi

printf '通过：%s 笔提交的 Cooperate-block 正确。\n' "$count"
