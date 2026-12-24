---
name: agents-cooperation
description: >-
  多个 agent 做新需求或继续已有需求时，先对齐「做成什么样」和「明确不做什么」，避免理解偏差和顺手加功能。用户提出新需求、说「建一个协作块」，或要接着做一条已有需求时使用。块里必须有 [OUT]（不做什么）、[ACCEPT]（怎么算完成）、[OPEN]（还有没有疑问）；[OPEN] 不是 none 时不许开工。做法写进 git 提交说明。参考了块时，提交末尾写 Cooperate-block: 编号。继续做时先跑 coop-brief.sh，再从最早一笔到最新一笔逐笔 git show。扫块只看 [VALID]: true 且 [STATE]: open。完成后用 coop-close.sh 改成 done。修 bug、改文档、改注释、改格式时不要用。设计参考了 spec-kit、OpenSpec、superpowers。
---

# 协作块

## 目的

多个 agent 轮流改同一个仓库。协作块要先把一条需求说清楚：做成什么样、明确不做什么、怎样算完成、还有没有没问清的问题。后面的 agent 按这块做，不靠猜测，也不顺手加功能。

协作块是产品经理，只写要达到的效果；写代码的 agent 是程序员，交付代码、必要注释和这次提交。

## 会做什么

- 新需求：先问清效果，再建一块，按块写代码。
- 继续已有需求：先看这块和它引用过的提交，再接着做。
- 做完把状态改成 `done`；不做了就取消，不删块。
- 本地提交前检查块格式和这一次的提交说明。

脚本在本技能的 `assets/` 目录。路径相对本技能目录。执行时用本技能目录拼出完整路径，例如 `bash <本技能目录>/assets/coop-lint.sh`。

## 块格式

填块前先读 [references/example.md](references/example.md)。那里的编号、标题和效果都是举例，要换成这条需求自己的内容，不要照抄。

字段顺序固定：`INDEX`、`VALID`、`STATE`、`AUTHOR`、`TITLE`、`GITBRANCH`、`COMMENTS`、`OUT`、`ACCEPT`、`OPEN`。字段名必须全大写，写成 `[Index]` 或 `[Open]` 都不允许。字段顶格，冒号用半角；续行缩进两个空格。

- `[INDEX]`：唯一正整数，不复用。用脚本取号，不要手填。
- `[VALID]`：`true` / `false`。`false` 表示取消。
- `[STATE]`：`open` / `done` / `cancelled`。默认只扫 `open`。
- `[AUTHOR]`：写块的 agent 自己，如 `cursor-agent`、`opencode-agent`。
- `[TITLE]`：一句话，方便后来者认出来。
- `[GITBRANCH]`：建块时的分支；没有就写 `null`。
- `[COMMENTS]`：现在要达到的效果。效果变了就改成现在的文字。
- `[OUT]`：这次明确不做什么，至少一条。写具体（「不加排序、分页」），不要写「不做多余功能」。
- `[ACCEPT]`：怎么算完成，一条一行，用 `GIVEN … WHEN … THEN …`。必须能实际验证。
- `[OPEN]`：还没定且会影响实现的问题；没有就写 `none`。不是 `none` 时不能写代码，块本身可以先提交。

块放在仓库根目录的 `coop-ledger/`，按主题分文件，一个文件可以有多块。**块不能删除**：取消只改 `[VALID]` 和 `[STATE]`，删掉编号会让旧提交的 `Cooperate-block` 对不上。改了哪些文件看 git，不要把文件清单写进协作块。

`open` 的块缺 `[OUT]`、`[ACCEPT]`、`[OPEN]` 或还有占位符时，先跑 `<本技能目录>/assets/coop-lint.sh`，不通过就不要提交。旧块继续做之前先补上。

## 什么时候用

新需求或继续已有需求时用。修 bug、改文档、注释、文案、格式、笔误不用。

请求里要点齐全、或小到有明显默认值的改动，直接做，说一声就行，不用建块。缺关键信息、会动多个文件的，才走下面这套。

## 开工前：澄清

1. **先读再问。** 读相关代码、测试和用户指过的文件；查得到的不要问。
2. **一次一问，最多 5 个。** 问「做成什么样算完成」，给 2–4 个选项和推荐。重点问：范围里哪些不做、数据放哪、空/错/断网怎么办。
3. **回放一遍。** 复述需求、非目标和验收方式，让用户确认。确认前不要写代码。
4. **定不了的写进 `[OPEN]`。** 用户说「你定」时，把选择和理由写进提交说明，不要塞进 `[OPEN]`。

