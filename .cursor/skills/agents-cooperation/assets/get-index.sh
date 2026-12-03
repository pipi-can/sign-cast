#!/usr/bin/env bash
# @brief: 只读。默认只列 [Valid]: true 且 [State]: open 的协作块，done/cancelled 不展示正文。
# @param: --next  只打印下一个可用编号
# @param: --all   连 done 和 cancelled 的块标题也列出来。平时不要加，避免占上下文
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
done_n=0
cancelled_n=0
printf '下一个可用编号: %s\n' "$(coop_next_index)"
echo
if (( show_all )); then
  echo "全部协作块（含 done/cancelled）:"
else
  echo "有效协作块（Valid=true 且 State=open）:"
fi

while IFS= read -r row; do
  [[ -z "$row" ]] && continue
  IFS="$COOP_SEP" read -r file idx valid state author title _b <<<"$row"
  if coop_is_active "$valid" "$state"; then
    active_n=$(( active_n + 1 ))
    printf '  #%s  %s  %s  (%s)\n' "${idx:-缺}" "${author:-?}" "${title:-?}" "$file"
  else
    if [[ "$valid" == "true" ]]; then
      done_n=$(( done_n + 1 ))
    else
      cancelled_n=$(( cancelled_n + 1 ))
    fi
    if (( show_all )); then
      printf '  #%s  [Valid=%s State=%s]  %s  %s  (%s)\n' \
        "${idx:-缺}" "${valid:-?}" "${state:-?}" "${author:-?}" "${title:-?}" "$file"
    fi
  fi
done < <(coop_scan_rows)

if (( active_n == 0 )); then
  echo "  （没有）"
fi

if (( ! show_all && (done_n + cancelled_n) > 0 )); then
  printf '\n已跳过 %s 个 done、%s 个 cancelled 的块，未读取正文。\n' "$done_n" "$cancelled_n"
  printf '需要看历史时加 --all。\n'
fi
