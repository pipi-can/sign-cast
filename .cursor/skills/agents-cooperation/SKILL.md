---
name: agents-cooperation
description: >-
  多个 agent 做新需求或继续已有需求时，先对齐「做成什么样」和「明确不做什么」，避免理解偏差和顺手加功能。用户提出新需求、说「建一个协作块」，或要接着做一条已有需求时使用。块里必须有 [Out]（不做什么）、[Accept]（怎么算完成）、[Open]（还有没有疑问）；[Open] 不是 none 时不许开工。做法写进 git 提交说明。参考了块时，提交末尾写 Cooperate-block: 编号。继续做时先跑 coop-brief.sh，再从最早一笔到最新一笔逐笔 git show。扫块只看 [Valid]: true 且 [State]: open。完成后用 coop-close.sh 改成 done。修 bug、改文档、改注释、改格式时不要用。设计参考了 spec-kit、OpenSpec、superpowers。
---

# 协作块

多个 agent 轮流改同一个仓库。协作块是产品经理，只写要做成什么样；写代码的 agent 是程序员，交付代码、必要注释和这次提交。

<!-- 脚本路径相对 skills 目录，不写 .cursor 前缀。执行前先进入 skills 目录。 -->
脚本路径都相对 `skills` 目录，例如 `agents-cooperation/assets/coop-lint.sh`。先进入 `skills` 目录再执行下面的命令。

## 什么时候用

新需求或继续已有需求时用。修 bug、改文档、注释、文案、格式、笔误不用。

请求里要点齐全、或小到有明显默认值的改动，直接做，说一声就行，不用建块。缺关键信息、会动多个文件的，才走下面这套。

## 开工前：澄清

1. **先读再问。** 读相关代码、测试和用户指过的文件；查得到的不要问。
2. **一次一问，最多 5 个。** 问「做成什么样算完成」，给 2–4 个选项和推荐。重点问：范围里哪些不做、数据放哪、空/错/断网怎么办。
3. **回放一遍。** 复述需求、非目标和验收方式，让用户确认。确认前不要写代码。
4. **定不了的写进 `[Open]`。** 用户说「你定」时，把选择和理由写进提交说明，不要塞进 `[Open]`。

写不出可执行的 `[Accept]`，说明还没理解，继续问。

## 块格式

<!-- 样例块只放在 references/example.md，这里只保留字段规则，避免两处样例互相抄错。 -->
填块前先读 [references/example.md](references/example.md)。那里的编号、标题和效果都是举例，要换成这条需求自己的内容，不要照抄。

字段顺序固定：`Index`、`Valid`、`State`、`Author`、`Title`、`GitBranch`、`Comments`、`Out`、`Accept`、`Open`。字段顶格，冒号用半角；续行缩进两个空格。

- `[Index]`：唯一正整数，不复用。用脚本取号，不要手填。
- `[Valid]`：`true` / `false`。`false` 表示取消。
- `[State]`：`open` / `done` / `cancelled`。默认只扫 `open`。
- `[Author]`：写块的 agent 自己，如 `cursor-agent`、`opencode-agent`。
- `[Title]`：一句话，方便后来者认出来。
- `[GitBranch]`：建块时的分支；没有就写 `null`。
- `[Comments]`：现在要达到的效果。效果变了就改成现在的文字。
- `[Out]`：这次明确不做什么，至少一条。写具体（「不加排序、分页」），不要写「不做多余功能」。
- `[Accept]`：怎么算完成，一条一行，用 `GIVEN … WHEN … THEN …`。必须能实际验证。
- `[Open]`：还没定且会影响实现的问题；没有就写 `none`。不是 `none` 时不能写代码，块本身可以先提交。

可选字段 `[Touch]:`（写在 `[Accept]` 和 `[Open]` 之间）：允许改的文件，逗号分隔，例如 `src/client/list.js, tests/list.test.js`。多 agent 并行或改动面大时写上；写了就只改这些文件。

