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
    sed 's/^/       /' "$WORK/out" >&2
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

# @brief: 把新建块里的 TODO 占位符换成可 lint 通过的内容。
# @param: $1 协作块文件路径，来自临时测试仓库
# @param: $2 写入 [COMMENTS] 的效果说明
fill_block() {
  local file="$1" text="$2" tmp="${1}.tmp"
  awk -v text="$text" '
    /^  TODO: 换成这条需求要达到的效果/ { print "  " text; next }
    /^  TODO: 写这次明确不做什么/ { print "  不做这条需求以外的改动。"; next }
    /^  TODO: 写做成什么样算完成/ { print "  GIVEN 已加载 WHEN 操作 THEN 结果正确。"; next }
    /^\[OPEN\]: TODO:/ { print "[OPEN]: none"; next }
    { print }
  ' "$file" > "$tmp"
  mv "$tmp" "$file"
}

cd "$WORK"
git init -q
git config user.name selftest
git config user.email selftest@local
git config commit.gpgsign false
printf 'msg\nout\nerr\nsearch.bak\nb.tmp\n' >> .git/info/exclude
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
assert_contains "coop-ledger/search.md" "[STATE]: open" "新块默认 STATE=open"
run_fail "占位符未替换时 lint 应失败" bash "$ASSETS/coop-lint.sh" -q
fill_block "coop-ledger/search.md" "用户输入关键字后，列表只保留匹配条目。"
run_ok "替换效果后 lint 通过" bash "$ASSETS/coop-lint.sh" -q

printf '\n== 2b. 字段与待定问题 ==\n'
cp "coop-ledger/search.md" "$WORK/search.bak"
awk '/^\[OUT\]:/ { skip=1; next } skip && /^[ \t]+[^ \t]/ { next } { skip=0; print }' \
  "coop-ledger/search.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/search.md"
run_fail "缺 [OUT] 时 lint 应失败" bash "$ASSETS/coop-lint.sh" -q
assert_contains "$WORK/out" "缺 [OUT]" "报出缺 [OUT]"
cp "$WORK/search.bak" "coop-ledger/search.md"
# 协作块不再记录文件清单；写了 [TOUCH] 必须被 lint 拒绝。
awk '/^\[OPEN\]:/ { print "[TOUCH]: src/main.js"; print; next } { print }' \
  "coop-ledger/search.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/search.md"
run_fail "写了 [TOUCH] 时 lint 应失败" bash "$ASSETS/coop-lint.sh" -q
assert_contains "$WORK/out" "[TOUCH]" "报出不再允许的 [TOUCH]"
cp "$WORK/search.bak" "coop-ledger/search.md"
awk '/^\[OPEN\]: none/ { print "[OPEN]: 用哪种存储还没定"; next } { print }' \
  "coop-ledger/search.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/search.md"
run_ok "有未决问题时块仍可提交" bash "$ASSETS/coop-lint.sh" -q
printf 'feat: 引用有疑问的块\n\n说明。\n\nCooperate-block: 1\n' > "$WORK/msg"
run_fail "引用有 Open 的块提交应失败" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"
assert_contains "$WORK/err" "还有未决问题" "报出未决问题"
cp "$WORK/search.bak" "coop-ledger/search.md"
# open 块写成 [Open] 时，提交说明检查不能把空值当成已经问清。
awk '{ gsub(/^\[OPEN\]:/, "[Open]:"); print }' "coop-ledger/search.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/search.md"
printf 'feat: 引用写成 Open 的块\n\n说明。\n\nCooperate-block: 1\n' > "$WORK/msg"
run_fail "open 块写成 [Open] 时引用提交应失败" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"
assert_contains "$WORK/err" "读不到 [OPEN]" "报出 open 块读不到 [OPEN]"
cp "$WORK/search.bak" "coop-ledger/search.md"
# open 块缺少 [OPEN] 时，提交说明检查也必须失败。
awk '/^\[OPEN\]:/ { next } { print }' "coop-ledger/search.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/search.md"
printf 'feat: 引用缺少 OPEN 的块\n\n说明。\n\nCooperate-block: 1\n' > "$WORK/msg"
run_fail "open 块缺少 [OPEN] 时引用提交应失败" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"
assert_contains "$WORK/err" "读不到 [OPEN]" "报出缺少 [OPEN]"
cp "$WORK/search.bak" "coop-ledger/search.md"
run_ok "恢复后 lint 通过" bash "$ASSETS/coop-lint.sh" -q

printf '\n== 3. 取号与多文件 ==\n'
run_ok "新建协作块 2" bash "$ASSETS/coop-new-block.sh" -f auth -t "账号登录" -a test-agent
assert_contains "$WORK/out" "已新建协作块 #2" "第二个块编号 2"
fill_block "coop-ledger/auth.md" "用户可以用账号密码登录。"
run_ok "两个块 lint 通过" bash "$ASSETS/coop-lint.sh" -q
run_ok "get-index --next" bash "$ASSETS/get-index.sh" --next
assert_contains "$WORK/out" "3" "下一个编号是 3"