写不出可执行的 `[ACCEPT]`，说明还没理解，继续问。

## 新建一个需求

```bash
bash <本技能目录>/assets/coop-new-block.sh -f search -t "标题" -a cursor-agent
```

把 `[COMMENTS]`、`[OUT]`、`[ACCEPT]`、`[OPEN]` 的占位符换掉，再写代码。写法见 [references/example.md](references/example.md)，不要留着占位符，也不要照抄样例句子。

## 写代码时

- **不实现 `[OUT]`。** 觉得该做，先问；同意后改块再改代码。
- **行为以 `[ACCEPT]` 为准。** 没覆盖的情况先问，不要自己定默认值。
- **只改这条需求需要的文件。** 实际改了哪些，用 `git diff` / `git show` 看。
- **不顺手改进。** 重命名、抽函数、补日志、改格式都不是这条需求；记下来另建块。
- **变大了就拆块。** 超出原效果时停下来，不要在一个块里膨胀。

## 完成前

1. 逐条验证 `[ACCEPT]`，没验证的写出来，不要默认通过。
2. 自己跑 lint。格式和占位符不对就先改，不要提交：

```bash
bash <本技能目录>/assets/coop-lint.sh
```

3. 提交说明正文写做法，并写 `Skipped:` 说明故意没做什么。把说明写到临时文件后自己检查：

```bash
bash <本技能目录>/assets/coop-check-commit-msg.sh <提交说明文件>
```

4. 做完把状态改成 `done`；取消不要删块：

```bash
bash <本技能目录>/assets/coop-close.sh 3
bash <本技能目录>/assets/coop-cancel.sh 3 "取消原因"
```

上面检查都通过后，再 `git commit`。

## 接手已有需求

1. 只列还要做的块：`<本技能目录>/assets/get-index.sh`。
2. 看正文：`<本技能目录>/assets/coop-find.sh --id 3`。
3. 看引用提交：`<本技能目录>/assets/coop-log.sh 3`，再跑 `<本技能目录>/assets/coop-brief.sh 3` 建立全貌。
4. 有提交就从第 1 笔看到最后一笔，每笔先读说明再看自己的 diff：

```bash
git show -m --first-parent <完整 hash>
```

不要只看最新一笔，也不要用总 diff 代替逐笔查看。

5. 看完再写代码。和已有思路冲突时先问用户。`[OPEN]` 不是 `none` 时先问清楚。

## 提交说明

作者写 agent 自己，只在这次提交上指定：

```bash
git commit --author="cursor-agent <cursor-agent@local>"
```

第一行类型加说明（`feat`、`fix`、`refactor`、`docs`、`test`、`chore`），正文写怎么做的、为什么这样，末尾写 `Skipped:` 和块编号：

```text
feat: 在已加载列表上按关键字过滤条目

输入变化时用当前关键字匹配标题和正文，空关键字直接返回原列表。

Skipped: 没加排序、分页和高亮，没改后端接口。
Cooperate-block: 3
```

## 注释

写必要的、正确的，详细到下一个人只读注释就知道这段保住哪条需求：

- 函数注释写清作用、参数含义和来源、返回值代表什么。
- 有坑的地方写明原因；指路时写协作块编号。
- 不在注释里记「这次改了什么」。

```c
/*
 * @brief: 判断一条记录是否应留在过滤后的列表里。对应协作块 3。
 * @param: title    条目标题，来自已经加载的列表数据
 * @param: body     条目正文，来自已经加载的列表数据
 * @param: keyword  用户输入的关键字；空字符串表示不过滤
 * @retval: 1 留在列表里；0 隐藏。调用方据此重画列表
 */
```

## 自测

改过脚本后自己跑 `<本技能目录>/assets/coop-selftest.sh`，它在临时仓库里执行，不碰当前工作区：

```bash
bash <本技能目录>/assets/coop-selftest.sh
```

## Windows

Windows 用 Git Bash。PowerShell/cmd 下用 `coop.cmd`：

```bat
<本技能目录>\assets\coop.cmd lint
<本技能目录>\assets\coop.cmd new -f search -t "标题" -a cursor-agent
<本技能目录>\assets\coop.cmd check-msg <提交说明文件>
```

子命令：`index`、`find`、`new`、`close`、`cancel`、`log`、`brief`、`lint`、`selftest`、`check-msg`、`history`、`done`。不要用 WSL 的 bash。

完整样例见 [references/example.md](references/example.md)。规则以本文件为准，样例里的内容同样是举例。
