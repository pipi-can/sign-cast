#!/usr/bin/env bash
# @brief: 对比当前改动和协作块的 [Touch]，列出超范围的文件。默认只提醒，不拦提交。
# @param: <编号>   协作块编号
# @param: --staged 只看已经暂存的改动
# @param: --strict 有超范围文件时退出 1；不加时总是退出 0
# @retval: 0 检查完成；1 --strict 且有超范围；2 参数不对

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,6p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

id=""
staged=0
strict=0
while (( $# > 0 )); do
  case "$1" in
    --staged) staged=1; shift ;;
    --strict) strict=1; shift ;;
    -h|--help) sed -n '2,6p' "$0"; exit 0 ;;
    -*) printf '未知参数: %s\n' "$1" >&2; exit 2 ;;
    *) id="$1"; shift ;;
  esac
done

[[ "$id" =~ ^[0-9]+$ ]] || { echo "用法: coop-check-scope.sh <编号> [--staged] [--strict]" >&2; exit 2; }

file="$(coop_find_block_file "$id")" || exit 1
touch_val="$(
  awk '
    /^\[[Tt]ouch\][:：]/ {
      v = $0
      sub(/^\[[Tt]ouch\][:：][ \t]*/, "", v)
      sub(/[ \t\r]+$/, "", v)
      print v
      exit
    }
  ' "$COOP_ROOT/$file"
)"
touch_val="${touch_val//，/,}"

if [[ -z "$touch_val" ]]; then
  printf '块 #%s 没有 [Touch]，跳过范围检查。\n' "$id"
  exit 0
fi

if (( staged )); then
  changed="$(git diff --cached --name-only)"
else
  changed="$(
    {
      git diff --name-only HEAD 2>/dev/null || git diff --name-only
      git diff --cached --name-only
      git ls-files --others --exclude-standard
    } | sort -u
  )"
fi

printf '检查块 #%s 的改动范围\n' "$id"
printf '  [Touch]: %s\n' "$touch_val"

out_count=0
in_count=0
while IFS= read -r f; do
  [[ -n "$f" ]] || continue
  ok=0
  # 改协作块本身（补 [Touch]、改状态）不算超范围。
  if [[ "$f" == agents-cooperation/* ]]; then
    ok=1
  fi
  IFS=',' read -r -a pats <<<"$touch_val"
  for p in "${pats[@]}"; do
    p="${p#"${p%%[![:space:]]*}"}"
    p="${p%"${p##*[![:space:]]}"}"
    [[ -n "$p" ]] || continue
    if [[ "$p" == */ ]]; then
      if [[ "$f" == "$p"* ]]; then
        ok=1
      fi
    else
      # 右侧不加引号，按 glob 匹配。
      if [[ "$f" == $p ]]; then
        ok=1
      fi
    fi
    if (( ok )); then
      break
    fi
  done
  if (( ok )); then
    printf '  在范围内  %s\n' "$f"
    in_count=$(( in_count + 1 ))
  else
    printf '  超范围    %s\n' "$f"
    out_count=$(( out_count + 1 ))
  fi
done <<<"$changed"

if (( out_count == 0 )); then
  printf '通过：%s 个改动都在范围内。\n' "$in_count"
  exit 0
fi

printf '超范围 %s 个文件。要么删掉，要么把它加进 [Touch] 并说明理由。\n' "$out_count"
if (( strict )); then
  exit 1
fi
exit 0
