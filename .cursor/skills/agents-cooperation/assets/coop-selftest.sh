#!/usr/bin/env bash
# @brief: 在临时 git 仓库里跑协作块脚本的回归测试。不会碰当前仓库。
# @param: 无
# @retval: 0 全部通过；1 有失败

# 帮助信息要能在仓库外打印，所以先于 source。source 会因为不在仓库里退出。
if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
  sed -n '2,4p' "$0"
  exit 0
fi

set -euo pipefail

ASSETS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/coop-selftest.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

pass=0
fail=0
ok()  { pass=$(( pass + 1 )); printf '  ok   %s\n' "$1"; }
bad() { fail=$(( fail + 1 )); printf '  FAIL %s\n' "$1"; }

assert_contains() {
  if grep -Fq -- "$2" "$1"; then ok "$3"; else bad "$3（没找到：$2）"; fi
}

assert_not_contains() {
  if grep -Fq -- "$2" "$1"; then bad "$3（不该出现：$2）"; else ok "$3"; fi
}

run_ok() {
  local desc="$1" rc=0
  shift
  if "$@" >"$WORK/out" 2>"$WORK/err"; then
    ok "$desc"
  else
    rc=$?
    bad "$desc（退出码 $rc）"
    sed 's/^/       /' "$WORK/err" >&2
  fi
}

run_fail() {
  local desc="$1"
  shift
  if "$@" >"$WORK/out" 2>"$WORK/err"; then
    bad "$desc（本该失败却通过了）"
  else
    ok "$desc"
  fi
}

run_any() {
  "$@" >"$WORK/out" 2>"$WORK/err" || true
}

fill_comments() {
  local file="$1" text="$2" tmp="${1}.tmp"
  awk -v text="$text" '
    /^  TODO: 换成这条需求要达到的效果/ { print "  " text; next }
    { print }
  ' "$file" > "$tmp"
  mv "$tmp" "$file"
}

cd "$WORK"
git init -q
git config user.name selftest
git config user.email selftest@local
git config commit.gpgsign false
mkdir "$WORK/no-hooks"
git config core.hooksPath "$WORK/no-hooks"

printf '\n== 1. 空仓库 ==\n'
run_ok "get-index 空仓库" bash "$ASSETS/get-index.sh"
assert_contains "$WORK/out" "下一个可用编号: 1" "空仓库下一个编号是 1"
assert_contains "$WORK/out" "（没有）" "空仓库没有有效块"
run_ok "lint 空仓库" bash "$ASSETS/coop-lint.sh" -q

printf '\n== 2. 新建与占位符检查 ==\n'
run_ok "新建协作块 1" bash "$ASSETS/coop-new-block.sh" -f search -t "按关键字过滤" -a test-agent
assert_contains "$WORK/out" "已新建协作块 #1" "新建块输出编号 1"
assert_contains "agents-cooperation/search.md" "[State]: open" "新块默认 State=open"
run_fail "占位符未替换时 lint 应失败" bash "$ASSETS/coop-lint.sh" -q
fill_comments "agents-cooperation/search.md" "用户输入关键字后，列表只保留匹配条目。"
run_ok "替换效果后 lint 通过" bash "$ASSETS/coop-lint.sh" -q

printf '\n== 3. 取号与多文件 ==\n'
run_ok "新建协作块 2" bash "$ASSETS/coop-new-block.sh" -f auth -t "账号登录" -a test-agent
assert_contains "$WORK/out" "已新建协作块 #2" "第二个块编号 2"
fill_comments "agents-cooperation/auth.md" "用户可以用账号密码登录。"
run_ok "两个块 lint 通过" bash "$ASSETS/coop-lint.sh" -q
run_ok "get-index --next" bash "$ASSETS/get-index.sh" --next
assert_contains "$WORK/out" "3" "下一个编号是 3"