块放在仓库根目录的 `coop-ledger/`，按主题分文件，一个文件可以有多块。**块不能删除**：取消只改 `[Valid]` 和 `[State]`，删掉编号会让旧提交的 `Cooperate-block` 对不上。

`open` 的块缺 `[Out]`、`[Accept]`、`[Open]` 或还有占位符，`agents-cooperation/assets/coop-lint.sh` 会拒绝提交。旧块继续做之前先补上。

## 新建一个需求

```bash
bash agents-cooperation/assets/coop-new-block.sh -f search -t "标题" -a cursor-agent
```

把 `[Comments]`、`[Out]`、`[Accept]`、`[Open]` 的占位符换掉，再写代码。写法见 [references/example.md](references/example.md)，不要留着占位符，也不要照抄样例句子。

## 写代码时

- **不实现 `[Out]`。** 觉得该做，先问；同意后改块再改代码。
- **行为以 `[Accept]` 为准。** 没覆盖的情况先问，不要自己定默认值。
- **写了 `[Touch]` 就只改里面的文件。** 要动别的，先加进去并说明理由。
- **不顺手改进。** 重命名、抽函数、补日志、改格式都不是这条需求；记下来另建块。
- **变大了就拆块。** 超出原效果时停下来，不要在一个块里膨胀。

## 完成前

1. 逐条验证 `[Accept]`，没验证的写出来，不要默认通过。
2. 跑 lint，格式和占位符不对就提交不了：

```bash
bash agents-cooperation/assets/coop-lint.sh
```

3. 提交说明正文写做法，并写 `Skipped:` 说明故意没做什么。
4. 做完把状态改成 `done`；取消不要删块：

```bash
bash agents-cooperation/assets/coop-close.sh 3
bash agents-cooperation/assets/coop-cancel.sh 3 "取消原因"
```

改动面大、想确认没碰别的文件时，可以写 `[Touch]` 再跑：

```bash
bash agents-cooperation/assets/coop-check-scope.sh 3 --staged
```

## 接手已有需求

1. 只列还要做的块：`agents-cooperation/assets/get-index.sh`。
2. 看正文：`agents-cooperation/assets/coop-find.sh --id 3`。
3. 看引用提交：`agents-cooperation/assets/coop-log.sh 3`，再跑 `agents-cooperation/assets/coop-brief.sh 3` 建立全貌。
4. 有提交就从第 1 笔看到最后一笔，每笔先读说明再看自己的 diff：

```bash
git show -m --first-parent <完整 hash>
```

不要只看最新一笔，也不要用总 diff 代替逐笔查看。

5. 看完再写代码。和已有思路冲突时先问用户。`[Open]` 不是 `none` 时先问清楚。

## 钩子与自测

每个克隆启用一次：

```bash
git config core.hooksPath .githooks
```

- `pre-commit` 跑 `agents-cooperation/assets/coop-lint.sh`：格式、缺字段、占位符、删块都会拦。
- `commit-msg` 检查 `Cooperate-block` 的位置和编号、提交有没有正文、引用的块还有没有 `[Open]`。

改过脚本后跑 `agents-cooperation/assets/coop-selftest.sh`，它在临时仓库里执行，不碰当前工作区。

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

## Windows 与 OpenCode

Windows 用 Git Bash。PowerShell/cmd 下用 `coop.cmd`：

```bat
agents-cooperation\assets\coop.cmd lint
agents-cooperation\assets\coop.cmd new -f search -t "标题" -a cursor-agent
```

子命令：`index`、`find`、`new`、`close`、`cancel`、`log`、`brief`、`lint`、`selftest`、`check-msg`、`history`、`done`、`scope`。不要用 WSL 的 bash。

OpenCode 从仓库根目录启动，并加载 `skills` 目录。

完整样例见 [references/example.md](references/example.md)。规则以本文件为准，样例里的内容同样是举例。
