#!/usr/bin/env bash
# @brief: 各协作块脚本共用的解析。不要直接执行。
#         协作块固定在仓库根目录的 coop-ledger/，避免和技能目录 agents-cooperation 撞名。
#         字段名必须全大写，顺序：INDEX < VALID < STATE < AUTHOR < TITLE < GITBRANCH
#                   < COMMENTS < OUT < ACCEPT < OPEN。
#         没有 GitCommitIds。提交号用提交说明里的 Cooperate-block 去 git log 查。

# 不能用 TAB 当分隔符，空字段会被 bash 吃掉。
COOP_SEP=$'\x1f'

_coop_git_root="$(git rev-parse --show-toplevel 2>/dev/null)" || {
  printf '不在 git 仓库里，没法定位 coop-ledger/。\n' >&2
  exit 1
}
COOP_ROOT="$_coop_git_root/coop-ledger"
unset _coop_git_root
COOP_LOCK_DIR="${COOP_LOCK_DIR:-$COOP_ROOT/.index.lock.d}"

# @brief: 去掉字符串首尾空白。字段续行会把缩进拼进值里，比较 none 前必须先去掉。
# @param: $1 原始字符串，可空
# @retval: 标准输出去掉首尾空白后的字符串
coop_trim() {
  local s="${1-}"
  s="${s#"${s%%[![:space:]]*}"}"
  s="${s%"${s##*[![:space:]]}"}"
  printf '%s\n' "$s"
}

# @brief: 以 _ 开头的路径不是协作块，跳过。
# @param: $1 相对 coop-ledger/ 的路径
# @retval: 0 要跳过，1 要解析
coop_is_ignored() {
  case "$1" in
    _*|*/_*) return 0 ;;
    *)       return 1 ;;
  esac
}