printf '\n== 4. 完成后不再默认列出 ==\n'
run_ok "关闭协作块 1" bash "$ASSETS/coop-close.sh" 1
assert_contains "coop-ledger/search.md" "[STATE]: done" "块 1 改成 done"
run_ok "get-index 默认只列 open" bash "$ASSETS/get-index.sh"
assert_contains "$WORK/out" "#2" "默认列表包含块 2"
assert_not_contains "$WORK/out" "#1" "默认列表不包含 done 的块 1"
run_ok "get-index --all 列出历史" bash "$ASSETS/get-index.sh" --all
assert_contains "$WORK/out" "#1" "--all 包含 done 的块 1"
assert_contains "$WORK/out" "[VALID=true STATE=done]" "--all 显示 done 状态"
run_ok "coop-find --id 仍能读 done 块" bash "$ASSETS/coop-find.sh" --id 1
assert_contains "$WORK/out" "用户输入关键字后" "done 块正文仍可供追溯"
run_any bash "$ASSETS/coop-find.sh" 关键字
assert_not_contains "$WORK/out" "#1" "默认关键词搜索不列 done 块"
run_ok "coop-find --all 搜索 done 块" bash "$ASSETS/coop-find.sh" --all 关键字
assert_contains "$WORK/out" "#1" "--all 关键词搜索包含 done 块"

printf '\n== 5. 取消 ==\n'
run_ok "取消协作块 2" bash "$ASSETS/coop-cancel.sh" 2 "需求取消，不再实现。"
assert_contains "coop-ledger/auth.md" "[VALID]: false" "取消后 Valid=false"
assert_contains "coop-ledger/auth.md" "[STATE]: cancelled" "取消后 STATE=cancelled"
assert_contains "coop-ledger/auth.md" "[已取消] 需求取消" "取消原因写到正文第一行"
run_ok "取消后 lint 通过" bash "$ASSETS/coop-lint.sh" -q
run_ok "get-index 默认不列取消块" bash "$ASSETS/get-index.sh"
assert_not_contains "$WORK/out" "#2" "默认列表不包含取消的块 2"
run_ok "get-index --all 列出取消块" bash "$ASSETS/get-index.sh" --all
assert_contains "$WORK/out" "[VALID=false STATE=cancelled]" "--all 显示取消状态"
run_ok "coop-find --id 2 不读正文" bash "$ASSETS/coop-find.sh" --id 2
assert_contains "$WORK/out" "已废弃" "取消块只提示已废弃"
assert_not_contains "$WORK/out" "用户可以用账号密码登录" "取消块不展示正文"

printf '\n== 6. 拒绝删块 ==\n'
git add -A
git commit -q -m "test: 初始协作块"
rm "coop-ledger/search.md"
run_fail "删块后 lint 应失败" bash "$ASSETS/coop-lint.sh" -q
assert_contains "$WORK/out" "从 coop-ledger/search.md 消失了" "lint 指出被删的编号"
git checkout -- "coop-ledger/search.md"
run_ok "恢复后 lint 通过" bash "$ASSETS/coop-lint.sh" -q

printf '\n== 7. 提交说明校验 ==\n'
CHECK="$ASSETS/coop-check-commit-msg.sh"
printf 'feat: 测试\n\n说明。\n\nCooperate-block: 1\n' > "$WORK/msg"
run_ok "合法 trailer" bash "$CHECK" "$WORK/msg"
# 旧 done 块可能没有 [OPEN]；历史检查不能因此失败。
cp "coop-ledger/search.md" "$WORK/search.bak"
awk '/^\[OPEN\]:/ { next } { print }' "coop-ledger/search.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/search.md"
run_ok "done 块缺少 [OPEN] 时引用提交仍通过" bash "$CHECK" "$WORK/msg"
cp "$WORK/search.bak" "coop-ledger/search.md"
printf 'feat: 测试\n\nCooperate-block: 1\n' > "$WORK/msg"
run_fail "有 trailer 但没正文" bash "$CHECK" "$WORK/msg"
assert_contains "$WORK/err" "没有正文" "报出缺少正文"
printf 'feat: 测试\n\n说明。\n\nCooperate-block: 1\nCooperate-block: 3\n' > "$WORK/msg"
run_fail "引用不存在的编号" bash "$CHECK" "$WORK/msg"
assert_contains "$WORK/err" "对应的协作块不存在" "报出不存在的编号"
printf 'feat: 测试\n\nCooperate-block: 1\n后面还有正文\n' > "$WORK/msg"
run_fail "trailer 后面还有正文" bash "$CHECK" "$WORK/msg"
printf 'feat: 测试\n\n Cooperate-block: 1\n' > "$WORK/msg"
run_fail "trailer 行首有空格" bash "$CHECK" "$WORK/msg"
printf 'feat: 测试\n\n说明。\n\nCooperate-block: 1\n# 这是提交模板注释\n' > "$WORK/msg"
run_ok "trailer 后的注释不影响" bash "$CHECK" "$WORK/msg"
printf 'feat: 测试\n\n没有引用协作块。\n' > "$WORK/msg"
run_ok "没有 trailer 的提交不受影响" bash "$CHECK" "$WORK/msg"