printf '\n== 4. 完成后不再默认列出 ==\n'
run_ok "关闭协作块 1" bash "$ASSETS/coop-close.sh" 1
assert_contains "agents-cooperation/search.md" "[State]: done" "块 1 改成 done"
run_ok "get-index 默认只列 open" bash "$ASSETS/get-index.sh"
assert_contains "$WORK/out" "#2" "默认列表包含块 2"
assert_not_contains "$WORK/out" "#1" "默认列表不包含 done 的块 1"
run_ok "get-index --all 列出历史" bash "$ASSETS/get-index.sh" --all
assert_contains "$WORK/out" "#1" "--all 包含 done 的块 1"
assert_contains "$WORK/out" "[Valid=true State=done]" "--all 显示 done 状态"
run_ok "coop-find --id 仍能读 done 块" bash "$ASSETS/coop-find.sh" --id 1
assert_contains "$WORK/out" "用户输入关键字后" "done 块正文仍可供追溯"
run_any bash "$ASSETS/coop-find.sh" 关键字
assert_not_contains "$WORK/out" "#1" "默认关键词搜索不列 done 块"
run_ok "coop-find --all 搜索 done 块" bash "$ASSETS/coop-find.sh" --all 关键字
assert_contains "$WORK/out" "#1" "--all 关键词搜索包含 done 块"

printf '\n== 5. 取消 ==\n'
run_ok "取消协作块 2" bash "$ASSETS/coop-cancel.sh" 2 "需求取消，不再实现。"
assert_contains "agents-cooperation/auth.md" "[Valid]: false" "取消后 Valid=false"
assert_contains "agents-cooperation/auth.md" "[State]: cancelled" "取消后 State=cancelled"
assert_contains "agents-cooperation/auth.md" "[已取消] 需求取消" "取消原因写到正文第一行"
run_ok "取消后 lint 通过" bash "$ASSETS/coop-lint.sh" -q
run_ok "get-index 默认不列取消块" bash "$ASSETS/get-index.sh"
assert_not_contains "$WORK/out" "#2" "默认列表不包含取消的块 2"
run_ok "get-index --all 列出取消块" bash "$ASSETS/get-index.sh" --all
assert_contains "$WORK/out" "[Valid=false State=cancelled]" "--all 显示取消状态"
run_ok "coop-find --id 2 不读正文" bash "$ASSETS/coop-find.sh" --id 2
assert_contains "$WORK/out" "已废弃" "取消块只提示已废弃"
assert_not_contains "$WORK/out" "用户可以用账号密码登录" "取消块不展示正文"

printf '\n== 6. 拒绝删块 ==\n'
git add -A
git commit -q -m "test: 初始协作块"
rm "agents-cooperation/search.md"
run_fail "删块后 lint 应失败" bash "$ASSETS/coop-lint.sh" -q
assert_contains "$WORK/out" "从 agents-cooperation/search.md 消失了" "lint 指出被删的编号"
git checkout -- "agents-cooperation/search.md"
run_ok "恢复后 lint 通过" bash "$ASSETS/coop-lint.sh" -q

printf '\n== 7. 提交说明校验 ==\n'
CHECK="$ASSETS/coop-check-commit-msg.sh"
printf 'feat: 测试\n\n说明。\n\nCooperate-block: 1\n' > "$WORK/msg"
run_ok "合法 trailer" bash "$CHECK" "$WORK/msg"
printf 'feat: 测试\n\n说明。\n\nCooperate-block: 1\nCooperate-block: 3\n' > "$WORK/msg"
run_fail "引用不存在的编号" bash "$CHECK" "$WORK/msg"
assert_contains "$WORK/err" "对应的协作块不存在" "报出不存在的编号"
printf 'feat: 测试\n\nCooperate-block: 1\n后面还有正文\n' > "$WORK/msg"
run_fail "trailer 后面还有正文" bash "$CHECK" "$WORK/msg"
printf 'feat: 测试\n\n Cooperate-block: 1\n' > "$WORK/msg"
run_fail "trailer 行首有空格" bash "$CHECK" "$WORK/msg"
printf 'feat: 测试\n\nCooperate-block: 1\n# 这是提交模板注释\n' > "$WORK/msg"
run_ok "trailer 后的注释不影响" bash "$CHECK" "$WORK/msg"
printf 'feat: 测试\n\n没有引用协作块。\n' > "$WORK/msg"
run_ok "没有 trailer 的提交不受影响" bash "$CHECK" "$WORK/msg"

