# 参考样例

这里只示范长什么样。规则以 [SKILL.md](../SKILL.md) 为准。编号、标题、效果、提交正文都是举例，真实需求要换成那一条自己的内容，不要照抄。

## 澄清

针对「列表按关键字过滤」，可以这样问（一次一个，给选项和推荐）：

1. 过滤只作用于已经加载的数据，还是输入时重新请求？
2. 关键字匹配标题和正文，还是只匹配标题？
3. 清空输入后是恢复完整列表，还是保持空白？

用户回答后，用一段话回放；确认后再建块。仍然没定的写进 `[Open]`，不要靠猜。

## 协作块

追加到仓库根目录的 `coop-ledger/search.md` 之后，长这样。`search.md` 只是主题文件名的例子：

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

需要限制改动文件时，把 `[Touch]` 写在 `[Accept]` 和 `[Open]` 之间，例如：

```
[Touch]: src/client/list.js, tests/list.test.js
```

需求取消时不删这块，用 `agents-cooperation/assets/coop-cancel.sh 3 "客户不再需要这个功能"`，会改成：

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

Skipped: 没加排序、分页和高亮，没改后端接口。
Cooperate-block: 3
```
