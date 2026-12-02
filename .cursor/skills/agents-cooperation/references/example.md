# 参考样例

这里整篇都是格式示范。编号、标题、效果、提交正文都是举例。真实需求要换成那一条自己的内容，不要照抄。

## 协作块

追加到 `agents-cooperation/search.md` 之后，长这样。`search.md` 只是一个主题文件名的例子，换成当前仓库自己的主题：

```
[Index]: 3
[Valid]: true
[Author]: cursor-agent
[Title]: 列表按关键字过滤
[GitBranch]: main
[Comments]:
  用户在搜索框输入关键字后，列表只保留标题或正文里包含该关键字的条目。
  关键字为空时恢复完整列表。
  过滤发生在本地已经加载的数据上，不要求重新请求。
```

`[Author]` 写建块的那个 agent。OpenCode 建的块就写 `opencode-agent`。`[Comments]` 只写效果。

需求取消时不删这块，改成：

```
[Index]: 3
[Valid]: false
[Author]: cursor-agent
[Title]: 列表按关键字过滤
[GitBranch]: main
[Comments]:
  用户取消了这条需求。下面的效果不再作为依据。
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

下一次接手的 agent 先跑 `get-index.sh` 看有效块，再用 `coop-log.sh 3` 把引用了这块的提交从早到晚列出来。有提交的话，从第 1 笔到最后一笔逐笔执行 `git show -m --first-parent <hash>`，读完每一笔的说明和 diff，再写后续代码。
