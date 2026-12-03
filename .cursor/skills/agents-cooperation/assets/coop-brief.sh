#!/usr/bin/env bash
# @brief: 接手时先看全貌：块正文 + 引用提交的说明和 diffstat。完整 diff 仍用 git show 逐笔看。
# @param: $1 编号
# @param: --diff  连每笔的完整 diff 一起打印（提交多时输出很大）
# @retval: 0 已输出；1 找不到块或 git log 失败；2 参数不对

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,6p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

usage() { sed -n '2,6p' "$0"; exit "${1:-2}"; }

id=""
show_diff=0
while (( $# > 0 )); do
  case "$1" in
    --diff) show_diff=1; shift ;;
    -h|--help) usage 0 ;;
    *) id="$1"; shift ;;
  esac
done

[[ "$id" =~ ^[0-9]+$ ]] || usage 2

# 正文交给 coop-find.sh：它只对 Valid=true 的块打印内容。
bash "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/coop-find.sh" --id "$id" || exit 1

if ! rows="$(coop_commit_rows "$id")"; then
  printf 'git log 失败，没能列出引用协作块 %s 的提交。\n' "$id" >&2
  exit 1
fi

if [[ -z "$rows" ]]; then
  printf '\n没有提交引用协作块 %s。按块里的效果从零开始。\n' "$id"
  exit 0
fi

count="$(printf '%s\n' "$rows" | wc -l | tr -d '[:space:]')"
printf '\n引用协作块 %s 的提交，从早到晚共 %s 笔：\n' "$id" "$count"

n=0
while IFS=$'\t' read -r sha subject; do
  [[ -z "$sha" ]] && continue
  n=$(( n + 1 ))
  printf '\n%s. %s  %s\n' "$n" "$sha" "$subject"
  if (( show_diff )); then
    git show -m --first-parent "$sha"
  else
    git show -m --first-parent --stat --format='' "$sha"
  fi
done <<< "$rows"

printf '\n下一步：对每笔执行 git show -m --first-parent <hash>。\n'
printf '先读提交说明，再看这一笔自己的 diff；不要只看最新一笔。\n'
