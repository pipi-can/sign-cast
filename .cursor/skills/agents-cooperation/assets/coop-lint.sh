#!/usr/bin/env bash
# @brief: 检查协作块格式，并拒绝删除块。废弃只能把 [VALID] 改成 false。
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
  IFS="$COOP_SEP" read -r file idx valid state author title branch _ <<<"$row"
  blocks=$(( blocks + 1 ))
  where="[INDEX ${idx:-无}] $file"
  [[ -n "$author" ]] || fail "$where: 缺 [AUTHOR]"
  [[ -n "$title" ]] || fail "$where: 缺 [TITLE]"
  [[ -n "$branch" ]] || fail "$where: 缺 [GITBRANCH]，还没有分支时写 null"
  case "$valid" in
    true|false) ;;
    "") fail "$where: 缺 [VALID]" ;;
    *)  fail "$where: [VALID] 只能是 true 或 false，实际是 '$valid'" ;;
  esac
  case "$state" in
    open|done|cancelled) ;;
    "") fail "$where: 缺 [STATE]，补 open、done 或 cancelled" ;;
    *)  fail "$where: [STATE] 只能是 open、done 或 cancelled，实际是 '$state'" ;;
  esac
  if [[ "$valid" == "true" && "$state" == "cancelled" ]]; then
    fail "$where: [VALID]=true 时 [STATE] 不能是 cancelled"
  fi
  if [[ "$valid" == "false" && -n "$state" && "$state" != "cancelled" ]]; then
    fail "$where: [VALID]=false 时 [STATE] 必须是 cancelled"
  fi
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
  if [[ -n "$branch" && "$branch" != "null" && "$branch" =~ [[:space:]] ]]; then
    fail "$where: [GITBRANCH] 不能含空格：'$branch'"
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

# 块正文和核心字段。open 的块必须交代清楚：做什么、不做什么、怎么验收、还有没有疑问。
while IFS= read -r -d '' f; do
  rel="${f#"$COOP_ROOT"/}"
  if coop_is_ignored "$rel"; then
    continue
  fi
  # 字段名必须是约定的全大写名字。[Index]、[Open]、[TOUCH] 一律拒绝。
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
      if (name !~ /^(INDEX|VALID|STATE|AUTHOR|TITLE|GITBRANCH|COMMENTS|OUT|ACCEPT|OPEN)$/)
        print "[" name "]"
    }
  ' "$f")
  while IFS="$COOP_SEP" read -r idx valid state has_comments outval acceptval has_open openval todo; do
    [[ -n "$idx" ]] || continue
    where="$rel: 编号 $idx"
    if (( todo )); then
      fail "$where: 还有 TODO 占位符，换成这条需求自己的内容"
    fi
    if [[ "$valid" == "true" && ( -z "$state" || "$state" == "open" ) ]]; then
      (( has_comments )) || fail "$where: 缺 [COMMENTS] 正文"
      # [OUT] 必须写具体不做的事；只写“无”等于没交代范围。
      outtrim="${outval#"${outval%%[![:space:]]*}"}"
      outtrim="${outtrim%"${outtrim##*[![:space:]]}"}"
      if [[ -z "$outtrim" ]]; then
        fail "$where: 缺 [OUT]，写清这次明确不做什么，至少一条"
      elif [[ "$outtrim" == "无" ]]; then
        fail "$where: [OUT] 不能只写 无，要写具体不做的事"
      fi
      # [ACCEPT] 必须能按 GIVEN/WHEN/THEN 验证，不能只写一句空话。
      if [[ -z "$acceptval" ]]; then
        fail "$where: 缺 [ACCEPT]，写清做成什么样算完成，至少一条 GIVEN/WHEN/THEN"
      else
        accept_upper="${acceptval^^}"
        if [[ "$accept_upper" != *GIVEN* || "$accept_upper" != *WHEN* || "$accept_upper" != *THEN* ]]; then
          fail "$where: [ACCEPT] 必须用 GIVEN/WHEN/THEN，实际是 '$acceptval'"
        fi
      fi
      (( has_open ))     || fail "$where: 缺 [OPEN]，没有待定问题就写 none"
      # 续行会带上缩进，先去掉空白再判断是不是 none。
      openval="$(coop_trim "$openval")"
      case "$openval" in
        none) ;;
        "") ;;
        *)
          # 块可以先提交，方便交接；但提交说明检查会拒绝引用它的代码提交。
          (( quiet )) || printf '  ! %s: [OPEN] 还没解决：%s\n' "$where" "$openval"
          ;;
      esac
    fi
  done < <(awk -v sep="$COOP_SEP" -v file="$rel" '
    function add(name, text) {
      if (name == "COMMENTS") comments = comments text
      else if (name == "OUT") out = out text
      else if (name == "ACCEPT") accept = accept text
      else if (name == "OPEN") openval = openval text
    }
    function flush() {
      if (inblock && idx ~ /^[0-9]+$/) {
        printf "%s\n", \
          idx sep valid sep state sep \
          (comments != "") sep out sep accept sep \
          (openval != "") sep openval sep todo
      }
      inblock = 0; idx = ""; valid = ""; state = ""
      comments = ""; out = ""; accept = ""; openval = ""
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
      else if (name == "STATE")     rank = 3
      else if (name == "AUTHOR")    rank = 4
      else if (name == "TITLE")     rank = 5
      else if (name == "GITBRANCH") rank = 6
      else if (name == "COMMENTS")  rank = 7
      else if (name == "OUT")       rank = 8
      else if (name == "ACCEPT")    rank = 9
      else if (name == "OPEN")      rank = 10
      else next
      value = substr($0, close_at + 1)
      sub(/^[ \t]*/, "", value); sub(/^:/, "", value); sub(/^：/, "", value)
      sub(/^[ \t]*/, "", value); sub(/\r$/, "", value)
      if (inblock && rank <= lastrank) flush()
      inblock = 1; lastrank = rank; cur = name
      if (value ~ /TODO:/) todo = 1
      if (name == "INDEX") idx = value
      else if (name == "VALID") valid = value
      else if (name == "STATE") state = value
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
