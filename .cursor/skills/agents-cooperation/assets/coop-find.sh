#!/usr/bin/env bash
# @brief: 在有效协作块里查找。[Valid]: false 的块不打印正文。
# @param: 若干关键词，命中标题或效果正文即列出
# @param: --id <编号>  打印这一块。若已废弃，只说一声，不打印正文
# @param: --list        只列有效块
# @retval: 0 找到了；1 有效块里没有

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,6p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

usage() { sed -n '2,6p' "$0"; exit "${1:-1}"; }

# @brief: 打印指定编号的块。废弃块只输出一行说明。
# @param: $1 编号
# @retval: 0 找到（含已废弃）；1 没有这个编号
print_block() {
  local id="$1" rel valid
  rel="$(coop_find_block_file "$id")" || return 1
  # 把扫描结果整段读完再判断。中途 awk exit 会让管道收到 SIGPIPE，
  # 在 pipefail 下把一次成功的查找变成脚本失败。
  valid=""
  while IFS= read -r row; do
    [[ -z "$row" ]] && continue
    IFS="$COOP_SEP" read -r _f row_idx row_valid _a _t _b <<<"$row"
    if [[ "$row_idx" == "$id" ]]; then
      valid="$row_valid"
    fi
  done < <(coop_scan_rows)
  if [[ "$valid" != "true" ]]; then
    printf '块 %s 的 [Valid] 是 %s，已废弃，不展示正文。\n' "$id" "${valid:-空}"
    return 0
  fi
  printf '文件: %s\n\n' "$rel"
  awk -v id="$id" '
    NR == 1 { sub(/^\xef\xbb\xbf/, "") }
    /^[ \t]*(```|~~~)/ { fence = !fence }
    {
      if (!fence) {
        l = $0
        sub(/\r$/, "", l)
        if (l ~ /^\[[Ii]ndex\][:：]/) {
          v = l
          sub(/^\[[Ii]ndex\][:：][ \t]*/, "", v)
          sub(/[ \t\r]+$/, "", v)
          if (started && v != id) exit
          if (v == id) started = 1
        }
      }
      if (started) print
    }
  ' "$COOP_ROOT/$rel"
}

# @brief: 只在 Valid=true 的块里搜关键词，命中则打印编号和标题。
# @param: 关键词
# @retval: 0 至少命中一块；1 没有
search_keywords() {
  local -a KW=("$@")
  local row file idx valid title blob hay needle kw hit found=0
  [[ -d "$COOP_ROOT" ]] || { echo "还没有 agents-cooperation/。"; return 1; }
  while IFS= read -r row; do
    [[ -z "$row" ]] && continue
    # 列顺序：文件、Index、Valid、Author、Title、GitBranch
    IFS="$COOP_SEP" read -r file idx valid _author title _branch <<<"$row"
    [[ "$valid" == "true" ]] || continue
    blob="$(awk -v id="$idx" '
      NR == 1 { sub(/^\xef\xbb\xbf/, "") }
      /^[ \t]*(```|~~~)/ { fence = !fence; next }
      fence { next }
      {
        l = $0; sub(/\r$/, "", l)
        if (l ~ /^\[[Ii]ndex\][:：]/) {
          v = l; sub(/^\[[Ii]ndex\][:：][ \t]*/, "", v); sub(/[ \t\r]+$/, "", v)
          if (started && v != id) exit
          if (v == id) started = 1
        }
        if (started) print l
      }
    ' "$COOP_ROOT/$file")"
    # 关键词放在引号里，* ? [ 就是普通字符，不会变成通配符。
    # 不用 grep：Git Bash 里的 grep 读 here-string 时会异常退出。
    hay="${blob,,}"
    hit=0
    for kw in "${KW[@]}"; do
      needle="${kw,,}"
      [[ -n "$needle" ]] || continue
      if [[ "$hay" == *"$needle"* ]]; then
        hit=1
      fi
    done
    if (( hit )); then
      printf '#%s  %s  (%s)\n' "$idx" "$title" "$file"
      found=1
    fi
  done < <(coop_scan_rows)
  (( found )) || return 1
}

if (( $# == 0 )); then usage 1; fi

case "$1" in
  -h|--help) usage 0 ;;
  --list) exec "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/get-index.sh" ;;
  --id)
    [[ -n "${2:-}" ]] || usage 1
    print_block "$2"
    ;;
  *) search_keywords "$@" ;;
esac
