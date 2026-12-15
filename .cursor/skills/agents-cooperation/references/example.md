# 参考样例

这里整篇都是格式示范。编号、标题、效果、提交正文都是举例。真实需求要换成那一条自己的内容，不要照抄。

## 澄清

开工前先把这三个问题问掉（一次一个，给选项和推荐）：

1. 过滤只作用于已经加载的数据，还是输入时重新请求？
2. 关键字匹配标题和正文，还是只匹配标题？
3. 清空输入后是恢复完整列表，还是保持空白？

用户回答后，用一段话回放；确认后再建块。仍然没定的写进 `[Open]`，不要靠猜。

## 协作块

追加到 `agents-cooperation/search.md` 之后，长这样。`search.md` 只是主题文件名的例子：

```
[Index]: 3
[Valid]: true
[State]: open
[Author]: cursor-agent
[Title]: 列表按关键字过滤
[GitBranch]: main
[Comments]:
  用户在搜索框输入关键字后，列表只保留标题或正文里包含该关键字的条目。
  关键字为空时恢复完整列表。
[Out]:
  不做后端搜索，不改接口。
  不加排序、分页、高亮和输入防抖。
[Accept]:
  GIVEN 列表已加载，WHEN 输入 abc，THEN 只剩标题或正文含 abc 的条目。
  GIVEN 有关键字，WHEN 清空输入，THEN 恢复完整列表。
[Open]: none
```

`[Author]` 写建块的那个 agent。OpenCode 建的块就写 `opencode-agent`。`[Comments]` 只写效果。

`[Out]` 要写具体。「不做多余功能」不算非目标，「不加排序、分页和高亮」才是。

`[Accept]` 一条一行，必须能实际验证。写不出 `[Accept]`，说明还没理解需求。

`[Touch]` 是可选的。多 agent 并行或改动面大时，写上允许改的文件，放在 `[Accept]` 和 `[Open]` 之间；写了就只改这些文件。

`[Open]` 不是 `none` 时不许写代码。问题解决后改成 `none`。

需求做完后，用 `coop-close.sh 3` 把 `[State]` 改成 `done`。块仍然保留，正文可以用 `coop-find.sh --id 3` 追溯，但 `get-index.sh` 默认不再列出它。

需求取消时不删这块，用 `coop-cancel.sh 3 "客户不再需要这个功能"`，会改成：

```
[Index]: 3
[Valid]: false
[State]: cancelled
[Author]: cursor-agent
[Title]: 列表按关键字过滤
[GitBranch]: main
[Comments]:
  [已取消] 客户不再需要这个功能
  用户在搜索框输入关键字后，列表只保留标题或正文里包含该关键字的条目。
```

扫块的 agent 看到 `[Valid]: false` 就停，不读后面的效果。

## 写代码时的边界

- 写了 `[Touch]` 就只改里面的文件。要动别的，先改 `[Touch]`。
- 不实现 `[Out]`。想做，先问。
- `[Accept]` 没覆盖的情况，先问，不要自己定默认值。
- 顺手发现的改进记下来，另建块，不要塞进这次。

## 完成前检查

```bash
bash .cursor/skills/agents-cooperation/assets/coop-lint.sh
```

写了 `[Touch]`、想确认没碰别的文件时，再跑：

```bash
git add <这次要提交的文件>
bash .cursor/skills/agents-cooperation/assets/coop-check-scope.sh 3 --staged
```

`--staged` 只检查已经暂存的内容。超范围的文件要么删掉，要么加进 `[Touch]` 并说明原因。加 `--strict` 时有超范围就退出 1。

## 提交说明

程序员是写这段代码的 agent。提交作者用它自己的名字：

```text
feat: 在已加载列表上按关键字过滤条目

输入变化时用当前关键字匹配标题和正文，空关键字直接返回原列表。
比较前把两边都转成小写，过滤只使用已经加载的数据，不再发请求。

Skipped: 没加排序、分页和高亮，没改后端接口。
Cooperate-block: 3
```

下一次接手的 agent 先跑 `get-index.sh` 看有效块，再用 `coop-log.sh 3` 把引用了这块的提交从早到晚列出来。有提交的话，先跑 `coop-brief.sh 3` 看块正文、提交说明和 diffstat，然后从第 1 笔到最后一笔逐笔执行 `git show -m --first-parent <hash>`，读完每一笔的说明和 diff，再写后续代码。

## 完成与取消

```bash
bash .cursor/skills/agents-cooperation/assets/coop-close.sh 3
bash .cursor/skills/agents-cooperation/assets/coop-cancel.sh 4 "需求取消的原因"
```

两个脚本只改 `[State]`、`[Valid]` 和取消原因，不动需求效果正文。改完仍然要提交，并在提交说明末尾写对应的 `Cooperate-block: 编号`。

## 钩子

每个克隆执行一次：

```bash
git config core.hooksPath .githooks
```

之后 `pre-commit` 会检查块格式、缺字段、`[Open]` 和删块，`commit-msg` 会检查 `Cooperate-block` 和提交正文。脚本改动后跑 `coop-selftest.sh`。
