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

# 块正文和核心字段。open 的块必须交代清楚：做什么、不做什么、怎么验收、还有没有疑问。
# [Touch] 可选：写了就校验路径，不写不拦。
while IFS= read -r -d '' f; do
  rel="${f#"$COOP_ROOT"/}"
  if coop_is_ignored "$rel"; then
    continue
  fi
  while IFS="$COOP_SEP" read -r idx valid state has_comments has_out has_accept has_touch touchval has_open openval todo; do
    [[ -n "$idx" ]] || continue
    where="$rel: 编号 $idx"
    if (( todo )); then
      fail "$where: 还有 TODO 占位符，换成这条需求自己的内容"
    fi
    if [[ "$valid" == "true" && ( -z "$state" || "$state" == "open" ) ]]; then
      (( has_comments )) || fail "$where: 缺 [Comments] 正文"
      (( has_out ))      || fail "$where: 缺 [Out]，写清这次明确不做什么；确实没有就写 无"
      (( has_accept ))   || fail "$where: 缺 [Accept]，写清做成什么样算完成，至少一条 GIVEN/WHEN/THEN"
      (( has_open ))     || fail "$where: 缺 [Open]，没有待定问题就写 none"
      case "$openval" in
        none|无) ;;
        "") ;;
        *)
          # 块可以先提交，方便交接；但 commit-msg 会拒绝引用它的代码提交。
          (( quiet )) || printf '  ! %s: [Open] 还没解决：%s\n' "$where" "$openval"
          ;;
      esac
      # [Touch] 是允许改的文件清单，必须是仓库内的相对路径。
      if (( has_touch )); then
        _touch_items="${touchval//，/,}"
        IFS=',' read -r -a _items <<<"$_touch_items"
        for _item in "${_items[@]}"; do
          _item="${_item#"${_item%%[![:space:]]*}"}"
          _item="${_item%"${_item##*[![:space:]]}"}"
          [[ -n "$_item" ]] || { fail "$where: [Touch] 里有空项，检查逗号"; continue; }
          if [[ "$_item" == /* || "$_item" == *..* ]]; then
            fail "$where: [Touch] 必须是仓库内的相对路径，不能是绝对路径或含 ..：'$_item'"
          fi
        done
      fi
    fi
  done < <(awk -v sep="$COOP_SEP" -v file="$rel" '
    function add(name, text) {
      if (name == "comments") comments = comments text
      else if (name == "out") out = out text
      else if (name == "accept") accept = accept text
      else if (name == "touch") touch = touch text
      else if (name == "open") openval = openval text
    }
    function flush() {
      if (inblock && idx ~ /^[0-9]+$/) {
        printf "%s\n", \
          idx sep valid sep state sep \
          (comments != "") sep (out != "") sep (accept != "") sep \
          (touch != "") sep touch sep (openval != "") sep openval sep todo
      }
      inblock = 0; idx = ""; valid = ""; state = ""
      comments = ""; out = ""; accept = ""; touch = ""; openval = ""
      todo = 0; lastrank = 0; cur = ""
    }
    NR == 1 { sub(/^\xef\xbb\xbf/, "") }
    /^[ \t]*(```|~~~)/ { fence = !fence; next }
    fence { next }
    /^\[[A-Za-z]+\]:/ || /^\[[A-Za-z]+\]：/ {
      close_at = index($0, "]")
      name = tolower(substr($0, 2, close_at - 2))
      rank = 0
      if      (name == "index")     rank = 1
      else if (name == "valid")     rank = 2
      else if (name == "state")     rank = 3
      else if (name == "author")    rank = 4
      else if (name == "title")     rank = 5
      else if (name == "gitbranch") rank = 6
      else if (name == "comments")  rank = 7
      else if (name == "out")       rank = 8
      else if (name == "accept")    rank = 9
      else if (name == "touch")     rank = 10
      else if (name == "open")      rank = 11
      else next
      value = substr($0, close_at + 1)
      sub(/^[ \t]*/, "", value); sub(/^:/, "", value); sub(/^：/, "", value)
      sub(/^[ \t]*/, "", value); sub(/\r$/, "", value)
      if (inblock && rank <= lastrank) flush()
      inblock = 1; lastrank = rank; cur = name
      if (value ~ /TODO:/) todo = 1
      if (name == "index") idx = value
      else if (name == "valid") valid = value
      else if (name == "state") state = value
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