# @brief: 扫出所有块，一行一块。不读 [COMMENTS] 正文，避免废弃块占上下文。
#         列顺序：文件、INDEX、VALID、STATE、AUTHOR、TITLE、GITBRANCH
#         字段名只认全大写，[Index] 这种写法直接忽略。文件清单不进协作块，改动看 git。
# @retval: 标准输出，每行用 COOP_SEP 分隔；目录不存在时什么都不输出
coop_scan_rows() {
  local f rel
  [[ -d "$COOP_ROOT" ]] || return 0
  while IFS= read -r -d '' f; do
    rel="${f#"$COOP_ROOT"/}"
    coop_is_ignored "$rel" && continue
    awk -v file="$rel" -v sep="$COOP_SEP" '
      BEGIN {
        R["INDEX"] = 1; R["VALID"] = 2; R["STATE"] = 3
        R["AUTHOR"] = 4; R["TITLE"] = 5; R["GITBRANCH"] = 6; R["COMMENTS"] = 7
        R["OUT"] = 8; R["ACCEPT"] = 9; R["OPEN"] = 10
      }
      function flush() {
        if (open) printf "%s%s%s%s%s%s%s%s%s%s%s%s%s\n", \
          file, sep, idx, sep, valid, sep, state, sep, author, sep, title, sep, branch
        open = 0; idx = ""; valid = ""; state = ""
        author = ""; title = ""; branch = ""; lastrank = 0
      }
      NR == 1 { sub(/^\xef\xbb\xbf/, "") }
      /^[ \t]*(```|~~~)/ { in_fence = !in_fence; next }
      in_fence { next }
      /^\[[A-Z]+\]:/ || /^\[[A-Z]+\]：/ {
        close_at = index($0, "]")
        name = substr($0, 2, close_at - 2)
        if (!(name in R)) next
        value = substr($0, close_at + 1)
        sub(/^[ \t]*/, "", value)
        sub(/^:/, "", value)
        sub(/^：/, "", value)
        sub(/^[ \t]*/, "", value)
        sub(/\r$/, "", value)
        if (open && R[name] <= lastrank) flush()
        open = 1; lastrank = R[name]
        if      (name == "INDEX")     idx = value
        else if (name == "VALID")     valid = value
        else if (name == "STATE")     state = value
        else if (name == "AUTHOR")    author = value
        else if (name == "TITLE")     title = value
        else if (name == "GITBRANCH") branch = value
        next
      }
      END { flush() }
    ' "$f"
  done < <(find "$COOP_ROOT" -type f \( -name '*.md' -o -name '*.markdown' \) -print0 | sort -z)
}

# @brief: 下一个纯数字编号，等于现有最大 Index 加一。废弃块的编号也占着，不复用。
# @retval: 标准输出一个整数
coop_next_index() {
  local row idx max=0 n
  while IFS= read -r row; do
    [[ -z "$row" ]] && continue
    IFS="$COOP_SEP" read -r _f idx _v _s _a _t _b <<<"$row"
    # 文件按文件名排序，编号不一定递增。较小的编号会让 (( )) 返回 1。
    # 这个比较必须放在 if 里：写在 && 的最后一项时，set -e 会把脚本直接退出。
    if [[ "$idx" =~ ^[0-9]+$ ]]; then
      if (( ${#idx} <= 9 )); then
        n=$((10#$idx))
        if (( n > max )); then max=$n; fi
      fi
    fi
  done < <(coop_scan_rows)
  echo $(( max + 1 ))
}

# @brief: 作者名是不是 agent 自己。必须全小写，并且以 agent 结尾。
# @param: $1 作者名，例如 cursor-agent、opencode-agent
# @retval: 0 符合，1 不符合
coop_is_ai() { [[ "$1" =~ ^[a-z0-9][a-z0-9._-]*agent$ ]]; }

# @brief: 这条块现在是否还需要继续做。Valid=true 且 State=open。
#         旧块缺 State 时按 open 处理，避免升级后突然看不见。
# @param: $1 Valid 值
# @param: $2 State 值
# @retval: 0 是，1 否
coop_is_active() { [[ "$1" == "true" && ( -z "${2:-}" || "$2" == "open" ) ]]; }

# @brief: 同一工作区里两个 agent 同时建块时，用目录锁把取号串起来。
# @retval: 0 拿到锁，1 超时
coop_lock() {
  local n=0
  mkdir -p "$COOP_ROOT"
  while ! mkdir "$COOP_LOCK_DIR" 2>/dev/null; do
    sleep 0.2
    n=$(( n + 1 ))
    if (( n > 50 )); then
      printf '取编号锁超时：%s\n' "$COOP_LOCK_DIR" >&2
      return 1
    fi
  done
}

# @brief: 放开 coop_lock 拿到的目录锁。
coop_unlock() { rmdir "$COOP_LOCK_DIR" 2>/dev/null || true; }

# @brief: 按编号找到所在文件。废弃块也能定位到，供改 Valid，但不代表可以读正文。
# @param: $1 编号
# @retval: 标准输出相对 coop-ledger/ 的路径；找不到则退出码 1
coop_find_block_file() {
  local want="$1" row file idx found=""
  while IFS= read -r row; do
    [[ -z "$row" ]] && continue
    IFS="$COOP_SEP" read -r file idx _v _s _a _t _b <<<"$row"
    [[ "$idx" == "$want" ]] || continue
    if [[ -n "$found" ]]; then
      printf '编号 %s 出现了多次：%s 和 %s\n' "$want" "$found" "$file" >&2
      return 1
    fi
    found="$file"
  done < <(coop_scan_rows)
  [[ -n "$found" ]] || { printf '没有编号 %s 的协作块。\n' "$want" >&2; return 1; }
  printf '%s\n' "$found"
}

# @brief: 读取指定编号那一块自己的 [OPEN] 值。
#         一个文件可以有多块，所以必须按编号定位，不能读文件里出现的第一个 [OPEN]。
#         字段名只认全大写的 [INDEX] 和 [OPEN]。
# @param: $1 编号，来自提交说明里的 Cooperate-block
# @retval: 标准输出该块的 [OPEN] 正文，没有这个字段时输出空行；找不到块则返回 1
coop_block_open() {
  local want="$1" file openval
  file="$(coop_find_block_file "$want")" || return 1
  # 先按编号取出原文，再去掉续行缩进，避免把“  none”误判成未决问题。
  openval="$(awk -v want="$want" '
    # 从 [INDEX] 行取出编号，去掉空白和 CR。
    function idval(line, v) {
      v = line
      sub(/^\[INDEX\][:：][ \t]*/, "", v)
      sub(/[ \t\r]+$/, "", v)
      return v
    }
    NR == 1 { sub(/^\xef\xbb\xbf/, "") }
    /^[ \t]*(```|~~~)/ { fence = !fence; next }
    fence { next }
    /^\[INDEX\][:：]/ {
      inblock = (idval($0) == want)
      inopen = 0
      next
    }
    inblock && /^\[OPEN\][:：]/ {
      v = $0
      sub(/^\[OPEN\][:：][ \t]*/, "", v)
      sub(/[ \t\r]+$/, "", v)
      openval = v
      inopen = 1
      found = 1
      next
    }
    # 续行缩进两个空格，拼回同一条 [OPEN]。
    inblock && inopen && /^[ \t]+[^ \t]/ {
      line = $0
      sub(/\r$/, "", line)
      openval = openval line
      next
    }
    { inopen = 0 }
    END { if (found) print openval }
  ' "$COOP_ROOT/$file")"
  coop_trim "$openval"
}

# @brief: 读取一条块当前的 Valid 和 State。一行一块，方便 close/cancel 判断。
# @param: $1 编号
# @retval: 标准输出 "Valid<TAB>State"；找不到返回 1
coop_block_flags() {
  local want="$1" row file idx valid state found=0
  while IFS= read -r row; do
    [[ -z "$row" ]] && continue
    IFS="$COOP_SEP" read -r file idx valid state _a _t _b <<<"$row"
    [[ "$idx" == "$want" ]] || continue
    printf '%s\t%s\n' "$valid" "$state"
    found=1
  done < <(coop_scan_rows)
  (( found ))
}

# @brief: 列出引用某块的全部提交，从早到晚。一行一笔：完整 hash<TAB>标题。
#         行尾锚死，避免编号 3 把 30 也搜出来。
# @param: $1 编号
# @retval: 0 已列出（可能为空）；2 编号不是纯数字
coop_commit_rows() {
  local id="$1" pattern
  [[ "$id" =~ ^[0-9]+$ ]] || return 2
  git rev-parse --verify HEAD >/dev/null 2>&1 || return 0
  pattern='^Cooperate-block: '"$id"'[[:space:]]*$'
  git log --all --reverse --extended-regexp --grep="$pattern" --format='%H%x09%s'
}