printf '\n== 8. 交接摘要与提交追溯 ==\n'
printf 'detail\n' > "detail.txt"
git add "detail.txt"
git commit -q -m "feat: 实现块 1 的过滤" -m "Cooperate-block: 1"
run_ok "coop-log 找到引用提交" bash "$ASSETS/coop-log.sh" 1
assert_contains "$WORK/out" "实现块 1 的过滤" "log 输出提交标题"
run_ok "coop-brief 输出全貌" bash "$ASSETS/coop-brief.sh" 1
assert_contains "$WORK/out" "引用协作块 1" "brief 输出引用统计"
assert_contains "$WORK/out" "实现块 1 的过滤" "brief 输出提交标题"
assert_contains "$WORK/out" "detail.txt" "brief 输出 diffstat"

printf '\n== 9. 提交历史与 done 引用 ==\n'
run_ok "检查提交历史" bash "$ASSETS/coop-check-history.sh" HEAD
assert_contains "$WORK/out" "通过" "history 检查通过"
run_ok "检查 done 块引用" bash "$ASSETS/coop-check-done.sh"
assert_contains "$WORK/out" "通过：1 个 done 块" "done 块有引用提交"
git commit --allow-empty -q -m "feat: 坏历史" -m "Cooperate-block: 999"
run_fail "history 拒绝坏 trailer" bash "$ASSETS/coop-check-history.sh" HEAD
assert_contains "$WORK/err" "999" "history 报出坏编号"
git reset --hard -q HEAD~1

printf '\n== 10. BOM、CRLF 与围栏 ==\n'
{
  printf '\xef\xbb\xbf# 边界\n\r\n'
  printf '```text\r\n'
  printf '[Index]: 99\r\n[Valid]: true\r\n[State]: open\r\n[Author]: test-agent\r\n[Title]: 不应被读到\r\n[GitBranch]: main\r\n[Comments]:\r\n  围栏里的例子\r\n'
  printf '```\r\n\r\n'
  printf '[Index]: 3\r\n[Valid]: true\r\n[State]: open\r\n[Author]: test-agent\r\n[Title]: 边界解析\r\n[GitBranch]: main\r\n[Comments]:\r\n  测试 BOM、CRLF 和围栏。\r\n'
} > "agents-cooperation/edge.md"
run_ok "get-index --all 读取 CRLF 块" bash "$ASSETS/get-index.sh" --all
assert_contains "$WORK/out" "#3" "读到真实块 3"
assert_not_contains "$WORK/out" "#99" "围栏里的编号 99 被忽略"
run_ok "边界块 lint 通过" bash "$ASSETS/coop-lint.sh" -q
run_ok "get-index --next 跳过围栏编号" bash "$ASSETS/get-index.sh" --next
assert_contains "$WORK/out" "4" "下一个编号是 4"

printf '\n== 11. done 块必须有引用提交 ==\n'
run_ok "新建块 4" bash "$ASSETS/coop-new-block.sh" -f temp -t "未提交的完成" -a test-agent
fill_comments "agents-cooperation/temp.md" "这条只标 done，不提交。"
run_ok "关闭块 4" bash "$ASSETS/coop-close.sh" 4
run_fail "done 无引用提交应失败" bash "$ASSETS/coop-check-done.sh"
assert_contains "$WORK/out" "#4" "done 检查报出块 4"

printf '\n== 结果 ==\n'
if (( fail > 0 )); then
  printf '失败 %s 项，通过 %s 项。\n' "$fail" "$pass"
  exit 1
fi
printf '通过 %s 项。\n' "$pass"
