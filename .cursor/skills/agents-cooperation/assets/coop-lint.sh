#!/usr/bin/env bash
# @brief: 检查协作块格式，并拒绝删除块。废弃只能把 [Valid] 改成 false。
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

# @brief: 从一段块文本里抽出所有 [Index] 编号。
# @param: 标准输入为文件内容
# @retval: 标准输出每行一个编号
extract_indexes() {
  awk '
    NR == 1 { sub(/^\xef\xbb\xbf/, "") }
    /^[ \t]*(```|~~~)/ { fence = !fence; next }
    fence { next }
    /^\[[Ii]ndex\][:：]/ {
      v = $0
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
  IFS="$COOP_SEP" read -r file idx valid state author title branch _ <<<"$row"
  blocks=$(( blocks + 1 ))
  where="[Index ${idx:-无}] $file"
  [[ -n "$author" ]] || fail "$where: 缺 [Author]"
  [[ -n "$title" ]] || fail "$where: 缺 [Title]"
  [[ -n "$branch" ]] || fail "$where: 缺 [GitBranch]，还没有分支时写 null"
  case "$valid" in
    true|false) ;;
    "") fail "$where: 缺 [Valid]" ;;
    *)  fail "$where: [Valid] 只能是 true 或 false，实际是 '$valid'" ;;
  esac
  case "$state" in
    open|done|cancelled) ;;
    "") fail "$where: 缺 [State]，补 open、done 或 cancelled" ;;
    *)  fail "$where: [State] 只能是 open、done 或 cancelled，实际是 '$state'" ;;
  esac
  if [[ "$valid" == "true" && "$state" == "cancelled" ]]; then
    fail "$where: [Valid]=true 时 [State] 不能是 cancelled"
  fi
  if [[ "$valid" == "false" && -n "$state" && "$state" != "cancelled" ]]; then
    fail "$where: [Valid]=false 时 [State] 必须是 cancelled"
  fi
  if [[ -z "$idx" ]]; then
    fail "$where: 缺 [Index]"
  elif [[ ! "$idx" =~ ^[1-9][0-9]*$ ]]; then
    fail "$where: [Index] 必须是没有前导 0 的正整数，实际是 '$idx'"
  elif (( ${#idx} > 9 )); then
    fail "$where: [Index] 超过 9 位，实际是 '$idx'"
  fi
  if [[ -n "$author" ]] && ! coop_is_ai "$author"; then
    fail "$where: [Author] 必须是全小写且以 agent 结尾，例如 cursor-agent，实际是 '$author'"
  fi
  if [[ -n "$branch" && "$branch" != "null" && "$branch" =~ [[:space:]] ]]; then
    fail "$where: [GitBranch] 不能含空格：'$branch'"
  fi
done < <(coop_scan_rows)

# 编号重复
declare -A seen=()
while IFS= read -r row; do
  [[ -z "$row" ]] && continue
  IFS="$COOP_SEP" read -r file idx _v _s _a _t _b <<<"$row"
  [[ "$idx" =~ ^[0-9]+$ ]] || continue
  if [[ -n "${seen[$idx]:-}" ]]; then
    fail "编号 $idx 重复：$file 和 ${seen[$idx]}"
  else
    seen[$idx]="$file"
  fi
done < <(coop_scan_rows)

# 没有效果正文的块不能当作需求。占位符算有正文，留给下面的检查去拦。
while IFS= read -r -d '' f; do
  rel="${f#"$COOP_ROOT"/}"
  if coop_is_ignored "$rel"; then
    continue
  fi
  while IFS= read -r missing; do
    [[ -z "$missing" ]] && continue
    fail "$rel: 编号 $missing 没有 [Comments] 正文"
  done < <(awk '
    function flush() {
      if (open && idx ~ /^[0-9]+$/ && (!saw || !body)) print idx
      open = 0; idx = ""; saw = 0; body = 0; lastrank = 0
    }
    NR == 1 { sub(/^\xef\xbb\xbf/, "") }
    /^[ \t]*(```|~~~)/ { fence = !fence; next }
    fence { next }
    /^\[[A-Za-z]+\]:/ || /^\[[A-Za-z]+\]：/ {
      close_at = index($0, "]")
      name = tolower(substr($0, 2, close_at - 2))
      value = substr($0, close_at + 1)
      sub(/^[ \t]*/, "", value)
      sub(/^:/, "", value)
      sub(/^：/, "", value)
      sub(/^[ \t]*/, "", value)
      sub(/\r$/, "", value)
      rank = 0
      if      (name == "index")     rank = 1
      else if (name == "valid")     rank = 2
      else if (name == "state")     rank = 3
      else if (name == "author")    rank = 4
      else if (name == "title")     rank = 5
      else if (name == "gitbranch") rank = 6
      else if (name == "comments")  rank = 7
      else next
      if (open && rank <= lastrank) flush()
      open = 1; lastrank = rank
      if (name == "index") idx = value
      if (name == "comments") {
        saw = 1
        if (value ~ /[^ \t]/) body = 1
      }
      next
    }
    {
      if (open && saw) {
        line = $0
        sub(/\r$/, "", line)
        if (line ~ /[^ \t]/) body = 1
      }
    }
    END { flush() }
  ' "$f")
done < <(find "$COOP_ROOT" -type f \( -name '*.md' -o -name '*.markdown' \) -print0)

# 占位符还在，说明效果没写
while IFS= read -r -d '' f; do
  rel="${f#"$COOP_ROOT"/}"
  if coop_is_ignored "$rel"; then
    continue
  fi
  if grep -n -F "TODO: 换成这条需求要达到的效果" "$f" >/dev/null; then
    fail "$rel: [Comments] 还是占位符，换成这条需求自己的效果后再提交"
  fi
done < <(find "$COOP_ROOT" -type f \( -name '*.md' -o -name '*.markdown' \) -print0)

# 已经进过 git 的编号，工作区里必须还在
if git rev-parse --verify HEAD >/dev/null 2>&1; then
  while IFS= read -r path; do
    [[ -z "$path" ]] && continue
    rel="${path#agents-cooperation/}"
    # 以 _ 开头的文件本来就不算协作块，不能拿它们的编号要求工作区保留。
    if coop_is_ignored "$rel"; then
      continue
    fi
    while IFS= read -r old; do
      [[ -z "$old" ]] && continue
      if [[ -z "${seen[$old]:-}" ]]; then
        fail "编号 $old 从 $path 消失了。协作块不能删除，只能把 [Valid] 改成 false"
      fi
    done < <(git show "HEAD:$path" 2>/dev/null | extract_indexes || true)
  done < <(git ls-tree -r --name-only HEAD -- agents-cooperation 2>/dev/null || true)
fi

if (( errors > 0 )); then
  printf '发现 %s 个问题。\n' "$errors"
  exit 1
fi
say "通过：$blocks 个协作块，格式正确，没有块被删除。"
exit 0
