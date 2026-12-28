#!/usr/bin/env bash
# @brief: 各协作块脚本共用的解析。不要直接执行。
#         协作块固定在仓库根目录的 coop-ledger/，避免和技能目录 agents-cooperation 撞名。
#         字段名必须全大写，顺序：INDEX < VALID < AUTHOR < TITLE < COMMENTS。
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

# @brief: 以 _ 开头的路径不是协作块，跳过。
# @param: $1 相对 coop-ledger/ 的路径
# @retval: 0 要跳过，1 要解析
coop_is_ignored() {
  case "$1" in
    _*|*/_*) return 0 ;;
    *)       return 1 ;;
  esac
}

# @brief: 扫出所有块，一行一块。不读 [COMMENTS] 正文，避免已取消块占上下文。
#         列顺序：文件、INDEX、VALID、AUTHOR、TITLE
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
        R["INDEX"] = 1; R["VALID"] = 2; R["AUTHOR"] = 3; R["TITLE"] = 4
        R["COMMENTS"] = 5
      }
      function flush() {
        if (open) printf "%s%s%s%s%s%s%s%s%s\n", \
          file, sep, idx, sep, valid, sep, author, sep, title
        open = 0; idx = ""; valid = ""; author = ""; title = ""; lastrank = 0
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
        else if (name == "AUTHOR")    author = value
        else if (name == "TITLE")     title = value
        next
      }
      END { flush() }
    ' "$f"
  done < <(find "$COOP_ROOT" -type f \( -name '*.md' -o -name '*.markdown' \) -print0 | sort -z)
}

# @brief: 下一个纯数字编号，等于现有最大 Index 加一。已取消块的编号也占着，不复用。
# @retval: 标准输出一个整数
coop_next_index() {
  local row idx max=0 n
  while IFS= read -r row; do
    [[ -z "$row" ]] && continue
    IFS="$COOP_SEP" read -r _f idx _v _a _t <<<"$row"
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

# @brief: 这条块是否是有效需求。只看 [VALID]: true；false 表示已取消。
# @param: $1 Valid 值
# @retval: 0 是有效块，1 否
coop_is_valid() { [[ "$1" == "true" ]]; }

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

# @brief: 按编号找到所在文件。已取消块也能定位到，供改 Valid，但不代表可以读正文。
# @param: $1 编号
# @retval: 标准输出相对 coop-ledger/ 的路径；找不到则退出码 1
coop_find_block_file() {
  local want="$1" row file idx found=""
  while IFS= read -r row; do
    [[ -z "$row" ]] && continue
    IFS="$COOP_SEP" read -r file idx _v _a _t <<<"$row"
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

# @brief: 读取一条块当前的 Valid 值。
# @param: $1 编号
# @retval: 标准输出 Valid；找不到返回 1
coop_block_valid() {
  local want="$1" row file idx valid _a _t found=0
  while IFS= read -r row; do
    [[ -z "$row" ]] && continue
    IFS="$COOP_SEP" read -r file idx valid _a _t <<<"$row"
    [[ "$idx" == "$want" ]] || continue
    printf '%s\n' "$valid"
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
