#!/usr/bin/env bash
# @brief: 校验提交说明里的 Cooperate-block：必须在末尾、编号存在、不能重复。钩子和自测共用。
# @param: $1 提交说明文件
# @retval: 0 通过；1 有错误；2 参数不对

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,4p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

msg="${1:-}"
[[ -f "$msg" ]] || { echo "用法: coop-check-commit-msg.sh <提交说明文件>" >&2; exit 2; }

# 找第一条看起来像 trailer 的行，包括行首带空格的错误写法。
first="$(awk '/^[ \t]*Cooperate-block:/ { print NR; exit }' "$msg")"
[[ -n "$first" ]] || exit 0

errors=0
declare -A seen=()
fail() { printf '  x %s\n' "$*" >&2; errors=$(( errors + 1 )); }

lineno=0
while IFS= read -r line || [[ -n "$line" ]]; do
  lineno=$(( lineno + 1 ))
  (( lineno < first )) && continue
  line="${line%$'\r'}"
  [[ "$line" =~ ^[[:space:]]*$ ]] && continue
  # git 的注释和 commit -v 的剪刀线不算正文，cleanup 会删掉它们。
  [[ "$line" == \#* ]] && continue
  if [[ "$line" =~ ^#?[[:space:]]*-+[[:space:]]*\>8[[:space:]]*-+ ]]; then
    break
  fi
  if [[ ! "$line" =~ ^Cooperate-block:[[:space:]]*([0-9]+)[[:space:]]*$ ]]; then
    fail "第 $lineno 行不是合法的 Cooperate-block：'$line'。它必须顶格，并放在提交说明末尾。"
    continue
  fi
  id="${BASH_REMATCH[1]}"
  if [[ -n "${seen[$id]:-}" ]]; then
    fail "Cooperate-block: $id 重复出现。"
    continue
  fi
  seen[$id]=1
  if ! coop_find_block_file "$id" >/dev/null 2>&1; then
    fail "Cooperate-block: $id 对应的协作块不存在。"
  fi
done < "$msg"

if (( errors > 0 )); then
  printf '提交说明里的 Cooperate-block 有 %s 个问题。\n' "$errors" >&2
  exit 1
fi
exit 0
