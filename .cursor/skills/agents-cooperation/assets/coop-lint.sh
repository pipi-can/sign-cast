#!/usr/bin/env bash
# @brief: 检查协作块格式，并拒绝删除块。取消只能把 [VALID] 改成 false。
# @param: -q  少打印通过时的说明
# @retval: 0 没有错误；1 有错误

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,4p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

quiet=0
case "${1:-}" in
  "") ;;
  -q) quiet=1 ;;
  *) printf '未知参数: %s\n' "$1" >&2; exit 2 ;;
esac

errors=0
blocks=0
say()  { (( quiet )) || printf '%s\n' "$*"; }
fail() { printf '  x %s\n' "$*"; errors=$(( errors + 1 )); }

# @brief: 从一段块文本里抽出所有编号。
#         当前块只认 [INDEX]；检查 HEAD 里的旧文件时，还要认出改名前的 [Index]，
#         否则这次改字段名之前如果有人删块，lint 会漏报。
# @param: 标准输入为文件内容
# @retval: 标准输出每行一个编号
extract_indexes() {
  awk '
    NR == 1 { sub(/^\xef\xbb\xbf/, "") }
    /^[ \t]*(```|~~~)/ { fence = !fence; next }
    fence { next }
    /^\[INDEX\][:：]/ || /^\[[Ii]ndex\][:：]/ {
      v = $0
      sub(/^\[INDEX\][:：][ \t]*/, "", v)
      sub(/^\[[Ii]ndex\][:：][ \t]*/, "", v)
      sub(/[ \t\r]+$/, "", v)
      if (v != "") print v
    }
  '
}

say "检查 $COOP_ROOT"

if [[ ! -d "$COOP_ROOT" ]]; then
  say "还没有协作块目录，跳过。"
  exit 0
fi

while IFS= read -r row; do
  [[ -z "$row" ]] && continue
  IFS="$COOP_SEP" read -r file idx valid author title _ <<<"$row"
  blocks=$(( blocks + 1 ))
  where="[INDEX ${idx:-无}] $file"
  [[ -n "$author" ]] || fail "$where: 缺 [AUTHOR]"
  [[ -n "$title" ]] || fail "$where: 缺 [TITLE]"
  case "$valid" in
    true|false) ;;
    "") fail "$where: 缺 [VALID]" ;;
    *)  fail "$where: [VALID] 只能是 true 或 false，实际是 '$valid'" ;;
  esac
  if [[ -z "$idx" ]]; then
    fail "$where: 缺 [INDEX]"
  elif [[ ! "$idx" =~ ^[1-9][0-9]*$ ]]; then
    fail "$where: [INDEX] 必须是没有前导 0 的正整数，实际是 '$idx'"
  elif (( ${#idx} > 9 )); then
    fail "$where: [INDEX] 超过 9 位，实际是 '$idx'"
  fi
  if [[ -n "$author" ]] && ! coop_is_ai "$author"; then
    fail "$where: [AUTHOR] 必须是全小写且以 agent 结尾，例如 cursor-agent，实际是 '$author'"
  fi
done < <(coop_scan_rows)

# 编号重复
declare -A seen=()
while IFS= read -r row; do
  [[ -z "$row" ]] && continue
  IFS="$COOP_SEP" read -r file idx _v _a _t <<<"$row"
  [[ "$idx" =~ ^[0-9]+$ ]] || continue
  if [[ -n "${seen[$idx]:-}" ]]; then
    fail "编号 $idx 重复：$file 和 ${seen[$idx]}"
  else
    seen[$idx]="$file"
  fi
done < <(coop_scan_rows)

# 块正文和核心字段。有效的块必须写清要达到的效果和验收标准；有明确不做的事也写具体。
while IFS= read -r -d '' f; do
  rel="${f#"$COOP_ROOT"/}"
  if coop_is_ignored "$rel"; then
    continue
  fi
  # 字段名必须是约定的全大写名字。[Index]、[Open]、[TOUCH]、[STATE]、[GITBRANCH]、[OUT]、[ACCEPT]、[OPEN] 一律拒绝。
  while IFS= read -r bad; do
    [[ -z "$bad" ]] && continue
    fail "$rel: 字段名无效或不是全大写，实际是 $bad"
  done < <(awk '
    NR == 1 { sub(/^\xef\xbb\xbf/, "") }
    /^[ \t]*(```|~~~)/ { fence = !fence; next }
    fence { next }
    /^\[[A-Za-z]+\][:：]/ {
      close_at = index($0, "]")
      name = substr($0, 2, close_at - 2)
      if (name !~ /^(INDEX|VALID|AUTHOR|TITLE|COMMENTS)$/)
        print "[" name "]"
    }
  ' "$f")
  while IFS="$COOP_SEP" read -r idx valid has_comments todo; do
    [[ -n "$idx" ]] || continue
    where="$rel: 编号 $idx"
    if (( todo )); then
      fail "$where: 还有 TODO 占位符，换成这条需求自己的内容"
    fi
    if [[ "$valid" == "true" ]]; then
      (( has_comments )) || fail "$where: 缺 [COMMENTS] 正文，写清要达到的效果和验收标准；有明确不做的事也写具体"
    fi
  done < <(awk -v sep="$COOP_SEP" -v file="$rel" '
    function add(name, text) {
      if (name == "COMMENTS") comments = comments text
    }
    function flush() {
      if (inblock && idx ~ /^[0-9]+$/) {
        printf "%s\n", \
          idx sep valid sep \
          (comments != "") sep todo
      }
      inblock = 0; idx = ""; valid = ""
      comments = ""
      todo = 0; lastrank = 0; cur = ""
    }
    NR == 1 { sub(/^\xef\xbb\xbf/, "") }
    /^[ \t]*(```|~~~)/ { fence = !fence; next }
    fence { next }
    /^\[[A-Z]+\]:/ || /^\[[A-Z]+\]：/ {
      close_at = index($0, "]")
      name = substr($0, 2, close_at - 2)
      rank = 0
      if      (name == "INDEX")     rank = 1
      else if (name == "VALID")     rank = 2
      else if (name == "AUTHOR")    rank = 3
      else if (name == "TITLE")     rank = 4
      else if (name == "COMMENTS")  rank = 5
      else next
      value = substr($0, close_at + 1)
      sub(/^[ \t]*/, "", value); sub(/^:/, "", value); sub(/^：/, "", value)
      sub(/^[ \t]*/, "", value); sub(/\r$/, "", value)
      if (inblock && rank <= lastrank) flush()
      inblock = 1; lastrank = rank; cur = name
      if (value ~ /TODO:/) todo = 1
      if (name == "INDEX") idx = value
      else if (name == "VALID") valid = value
      else if (value != "") add(name, value)
      next
    }
    {
      line = $0; sub(/\r$/, "", line)
      if (inblock && cur != "" && line ~ /^[ \t]+[^ \t]/) {
        if (line ~ /TODO:/) todo = 1
        add(cur, line)
      } else if (line ~ /^[ \t]*$/) {
        cur = ""
      } else {
        cur = ""
      }
    }
    END { flush() }
  ' "$f")
done < <(find "$COOP_ROOT" -type f \( -name '*.md' -o -name '*.markdown' \) -print0)


# 已经进过 git 的编号，工作区里必须还在
if git rev-parse --verify HEAD >/dev/null 2>&1; then
  while IFS= read -r path; do
    [[ -z "$path" ]] && continue
    rel="${path#coop-ledger/}"
    # 以 _ 开头的文件本来就不算协作块，不能拿它们的编号要求工作区保留。
    if coop_is_ignored "$rel"; then
      continue
    fi
    while IFS= read -r old; do
      [[ -z "$old" ]] && continue
      if [[ -z "${seen[$old]:-}" ]]; then
        fail "编号 $old 从 $path 消失了。协作块不能删除，只能把 [VALID] 改成 false"
      fi
    done < <(git show "HEAD:$path" 2>/dev/null | extract_indexes || true)
  done < <(git ls-tree -r --name-only HEAD -- coop-ledger 2>/dev/null || true)
fi

if (( errors > 0 )); then
  printf '发现 %s 个问题。\n' "$errors"
  exit 1
fi
say "通过：$blocks 个协作块，格式正确，没有块被删除。"
exit 0
