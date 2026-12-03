#!/usr/bin/env bash
# @brief: 把一条已完成的协作块标成 done。只改 [State]，不动效果正文。
# @param: $1 编号
# @retval: 0 已改或本来就是 done；1 找不到、已取消或状态不对；2 参数不对

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,4p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

id="${1:-}"
[[ "$id" =~ ^[0-9]+$ ]] || { echo "用法: coop-close.sh <编号>" >&2; exit 2; }

rel="$(coop_find_block_file "$id")" || exit 1
flags="$(coop_block_flags "$id")" || { printf '读不到协作块 %s 的状态。\n' "$id" >&2; exit 1; }
IFS=$'\t' read -r valid state <<< "$flags"

if [[ "$valid" != "true" ]]; then
  printf '协作块 %s 已取消，不能标成 done。\n' "$id" >&2
  exit 1
fi

case "$state" in
  done)
    printf '协作块 %s 已经是 done。\n' "$id"
    exit 0
    ;;
  open) ;;
  "")
    printf '协作块 %s 缺 [State]，先补 [State]: open 再关闭。\n' "$id" >&2
    exit 1
    ;;
  *)
    printf '协作块 %s 的 [State] 是 %s，不能标成 done。\n' "$id" "$state" >&2
    exit 1
    ;;
esac

file="$COOP_ROOT/$rel"
tmp="${file}.tmp.$$"
trap 'rm -f "$tmp"' EXIT

awk -v id="$id" '
  function idval(line, v) {
    v = line
    sub(/^\[[Ii]ndex\][:：][ \t]*/, "", v)
    sub(/[ \t\r]+$/, "", v)
    return v
  }
  /^[ \t]*(```|~~~)/ { print; fence = !fence; next }
  fence { print; next }
  /^\[[Ii]ndex\][:：]/ { inblock = (idval($0) == id) }
  inblock && /^\[[Ss]tate\][:：]/ { print "[State]: done"; next }
  { print }
' "$file" > "$tmp"

mv "$tmp" "$file"
trap - EXIT
printf '已把协作块 #%s 标为 done。\n' "$id"
printf '提交时在说明末尾写 Cooperate-block: %s\n' "$id"
