---
name: agents-cooperation
description: >-
  多个 agent 做新需求或继续已有需求时对齐目标，避免各写各的。用户提出新需求、说「建一个协作块」，或要接着做一条已有需求时使用。协作块用固定字段，只写需求效果；技能里的示例都是参考，不能照抄。做法由写代码的 agent 写进 git 提交说明和必要注释。提交作者写 agent 自己。参考了块时，提交末尾写 Cooperate-block: 编号。继续做时，若历史里有引用该块的提交，先跑 coop-brief.sh 看全貌，再从最早一笔到最新一笔逐笔 git show，看清需求是怎么做成的，再往下写。扫块只看 [Valid]: true 且 [State]: open。完成后用 coop-close.sh 改成 done，取消用 coop-cancel.sh。修 bug、改文档、改注释、改格式时不要用。
---

# 协作块

多个 agent 轮流改同一个仓库。协作块充当产品经理，只写这个需求要做成什么样。写代码的 agent 就是程序员，它的交付是三件：代码、必要且正确的注释、这次的 git 提交。

| 角色 | 是谁 | 写出什么 |
| --- | --- | --- |
| 产品经理 | 协作块 | 需求要实现的效果 |
| 程序员 | 正在写代码的 agent | 代码、必要注释、提交说明里的实现思路 |

`[Comments]` 不写实现步骤，不写改了哪些文件。思路写在提交说明正文里。

## 什么时候用

用在**新需求**上，也用在**继续做一条已有需求**上。用户这样说时才用：

- 「帮我做一个新需求」「这是一个新需求」
- 「建一个协作块」「建协作块」
- 明确要新增一块以前没有的能力
- 「继续做这个需求」「接着把这块做完」

修 bug、改文档、注释、文案、格式、笔误，以及没有新需求的小调整，不要用这个技能。

修 bug 时如果发现必须改掉某条需求的效果，先停下来问用户，由用户决定要不要改协作块。

## Windows

Windows 上用 Git for Windows 自带的 Git Bash。命令行示例里的 `bash ...` 在 Git Bash 里直接可用。若当前终端是 PowerShell/cmd，改用同目录下的 `coop.cmd`，它会把子命令转给 Git Bash：

```bat
.\.cursor\skills\agents-cooperation\assets\coop.cmd lint
.\.cursor\skills\agents-cooperation\assets\coop.cmd new -f search -t "标题" -a cursor-agent
.\.cursor\skills\agents-cooperation\assets\coop.cmd index
```

子命令对应：`index` 是 `get-index.sh`，`find` 是 `coop-find.sh`，`new` 是 `coop-new-block.sh`，`close` 是 `coop-close.sh`，`cancel` 是 `coop-cancel.sh`，`log` 是 `coop-log.sh`，`brief` 是 `coop-brief.sh`，`lint` 是 `coop-lint.sh`，`selftest` 是 `coop-selftest.sh`，`check-msg` 是 `coop-check-commit-msg.sh`，`history` 是 `coop-check-history.sh`，`done` 是 `coop-check-done.sh`。

也可以显式调用 `C:\Program Files\Git\bin\bash.exe`。不要把 `bash` 留给 WSL；WSL 和 Git Bash 的路径、换行和 Git 配置不同。钩子由 Git for Windows 自带的 `sh.exe` 执行，脚本和钩子由 `.gitattributes` 固定为 LF。

## 块格式

下面这一段是**参考样例**，用来看字段怎么排。编号、作者、分支、标题、效果正文都是举例。写到仓库里时，必须换成这条需求自己的内容，不要照抄样例。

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

字段顺序固定：`Index`、`Valid`、`State`、`Author`、`Title`、`GitBranch`、`Comments`。字段名顶格写，冒号用半角 `:`。`[Comments]` 续行缩进两个空格。

- `[Index]`：正整数，全目录唯一，不复用。用 `get-index.sh --next` 或 `coop-new-block.sh` 取号，不要手填。
- `[Valid]`：只有 `true` 和 `false`。`false` 表示需求取消，扫描时不读正文。
- `[State]`：`open`、`done`、`cancelled`。
  - `open`：还没做或正在做。默认扫块只看这个状态。
  - `done`：已经交付，保留供追溯，默认列表不再展示。
  - `cancelled`：需求取消，必须同时是 `[Valid]: false`。
- `[Author]`：写这个块的 agent 自己。在 Cursor 里写 `cursor-agent`，在 OpenCode 里写 `opencode-agent`。不要写用户的名字。后来改效果时，这里仍保留最初那个 agent。
- `[Title]`：这条需求的一句话，方便后来者判断是不是它。
- `[GitBranch]`：建块时的当前分支名。还没有就写 `null`。
- `[Comments]`：现在要达到的效果。效果变了就改成现在的文字，不要在下面追加变更记录。

一条块现在还需要继续做，必须同时满足 `[Valid]: true` 和 `[State]: open`。默认的 `get-index.sh`、关键词搜索都只看这种块。`done` 的正文仍可用 `coop-find.sh --id` 追溯；`cancelled` 只提示已废弃。

不要在 `[Comments]` 里顶格写 `[字段]:`，那会被看成下一块的开头。

块放在仓库根目录的 `agents-cooperation/`。按主题分文件，文件名是这条需求所属主题的短名，建块时现定，例如 `search.md`、`auth.md`。一个文件可以有多块。主题名跟着当前仓库走，技能不规定叫什么。

