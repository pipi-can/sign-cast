#!/usr/bin/env bash
# @brief: 按时间从早到晚列出引用了某个协作块的提交。
#         接手的 agent 要按打印顺序逐笔 git show，看这个需求是怎么一步步做成的。
# @param: $1 协作块编号，纯数字，对应提交说明里的 Cooperate-block
# @retval: 0 已列出，包括一笔都没有的情况；2 编号没给或不是纯数字

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,6p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

id="${1:-}"
[[ "$id" =~ ^[0-9]+$ ]] || { echo "用法: coop-log.sh <编号>" >&2; exit 2; }

# 仓库还没有任何提交时，这块无从追溯。
if ! git rev-parse --verify HEAD >/dev/null 2>&1; then
  printf '还没有提交。协作块 %s 无从追溯，按块里的效果从零开始。\n' "$id"
  exit 0
fi

# --all 连其他分支一起看。--reverse 让最早的提交排在第 1 笔。
# 行尾允许空白，避免编号 3 匹配到 30。
pattern='^Cooperate-block: '"${id}"'[[:space:]]*$'
if ! log_out="$(git log --all --reverse --extended-regexp --grep="$pattern" --format='%H%x09%s')"; then
  printf 'git log 失败，没能列出引用协作块 %s 的提交。\n' "$id" >&2
  exit 1
fi

lines=()
while IFS= read -r line; do
  [[ -z "$line" ]] && continue
  lines+=("$line")
done <<< "$log_out"

if (( ${#lines[@]} == 0 )); then
  printf '没有提交引用协作块 %s。按块里的效果从零开始。\n' "$id"
  exit 0
fi

printf '引用协作块 %s 的提交，从早到晚共 %s 笔：\n' "$id" "${#lines[@]}"
n=1
for line in "${lines[@]}"; do
  sha="${line%%$'\t'*}"
  subject="${line#*$'\t'}"
  printf '%s. %s  %s\n' "$n" "$sha" "$subject"
  n=$(( n + 1 ))
done

printf '\n从第 1 笔开始，逐笔执行：\n'
printf '  git show -m --first-parent <上面的完整 hash>\n'
printf '读完这一笔的提交说明和 diff，再看下一笔。\n'
printf '不要只看最新一笔，也不要用第一笔到最后一笔的总 diff 代替逐笔查看。\n'