printf '\n== 8. 交接摘要与提交追溯 ==\n'
printf 'detail\n' > "detail.txt"
git add "detail.txt"
git commit -q -m "feat: 实现块 1 的过滤" -m "说明。" -m "Cooperate-block: 1"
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
git commit --allow-empty -q -m "feat: 坏历史" -m "说明。" -m "Cooperate-block: 999"
run_fail "history 拒绝坏 trailer" bash "$ASSETS/coop-check-history.sh" HEAD
assert_contains "$WORK/err" "999" "history 报出坏编号"
git reset --hard -q HEAD~1

printf '\n== 10. BOM、CRLF 与围栏 ==\n'
{
  printf '\xef\xbb\xbf# 边界\n\r\n'
  printf '```text\r\n'
  printf '[INDEX]: 99\r\n[VALID]: true\r\n[STATE]: open\r\n[AUTHOR]: test-agent\r\n[TITLE]: 不应被读到\r\n[GITBRANCH]: main\r\n[COMMENTS]:\r\n  围栏里的例子\r\n'
  printf '```\r\n\r\n'
  printf '[INDEX]: 3\r\n[VALID]: true\r\n[STATE]: open\r\n[AUTHOR]: test-agent\r\n[TITLE]: 边界解析\r\n[GITBRANCH]: main\r\n[COMMENTS]:\r\n  测试 BOM、CRLF 和围栏。\r\n[OUT]:\r\n  不改其它文件。\r\n[ACCEPT]:\r\n  GIVEN 边界块 WHEN lint THEN 通过。\r\n[OPEN]: none\r\n'
} > "coop-ledger/edge.md"
run_ok "get-index --all 读取 CRLF 块" bash "$ASSETS/get-index.sh" --all
assert_contains "$WORK/out" "#3" "读到真实块 3"
assert_not_contains "$WORK/out" "#99" "围栏里的编号 99 被忽略"
run_ok "边界块 lint 通过" bash "$ASSETS/coop-lint.sh" -q
run_ok "get-index --next 跳过围栏编号" bash "$ASSETS/get-index.sh" --next
assert_contains "$WORK/out" "4" "下一个编号是 4"

printf '\n== 11. done 块必须有引用提交 ==\n'
run_ok "新建块 4" bash "$ASSETS/coop-new-block.sh" -f temp -t "未提交的完成" -a test-agent
fill_block "coop-ledger/temp.md" "这条只标 done，不提交。"
run_ok "关闭块 4" bash "$ASSETS/coop-close.sh" 4
run_fail "done 无引用提交应失败" bash "$ASSETS/coop-check-done.sh"
assert_contains "$WORK/out" "#4" "done 检查报出块 4"

# 后面的字段检查需要一块仍是 open 的协作块；done 块 lint 不会再查 [OUT]/[ACCEPT]。
run_ok "新建块 5" bash "$ASSETS/coop-new-block.sh" -f scope -t "字段检查" -a test-agent
fill_block "coop-ledger/scope.md" "只改这条需求相关的内容。"

# 确认 lint 按技能正文检查字段，并且提交说明按编号读取该块自己的 [OPEN]。
printf '\n== 12. 字段内容和同一文件多块 ==\n'
cp "coop-ledger/scope.md" "$WORK/scope.bak"
awk '/^\[OUT\]:/ { print; print "  无"; skip=1; next } skip && /^[ \t]+[^ \t]/ { next } { skip=0; print }' \
  "coop-ledger/scope.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/scope.md"
run_fail "[OUT] 只写无时 lint 应失败" bash "$ASSETS/coop-lint.sh" -q
assert_contains "$WORK/out" "[OUT] 不能只写 无" "报出 [OUT] 只写无"
cp "$WORK/scope.bak" "coop-ledger/scope.md"
awk '/^\[ACCEPT\]:/ { print; print "  做完就行"; skip=1; next } skip && /^[ \t]+[^ \t]/ { next } { skip=0; print }' \
  "coop-ledger/scope.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/scope.md"