**块不能删除。** 需求取消时只把 `[Valid]` 改成 `false`、`[State]` 改成 `cancelled`，并在 `[Comments]` 第一行写明原因。删掉编号会让旧提交里的 `Cooperate-block` 对不上。旧块缺 `[State]` 时补一行 `[State]: open`，再按新格式处理。

## 新建一个需求

1. 效果没说清就先问。问的是「做成什么样算完成」。
2. 用脚本建块，作者传你自己的名字：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-new-block.sh -f search -t "这条需求自己的标题" -a cursor-agent
```

3. 把 `[Comments]` 里的占位符换成这条需求的效果。样例里的句子不能留。
4. 再写代码。注释按下一节写，只写必要且正确的。
5. 提交。格式见「提交说明」。

## 完成或取消

需求做完后，把状态改成 `done`，不要再手动改别的字段：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-close.sh 3
```

需求取消时不要删块，用脚本一次改好 `Valid`、`State` 和原因：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-cancel.sh 3 "客户不再需要这个功能"
```

`coop-cancel.sh` 会把 `[Valid]` 改成 `false`、`[State]` 改成 `cancelled`，并把原因写到 `[Comments]` 第一行。改完照样提交，并写 `Cooperate-block: 3`。

## 接手已有需求

不要先自己设计一套。按这个顺序：

1. 只列还需要做的块，不要打开 `done` 或 `false` 的正文：

```bash
bash .cursor/skills/agents-cooperation/assets/get-index.sh
```

2. 需要正文时再按编号打印。`done` 块仍可读；废弃块只会告诉你「已废弃」，不会把正文打出来：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-find.sh --id 3
```

3. 列出引用了这块的提交。脚本按时间从早到晚排，行尾锚死，避免 `3` 把 `30` 也搜出来：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-log.sh 3
```

4. 先跑一次交接摘要，建立全貌。它会给块正文、每笔提交的标题、提交说明和 diffstat：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-brief.sh 3
```

5. 如果列出了提交，就从第 1 笔看到最后一笔，一笔都不能跳。对每一笔先读提交说明，再看这一笔自己的 diff：

```bash
git show -m --first-parent <这一笔的完整 hash>
```

这给出的是这一笔相对它上一笔的改动。合并提交也看相对第一父提交的 diff，避免 diff 是空的。看完再执行下一笔。这样能看出需求是分几步做成的。不要只看最新一笔，也不要用第一笔到最后一笔的总 diff 代替逐笔查看，总 diff 把中间的改法盖住了。`coop-brief.sh` 只用来建立全貌，不能代替关键提交的完整 diff。

6. 全部看完再写代码，沿着已有步骤往下做。下一步会和已有思路冲突时，先告诉用户差在哪，等用户选。效果变了才改 `[Comments]`。没有任何提交引用这块时，按协作块里的效果从零开始。

提交前跑一次格式检查。它会拒绝「块被删掉」：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-lint.sh
```

## 钩子与自测

每个克隆启用一次仓库钩子：

```bash
git config core.hooksPath .githooks
```

启用后：

- `pre-commit` 会跑 `coop-lint.sh`，格式不对或删了块就提交不了。
- `commit-msg` 会检查 `Cooperate-block: 编号` 是否顶格、是否在提交说明末尾、编号是否存在。

改过脚本后跑一次自测。它在临时仓库里执行，不会碰当前工作区：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-selftest.sh
```

CI 还会跑 `coop-check-history.sh` 和 `coop-check-done.sh`，检查真实提交说明里的 `Cooperate-block`，以及每个 `done` 块是否至少有一笔引用提交。

## 提交说明

提交作者写 agent 自己，不要写成用户，也不要改 git config。只在这一次提交上指定作者。Cursor 用 `cursor-agent`，OpenCode 用 `opencode-agent`。

第一行是类型加一句专业说明，类型用 `feat`、`fix`、`refactor`、`docs`、`test`、`chore`。正文简明写出这次的思路：怎么做的、为什么这样。参考了协作块时，末尾一行一个编号，只写 Index：

```text
feat: 在已加载列表上按关键字过滤条目

输入变化时用当前关键字匹配标题和正文，空关键字直接返回原列表。
比较前把两边都转成小写，过滤只使用已经加载的数据，不再发请求。

Cooperate-block: 3
Cooperate-block: 4
```

```bash
git commit --author="cursor-agent <cursor-agent@local>"
```

不需要再提交一次把 commit 号写回协作块。

## 注释

注释是程序员交付的一部分，写必要的、正确的，详细到下一个人只读注释就知道这段保住哪条需求、哪里不能改。

- 函数注释写清作用、每个参数的含义和来源、返回值代表什么。
- 有坑的地方写明原因。
- 需要指路时写协作块编号。
- 不在注释里记「这次提交改了什么」。

```c
/*
 * @brief: 判断一条记录是否应留在过滤后的列表里。对应协作块 3。
 * @param: title    条目标题，来自已经加载的列表数据
 * @param: body     条目正文，来自已经加载的列表数据
 * @param: keyword  用户刚输入的关键字；空字符串表示不过滤，来自搜索框当前文本
 * @retval: 1 留在列表里；0 隐藏。调用方据此重画列表
 */
```

## OpenCode

仓库根目录的 `opencode.json` 把 `.cursor/skills` 注册给 OpenCode。从仓库根目录启动 OpenCode，就能加载这个技能。技能里的命令仍使用 `.cursor/...` 路径。

完整参考样例见 [references/example.md](references/example.md)。那个文件里的需求内容同样是举例，不要抄进仓库。
