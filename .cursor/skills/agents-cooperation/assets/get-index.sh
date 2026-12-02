#!/usr/bin/env bash
# @brief: 只读。默认只列出 [Valid]: true 的协作块，false 的不展示标题和正文。
# @param: --next  只打印下一个可用编号
# @param: --all   连废弃块的标题也列出来。平时不要加，避免占上下文
# @retval: 0

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,6p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

mode_next=0
show_all=0
while (( $# > 0 )); do
  case "$1" in
    --next) mode_next=1; shift ;;
    --all)  show_all=1; shift ;;
    -h|--help) sed -n '2,6p' "$0"; exit 0 ;;
    *) printf '未知参数: %s\n' "$1" >&2; exit 2 ;;
  esac
done

if (( mode_next )); then
  coop_next_index
  exit 0
fi

valid_n=0
false_n=0
printf '下一个可用编号: %s\n' "$(coop_next_index)"
echo
if (( show_all )); then
  echo "全部协作块（含废弃）:"
else
  echo "有效协作块（Valid=true）:"
fi

while IFS= read -r row; do
  [[ -z "$row" ]] && continue
  IFS="$COOP_SEP" read -r file idx valid author title _b <<<"$row"
  if [[ "$valid" == "true" ]]; then
    valid_n=$(( valid_n + 1 ))
    printf '  #%s  %s  %s  (%s)\n' "${idx:-缺}" "${author:-?}" "${title:-?}" "$file"
  else
    false_n=$(( false_n + 1 ))
    if (( show_all )); then
      printf '  #%s  [Valid=%s]  %s  %s  (%s)\n' "${idx:-缺}" "${valid:-?}" "${author:-?}" "${title:-?}" "$file"
    fi
  fi
done < <(coop_scan_rows)

if (( valid_n == 0 )); then
  echo "  （没有）"
fi
if (( ! show_all && false_n > 0 )); then
  printf '\n已跳过 %s 个 [Valid]: false 的块，未读取正文。\n' "$false_n"
fi
