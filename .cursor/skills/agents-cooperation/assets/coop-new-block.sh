#!/usr/bin/env bash
# @brief: 追加一个新协作块（State 固定为 open）。只创建，不改已有块。编号自动加一。
# @param: -f  主题短名，不含 .md，例如 search。文件写到 agents-cooperation/<主题>.md
#         主题跟着当前仓库走，不固定成某个工程的目录名
# @param: -t  需求标题。写这条需求自己的标题，不要照抄技能里的参考样例
# @param: -a  作者，必须是 agent 自己，例如 cursor-agent、opencode-agent
# @param: -d  可选。指定后写到 agents-cooperation/<主题>/<文档>.md
# @retval: 0 已追加；2 参数不对

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,8p' "$0"
  exit 0
fi

set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/_coop-common.sh"

folder=""
title=""
doc=""
author="${COOP_AUTHOR:-}"

while (( $# > 0 )); do
  case "$1" in
    -f) folder="${2:?}"; shift 2 ;;
    -t) title="${2:?}";  shift 2 ;;
    -a) author="${2:?}"; shift 2 ;;
    -d) doc="${2:?}";    shift 2 ;;
    -h|--help) sed -n '2,8p' "$0"; exit 0 ;;
    *) printf '未知参数: %s\n' "$1" >&2; exit 2 ;;
  esac
done

[[ -n "$folder" ]] || { echo "必须给 -f，主题短名，例如 search" >&2; exit 2; }
[[ -n "$title"  ]] || { echo "必须给 -t，写这条需求自己的标题" >&2; exit 2; }
[[ -n "$author" ]] || { echo "必须给 -a。Cursor 用 cursor-agent，OpenCode 用 opencode-agent" >&2; exit 2; }
coop_is_ai "$author" || { printf '作者 %s 必须是全小写，并且以 agent 结尾，例如 cursor-agent。\n' "$author" >&2; exit 2; }
# 标题写进 [Title] 那一行。夹进换行会把文件拆成假的字段。
if [[ "$title" == *$'\n'* || "$title" == *$'\r'* ]]; then
  echo "标题不能包含换行。" >&2
  exit 2
fi

# @brief: 主题名和文档名只能是一段普通文件名，不能是路径。
# @param: $1 名字
# @param: $2 这个名字在报错里怎么称呼
# @retval: 不符合时直接退出 2
validate_stem() {
  local s="$1" what="$2" lower
  [[ "$s" =~ ^[A-Za-z0-9_-]+$ ]] || {
    printf '%s 只能包含字母、数字、下划线和短横线，不能带点或路径：%s\n' "$what" "$s" >&2
    exit 2
  }
  lower="${s,,}"
  case "$lower" in
    con|prn|aux|nul|com[1-9]|lpt[1-9])
      printf '%s 是 Windows 保留名，不能用作文件名：%s\n' "$what" "$s" >&2
      exit 2
      ;;
  esac
}

validate_stem "$folder" "主题名"
if [[ -n "$doc" ]]; then
  doc="${doc%.md}"
  validate_stem "$doc" "文档名"
  doc="${doc}.md"
fi

if [[ -n "$doc" ]]; then
  dir="$COOP_ROOT/$folder"
  file="$dir/$doc"
else
  dir="$COOP_ROOT"
  file="$COOP_ROOT/$folder.md"
fi

branch="$(git rev-parse --abbrev-ref HEAD 2>/dev/null || true)"
[[ -n "$branch" && "$branch" != "HEAD" ]] || branch="null"

coop_lock || exit 1
trap 'coop_unlock' EXIT
idx="$(coop_next_index)"
mkdir -p "$dir"

if [[ ! -f "$file" ]]; then
  printf '<!-- 真实需求写在下面。技能文档里的块是参考样例，不要照抄。块只能把 [Valid] 改成 false，不能删除。 -->\n' > "$file"
fi

{
  printf '\n[Index]: %s\n' "$idx"
  printf '[Valid]: true\n'
  printf '[State]: open\n'
  printf '[Author]: %s\n' "$author"
  printf '[Title]: %s\n' "$title"
  printf '[GitBranch]: %s\n' "$branch"
  printf '[Comments]:\n'
  printf '  TODO: 换成这条需求要达到的效果。不要写实现步骤，不要照抄参考样例。\n'
  printf '[Out]:\n'
  printf '  TODO: 写这次明确不做什么。至少一条；确实没有就写 无。\n'
  printf '[Accept]:\n'
  printf '  TODO: 写做成什么样算完成，用 GIVEN/WHEN/THEN。至少一条。\n'
  printf '[Touch]:\n'
  printf '[Open]: TODO: 还没定、会影响实现的问题。没有就写 none。\n'
} >> "$file"

printf '已新建协作块 #%s\n' "$idx"
printf '  文件: %s\n' "$file"
printf '  作者: %s\n' "$author"
printf '下一步：把 [Comments]、[Out]、[Accept]、[Open] 的占位符换掉，再写代码。\n'
printf '  [Touch] 可选；需要限制改动范围时再填。\n'
printf '  [Open] 不是 none 时不要开工，先把问题问清楚。\n'
printf '完成后运行 coop-close.sh %s 把 [State] 改成 done。\n' "$idx"
printf '提交第一行用 feat 或 fix，正文写思路，末尾写 Cooperate-block: %s\n' "$idx"
