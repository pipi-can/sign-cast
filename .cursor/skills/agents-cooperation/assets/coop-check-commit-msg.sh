#!/usr/bin/env bash
# @brief: 校验提交说明里的 Cooperate-block：必须在末尾、编号存在、不能重复。
#         写了 Cooperate-block 就必须有正文，说明这次怎么做的、为什么这样。
#         open 块必须读到 [OPEN]: none；旧的 done / cancelled 块可以没有 [OPEN]。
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

# 只有标题、没有正文的提交，后续 agent 看不出这次是怎么做的。
body="$(awk -v stop="$first" '
  NR == 1 { next }
  NR >= stop { exit }
  { sub(/\r$/, "") }
  /^[[:space:]]*$/ { next }
  /^#/ { next }
  { print; exit }
' "$msg")"
[[ -n "$body" ]] || fail "写了 Cooperate-block，但提交说明没有正文。正文要写这次怎么做的、为什么这样。"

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
  block_file="$(coop_find_block_file "$id" 2>/dev/null)" || {
    fail "Cooperate-block: $id 对应的协作块不存在。"
    continue
  }
  # 按编号取这一块自己的状态和 [OPEN]，避免同一文件里其它块的值被误用。
  flags="$(coop_block_flags "$id")" || {
    fail "Cooperate-block: $id 读不到状态。"
    continue
  }
  IFS=$'\t' read -r valid state <<< "$flags"
  openval="$(coop_block_open "$id")" || {
    fail "Cooperate-block: $id 读不到 [OPEN]。"
    continue
  }
  # open 块必须读到全大写 [OPEN]: none。读不到通常是缺字段，或写成了 [Open]。
  # 旧的 done / cancelled 块可能还没有 [OPEN]，空值只对它们放过，避免历史检查被卡住。
  if coop_is_active "$valid" "$state"; then
    if [[ "$openval" != "none" ]]; then
      if [[ -z "$openval" ]]; then
        fail "Cooperate-block: $id 是 open，但读不到 [OPEN]。字段名必须全大写，没有待定问题就写 none。"
      else
        fail "Cooperate-block: $id 还有未决问题（[OPEN]: $openval）。先问清楚，改成 none 再提交。"
      fi
    fi
  else
    case "$openval" in
      ""|none) ;;
      *) fail "Cooperate-block: $id 还有未决问题（[OPEN]: $openval）。先问清楚，改成 none 再提交。" ;;
    esac
  fi
done < "$msg"

if (( errors > 0 )); then
  printf '提交说明里的 Cooperate-block 有 %s 个问题。\n' "$errors" >&2
  exit 1
fi
exit 0
