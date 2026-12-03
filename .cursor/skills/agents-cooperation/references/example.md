# 参考样例

这里整篇都是格式示范。编号、标题、效果、提交正文都是举例。真实需求要换成那一条自己的内容，不要照抄。

## 协作块

追加到 `agents-cooperation/search.md` 之后，长这样。`search.md` 只是一个主题文件名的例子，换成当前仓库自己的主题：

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
  过滤发生在本地已经加载的数据上，不要求重新请求。
```

`[Author]` 写建块的那个 agent。OpenCode 建的块就写 `opencode-agent`。`[Comments]` 只写效果。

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

## 提交说明

程序员是写这段代码的 agent。提交作者用它自己的名字：

```text
feat: 在已加载列表上按关键字过滤条目

输入变化时用当前关键字匹配标题和正文，空关键字直接返回原列表。
比较前把两边都转成小写，过滤只使用已经加载的数据，不再发请求。

Cooperate-block: 3
```

下一次接手的 agent 先跑 `get-index.sh` 看有效块，再用 `coop-log.sh 3` 把引用了这块的提交从早到晚列出来。有提交的话，先跑 `coop-brief.sh 3` 看块正文、提交说明和 diffstat，然后从第 1 笔到最后一笔逐笔执行 `git show -m --first-parent <hash>`，读完每一笔的说明和 diff，再写后续代码。`coop-brief.sh` 不能代替关键提交的完整 diff。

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

之后 `pre-commit` 会检查块格式，`commit-msg` 会检查 `Cooperate-block` 是否在末尾、编号是否存在。脚本改动后跑 `coop-selftest.sh`。
