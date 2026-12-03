#!/usr/bin/env bash
# @brief: 取消一条协作块。把 [Valid] 改成 false、[State] 改成 cancelled，并把原因写到 [Comments] 第一行。
# @param: $1 编号
# @param: $2 取消原因，不能含换行
# @retval: 0 已取消或本来就是取消状态；1 找不到或状态不对；2 参数不对

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,5p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

id="${1:-}"
reason="${2:-}"
[[ "$id" =~ ^[0-9]+$ ]] || { echo "用法: coop-cancel.sh <编号> <取消原因>" >&2; exit 2; }
[[ -n "$reason" ]] || { echo "必须给取消原因，写在 [Comments] 第一行。" >&2; exit 2; }
if [[ "$reason" == *$'\n'* || "$reason" == *$'\r'* ]]; then
  echo "取消原因不能包含换行。" >&2
  exit 2
fi

rel="$(coop_find_block_file "$id")" || exit 1
flags="$(coop_block_flags "$id")" || { printf '读不到协作块 %s 的状态。\n' "$id" >&2; exit 1; }
IFS=$'\t' read -r valid state <<< "$flags"

if [[ "$valid" == "false" ]]; then
  printf '协作块 %s 已经是取消状态。\n' "$id"
  exit 0
fi
if [[ -z "$state" ]]; then
  printf '协作块 %s 缺 [State]，先补 [State]: open 再取消。\n' "$id" >&2
  exit 1
fi

file="$COOP_ROOT/$rel"
tmp="${file}.tmp.$$"
trap 'rm -f "$tmp"' EXIT

REASON="$reason" awk -v id="$id" '
  function idval(line, v) {
    v = line
    sub(/^\[[Ii]ndex\][:：][ \t]*/, "", v)
    sub(/[ \t\r]+$/, "", v)
    return v
  }
  /^[ \t]*(```|~~~)/ { print; fence = !fence; next }
  fence { print; next }
  /^\[[Ii]ndex\][:：]/ {
    inblock = (idval($0) == id)
    seen_comment = 0
  }
  inblock && /^\[[Vv]alid\][:：]/ { print "[Valid]: false"; next }
  inblock && /^\[[Ss]tate\][:：]/ { print "[State]: cancelled"; next }
  { print }
  inblock && !seen_comment && /^\[[Cc]omments\][:：]/ {
    print "  [已取消] " ENVIRON["REASON"]
    seen_comment = 1
  }
' "$file" > "$tmp"

mv "$tmp" "$file"
trap - EXIT
printf '已取消协作块 #%s。\n' "$id"
printf '原因已写到 [Comments] 第一行。提交时在说明末尾写 Cooperate-block: %s\n' "$id"
