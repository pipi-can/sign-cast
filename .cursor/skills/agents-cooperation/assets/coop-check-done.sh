#!/usr/bin/env bash
# @brief: 检查所有 done 块是否至少有一笔引用它的提交。需要时手动跑。
# @param: 无
# @retval: 0 全部有；1 有 done 块没有引用提交；2 参数不对

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,4p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

if (( $# > 0 )); then
  echo "用法: coop-check-done.sh" >&2
  exit 2
fi

errors=0
count=0
while IFS= read -r row; do
  [[ -z "$row" ]] && continue
  # 列顺序：文件、Index、Valid、State、Author、Title、GitBranch
  IFS="$COOP_SEP" read -r file idx valid state _a _t _b <<<"$row"
  [[ "$valid" == "true" && "$state" == "done" ]] || continue
  count=$(( count + 1 ))
  if [[ -z "$(coop_commit_rows "$idx")" ]]; then
    printf '  x #%s 是 done，但没有提交引用它：%s\n' "$idx" "$file"
    errors=$(( errors + 1 ))
  fi
done < <(coop_scan_rows)

if (( errors > 0 )); then
  printf '发现 %s 个 done 块没有引用提交。\n' "$errors"
  exit 1
fi

printf '通过：%s 个 done 块都有引用提交。\n' "$count"