run_fail "[ACCEPT] 没有 GIVEN/WHEN/THEN 时 lint 应失败" bash "$ASSETS/coop-lint.sh" -q
assert_contains "$WORK/out" "必须用 GIVEN/WHEN/THEN" "报出 Accept 格式不对"
cp "$WORK/scope.bak" "coop-ledger/scope.md"
awk '/^\[OPEN\]: none/ { print "[OPEN]: 无"; next } { print }' \
  "coop-ledger/scope.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/scope.md"
printf 'feat: Open 写成无\n\n说明。\n\nCooperate-block: 5\n' > "$WORK/msg"
run_fail "[OPEN] 写无时引用提交应失败" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"
cp "$WORK/scope.bak" "coop-ledger/scope.md"
# 技能允许字段续行；none 写在下一行时，不能因为缩进被当成未决问题。
awk '/^\[OPEN\]: none/ { print "[OPEN]:"; print "  none"; next } { print }' \
  "coop-ledger/scope.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/scope.md"
run_ok "[OPEN] 续行写成 none 时 lint 通过" bash "$ASSETS/coop-lint.sh"
assert_not_contains "$WORK/out" "还没解决" "续行 none 不应报未决"
printf 'feat: Open 续行 none\n\n说明。\n\nCooperate-block: 5\n' > "$WORK/msg"
run_ok "[OPEN] 续行写成 none 时引用提交通过" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"
awk '/^\[OPEN\]:$/ { print "[OPEN]:"; print "  存储方式还没定"; skip=1; next } skip && /^[ \t]+[^ \t]/ { next } { skip=0; print }' \
  "coop-ledger/scope.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/scope.md"
printf 'feat: Open 续行未决\n\n说明。\n\nCooperate-block: 5\n' > "$WORK/msg"
run_fail "[OPEN] 续行仍有问题时引用提交应失败" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"
cp "$WORK/scope.bak" "coop-ledger/scope.md"

run_ok "新建同一文件的块 6" bash "$ASSETS/coop-new-block.sh" -f multi -t "第一块" -a test-agent
fill_block "coop-ledger/multi.md" "第一块已经问清。"
run_ok "新建同一文件的块 7" bash "$ASSETS/coop-new-block.sh" -f multi -t "第二块" -a test-agent
fill_block "coop-ledger/multi.md" "第二块还有问题。"
awk '
  /^\[INDEX\]:/ { idx=$0; sub(/^\[INDEX\]:[ \t]*/, "", idx) }
  idx == "7" && /^\[OPEN\]: none/ { print "[OPEN]: 存储方式还没定"; next }
  { print }
' "coop-ledger/multi.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/multi.md"
printf 'feat: 引用第二块\n\n说明。\n\nCooperate-block: 7\n' > "$WORK/msg"
run_fail "同一文件里引用未决的第二块应失败" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"
assert_contains "$WORK/err" "Cooperate-block: 7" "报出的是第二块自己的编号"
printf 'feat: 引用第一块\n\n说明。\n\nCooperate-block: 6\n' > "$WORK/msg"
run_ok "同一文件里引用已问清的第一块应通过" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"
awk '
  /^\[INDEX\]:/ { idx=$0; sub(/^\[INDEX\]:[ \t]*/, "", idx) }
  idx == "6" && /^\[OPEN\]: none/ { print "[OPEN]: 存储方式还没定"; next }
  idx == "7" && /^\[OPEN\]:/ { print "[OPEN]: none"; next }
  { print }
' "coop-ledger/multi.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/multi.md"
printf 'feat: 再引用第二块\n\n说明。\n\nCooperate-block: 7\n' > "$WORK/msg"
run_ok "第一块未决时引用已问清的第二块应通过" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"
printf 'feat: 再引用第一块\n\n说明。\n\nCooperate-block: 6\n' > "$WORK/msg"
run_fail "第一块未决时引用第一块应失败" bash "$ASSETS/coop-check-commit-msg.sh" "$WORK/msg"

# 字段名只允许全大写；旧写法 [Index] 必须被 lint 拒绝。
cp "coop-ledger/scope.md" "$WORK/scope.bak"
awk '{ gsub(/^\[INDEX\]:/, "[Index]:"); print }' "coop-ledger/scope.md" > "$WORK/b.tmp"
mv "$WORK/b.tmp" "coop-ledger/scope.md"
run_fail "字段名不是全大写时 lint 应失败" bash "$ASSETS/coop-lint.sh" -q
assert_contains "$WORK/out" "字段名无效或不是全大写" "报出字段名必须全大写"
cp "$WORK/scope.bak" "coop-ledger/scope.md"

printf '\n== 结果 ==\n'
if (( fail > 0 )); then
  printf '失败 %s 项，通过 %s 项。\n' "$fail" "$pass"
  exit 1
fi
printf '通过 %s 项。\n' "$pass"
