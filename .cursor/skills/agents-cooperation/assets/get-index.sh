#!/usr/bin/env bash
# @brief: 只读。默认列出 [VALID]: true 的协作块；[VALID]: false 的不展示标题和正文。
# @param: --next  只打印下一个可用编号
# @param: --all   连 [VALID]: false 的块标题也列出来。平时不要加，避免占上下文
# @retval: 0

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,5p' "$0"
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
    -h|--help) sed -n '2,5p' "$0"; exit 0 ;;
    *) printf '未知参数: %s\n' "$1" >&2; exit 2 ;;
  esac
done

if (( mode_next )); then
  coop_next_index
  exit 0
fi

active_n=0
invalid_n=0
printf '下一个可用编号: %s\n' "$(coop_next_index)"
echo
if (( show_all )); then
  echo "全部协作块（含 [VALID]: false）:"
else
  echo "有效协作块（[VALID]: true）:"
fi

while IFS= read -r row; do
  [[ -z "$row" ]] && continue
  IFS="$COOP_SEP" read -r file idx valid author title <<<"$row"
  if coop_is_valid "$valid"; then
    active_n=$(( active_n + 1 ))
    printf '  #%s  %s  %s  (%s)\n' "${idx:-缺}" "${author:-?}" "${title:-?}" "$file"
  else
    invalid_n=$(( invalid_n + 1 ))
    if (( show_all )); then
      printf '  #%s  [VALID=%s]  %s  %s  (%s)\n' \
        "${idx:-缺}" "${valid:-?}" "${author:-?}" "${title:-?}" "$file"
    fi
  fi
done < <(coop_scan_rows)

if (( active_n == 0 )); then
  echo "  （没有）"
fi

if (( ! show_all && invalid_n > 0 )); then
  printf '\n已跳过 %s 个 [VALID]: false 的块，未读取标题和正文。\n' "$invalid_n"
  printf '需要看全部标题时加 --all。\n'
fi
