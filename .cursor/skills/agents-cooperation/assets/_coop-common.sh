#!/usr/bin/env bash
# @brief: 各协作块脚本共用的解析。不要直接执行。
#         协作块固定在仓库根目录的 agents-cooperation/。
#         字段顺序：Index < Valid < Author < Title < GitBranch < Comments。
#         没有 GitCommitIds。提交号用提交说明里的 Cooperate-block 去 git log 查。

# 不能用 TAB 当分隔符，空字段会被 bash 吃掉。
COOP_SEP=$'\x1f'

_coop_git_root="$(git rev-parse --show-toplevel 2>/dev/null)" || {
  printf '不在 git 仓库里，没法定位 agents-cooperation/。\n' >&2
  exit 1
}
COOP_ROOT="$_coop_git_root/agents-cooperation"
unset _coop_git_root
COOP_LOCK_DIR="${COOP_LOCK_DIR:-$COOP_ROOT/.index.lock.d}"

# @brief: 以 _ 开头的路径不是协作块，跳过。
# @param: $1 相对 agents-cooperation/ 的路径
# @retval: 0 要跳过，1 要解析
coop_is_ignored() {
  case "$1" in
    _*|*/_*) return 0 ;;
    *)       return 1 ;;
  esac
}

# @brief: 扫出所有块，一行一块。不读 [Comments] 正文，避免废弃块占上下文。
#         列顺序：文件、Index、Valid、Author、Title、GitBranch
# @retval: 标准输出，每行用 COOP_SEP 分隔；目录不存在时什么都不输出
coop_scan_rows() {
  local f rel
  [[ -d "$COOP_ROOT" ]] || return 0
  while IFS= read -r -d '' f; do
    rel="${f#"$COOP_ROOT"/}"
    coop_is_ignored "$rel" && continue
    awk -v file="$rel" -v sep="$COOP_SEP" '
      BEGIN {
        R["index"] = 1; R["valid"] = 2; R["author"] = 3; R["title"] = 4
        R["gitbranch"] = 5; R["comments"] = 6
      }
      function flush() {
        if (open) printf "%s%s%s%s%s%s%s%s%s%s%s\n", \
          file, sep, idx, sep, valid, sep, author, sep, title, sep, branch
        open = 0; idx = ""; valid = ""; author = ""; title = ""; branch = ""
        lastrank = 0
      }
      NR == 1 { sub(/^\xef\xbb\xbf/, "") }
      /^[ \t]*(```|~~~)/ { in_fence = !in_fence; next }
      in_fence { next }
      /^\[[A-Za-z]+\]:/ || /^\[[A-Za-z]+\]：/ {
        close_at = index($0, "]")
        name = tolower(substr($0, 2, close_at - 2))
        if (!(name in R)) next
        value = substr($0, close_at + 1)
        sub(/^[ \t]*/, "", value)
        sub(/^:/, "", value)
        sub(/^：/, "", value)
        sub(/^[ \t]*/, "", value)
        sub(/\r$/, "", value)
        if (open && R[name] <= lastrank) flush()
        open = 1; lastrank = R[name]
        if      (name == "index")     idx = value
        else if (name == "valid")     valid = value
        else if (name == "author")    author = value
        else if (name == "title")     title = value
        else if (name == "gitbranch") branch = value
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
    IFS="$COOP_SEP" read -r _f idx _v _a _t _b <<<"$row"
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
# @retval: 标准输出相对 agents-cooperation/ 的路径；找不到则退出码 1
coop_find_block_file() {
  local want="$1" row file idx found=""
  while IFS= read -r row; do
    [[ -z "$row" ]] && continue
    IFS="$COOP_SEP" read -r file idx _v _a _t _b <<<"$row"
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
