# Signcast

商业显示设备远程管控系统。面向商场、酒店中的广告屏和信息发布屏，完成画面下发、本地播放、触摸点击和观众兴趣分析。

仓库名 `sign-cast`。`sign` 指商业显示屏，`cast` 指把画面投到屏上。

> 面向 AI / 代码代理的开发说明在 [AGENTS.md](AGENTS.md)。README 面向人，AGENTS.md 是代理执行时的入口；改架构、协议和验收方式时两边同步更新。

## 项目背景

商场和酒店里的广告屏、信息发布屏数量多、位置散。节目更换常靠人工到现场用 U 盘拷贝，屏幕是否在线、当前播的是哪一套素材，需要逐台查看。观众点过哪些广告没有记录，下一轮内容只能凭经验更换。断网或设备重启后，如果本地没有保留节目，屏幕就会空着。

Signcast 用三端解决这件事：

- **设备端**运行在正点原子 i.MX6ULL 开发板的 Linux 上，负责显示、触摸和本地播放。
- **服务端**运行在阿里云 Linux 主机上，负责设备接入、指令转发和点击数据汇总。
- **管理端**运行在 Windows 电脑上，用 Qt 完成设备管理、素材推送和兴趣查看。

三端源码放在同一个 Git 仓库里，运行在三台不同的机器上。Windows 上修改代码并运行管理端；阿里云上只拉取并运行服务端；开发板上只运行交叉编译好的设备端程序。Git 用来同步源码。

## 与 screen-fleet-pilot 的关系

本项目是 [screen-fleet-pilot](https://github.com/pipi-can/screen-fleet-pilot) 的毕业设计重构和优化版。原项目作为参考基线，`sign-cast` 按任务书重新组织三端，并补齐点击互动、观众兴趣分析、离线点击补报和 OTA 回退等能力。

| 方向 | 原项目 | Signcast 的目标 |
| --- | --- | --- |
| 设备显示 | Qt QML + `linuxfb` 播放器 | 显示进程直接操作 Linux Framebuffer，减少设备端依赖 |
| 背光与触摸 | 以播放为主 | 背光可调，触摸点击区域和详情切换是核心功能 |
| 点击分析 | 没有点击采集、聚合和大模型分析 | 本地点击队列、离线补报、按素材/热点/时段汇总 |
| 智能分析 | 无 | 服务端调用大模型，生成可核对的内容调整建议 |
| 离线可靠性 | 有本地 playlist / schedule 基础 | 明确本地缓存、原子写入、重启恢复和点击幂等上报 |
| OTA | MD5 校验 + 安装脚本 | SHA-256、暂存目录、原子替换、健康检查、失败回滚 |
| 工程结构 | 有构建产物、`.bak`、重复目录、缺少测试 | 干净的源码树、统一协议、测试、CI、可重复构建 |
| 管理端 | Qt 6 QML | Qt 6 + C++17；UI 技术（QML/Widgets）在 M3 前确认，不混用 |

“优化”不等于堆功能。优先保证任务书要求、可演示、可验收、代码清楚。


## 应用的技术

| 位置 | 技术 | 在本项目中的作用 |
| --- | --- | --- |
| 设备端 | Linux Framebuffer | 把下发的图片显示到 RGB 液晶屏 |
| 设备端 | Linux 背光接口 | 按指令调节屏幕亮度 |
| 设备端 | 双进程与 Unix 域套接字 | 后台进程负责网络和下载，显示进程负责画面和触摸，两者在本机通信 |
| 设备端 | 本地文件与 SQLite | 保存素材和点击记录，断网后继续播放，网络恢复后再上报 |
| 服务端 | TCP 长连接与 JSON | 维持管理端和各终端的连接，转发注册、状态、推送、定时播放、截屏和升级指令 |
| 服务端 | SQLite | 保存设备、分组、素材、播放任务和点击汇总 |
| 服务端 | 大模型接口 | 按素材、热点和时段分析观众兴趣，给出可供核对的内容调整建议 |
| 管理端 | Qt | 浏览设备、按设备或分组推送、定时播放、下发固件、查看兴趣结果 |

设备端在 Ubuntu 20.04 上用 Linaro 工具链交叉编译。管理端使用 Qt。服务端运行在 Linux 上。数据记录使用 SQLite。

硬件为一台开发用电脑、一块正点原子 i.MX6ULL 开发板、一块带触摸功能的 RGB 液晶屏，以及一台运行服务端的 Linux 云主机。

## 三段实现方式

三端通过服务端交换 JSON 消息。管理端和开发板都只与服务端通信。共用的消息字段放在 `protocol/`，三端引用同一份格式，避免各自定义后对不上。

一次下发的路径是：管理端把素材和播放任务发给服务端，服务端转给目标设备，设备端下载到本地后再切换画面。观众点击后，设备端先在本地记一笔，网络可用时上报服务端；服务端汇总并生成兴趣建议，管理端再把结果展示出来。

### 设备端 `src/device/`

运行在 i.MX6ULL 的 Linux 上，采用双进程。

后台进程负责向服务端注册、周期发送心跳、下载素材、执行定时任务，并在网络恢复后补报点击记录。显示进程负责把图片经 Framebuffer 画到 RGB 屏上，并按指令调节背光。播放画面预先划分可点击区域，观众点中广告后立即切换到对应详情。

两个进程通过 Unix 域套接字通信。画面显示只依赖已经下载到本地的素材。断网或重启后，显示进程继续播放最近一次下发的内容。

远程截屏时，显示进程读取当前 Framebuffer 画面，交由后台进程上传服务端。固件升级前先做完整性校验，校验通过后才替换程序；校验失败或升级失败时，设备继续运行升级前的版本。

### 服务端 `src/server/`

运行在阿里云 Linux 主机上。进程为管理端和每一台终端各保持一条 TCP 长连接，消息体为 JSON。

服务端转发六类事务：设备注册、状态上报、内容推送、定时播放、远程截屏、固件升级。设备可以归入分组，推送和定时任务可以发给单台设备，也可以发给一组设备。

点击记录上报后，按素材、热点位置和时段写入 SQLite 并做汇总。汇总结果调用大模型，生成观众兴趣说明和内容调整建议。建议与原始统计一并保存，供使用该系统的人员核对后再修改广告。

### 管理端 `src/client/`

运行在 Windows 上，界面使用 Qt。

管理员可以浏览设备及其在线状态，按单台或按分组推送素材，设置定时播放，下发固件，查看远程截屏，并阅读服务端返回的兴趣分析和调整建议。管理端不保存终端的播放文件，素材文件经服务端转发后由设备端落盘。

## 预计实现效果

1. 开发板经 Framebuffer 稳定显示下发的图片，背光亮度可由程序调节。
2. 管理端支持按设备或按分组推送，支持定时播放。断网或重启后，终端继续播放最近一次下发的内容。
3. 广告画面可以点击，点中后立即进入对应详情。点击记录先存在终端本地，网络恢复后上报。服务端按素材、热点和时段汇总观众兴趣，并给出可供核对的内容调整建议。
4. 管理端可以查看设备状态和远程截屏。固件升级带完整性校验，升级失败时设备仍运行升级前的版本。对用户点击数据调用大模型进行分析，结果可在管理端查看。

现场按下面的顺序验收：向屏幕推送一张广告并调节亮度；拔掉网络，确认画面仍在播放；点击广告，确认进入详情；恢复网络后，在管理端看到这条点击和兴趣建议；再送一个未通过校验的升级包，确认设备仍运行升级前的程序。

## 任务书要求与实现映射

| 任务书要求 | 代码落点 | 验收方式 |
| --- | --- | --- |
| i.MX6ULL 上打通 LCD，图片经 Framebuffer 显示，背光可调 | `src/device/display/` | 推送广告并调节亮度 |
| 双进程：后台负责网络/下载，显示负责画面/触摸，Unix 域套接字通信 | `src/device/agent/`、`src/device/display/` | 断网后画面继续播放，点击进入详情 |
| 服务端维护 TCP 长连接，JSON 转发注册、状态、推送、定时、截屏、升级 | `src/server/`、`protocol/` | 管理端和设备模拟器联调 |
| Qt 管理端：设备浏览、按设备/分组推送、定时播放、固件下发 | `src/client/` | Windows 上完成一次推送和升级 |
| 画面可点击区域，点击后切详情；点击记录本地保存，恢复网络后上报 | `src/device/`、`protocol/` | 拔网点击，恢复后管理端可见 |
| 按素材、热点、时段汇总点击，调用大模型生成兴趣结果和调整建议 | `src/server/`、`src/client/` | 管理端看到统计和兴趣建议 |
| 素材本地保存，断网或重启后继续播放最近内容 | `src/device/` | 拔网、重启后仍能播放 |
| 固件升级完整性校验，失败回退到升级前版本 | `src/device/`、`src/server/` | 下发坏包后仍运行旧版本 |

任务书还要求开题报告、英文文献翻译、系统源码与使用说明、毕业设计说明书；这些论文材料不放进代码仓库。

## 目录

```text
sign-cast/
├── AGENTS.md     AI / 代码代理的开发说明
├── src/
│   ├── device/   设备端，Linux，运行在 i.MX6ULL。目前是空目录
│   ├── server/   服务端，Linux，运行在阿里云。目前是空目录
│   └── client/   管理端，Windows，Qt。目前是空目录
├── protocol/     三端共用的 JSON 消息格式
├── tools/        设备模拟器、固件打包、压测脚本
├── docs/         运行、部署、验收和设计说明
└── README.md
```

## 仓库现状

<!-- ponytail 六个技能已放进 .cursor/skills，和协作技能、frontend-design 放在一起。三端源码仍然还没加入。 -->
<!-- 三端空目录已放到 src/ 下。协议目录和三端源码仍然还没写。 -->
当前仓库先放项目说明、`AGENTS.md`、`.cursor/skills` 里的技能、CI 配置，以及 `src/device`、`src/client`、`src/server` 三个空目录。三端源码和 `protocol/` 还没加入。下面先写克隆后必须完成的协作环境步骤；三端代码加入后，再在对应目录补构建和运行说明。

## 克隆后先做

### 1. 克隆并进入仓库

```bash
git clone git@github.com:pipi-can/sign-cast.git
cd sign-cast
```

Windows 上用 Git Bash 执行下面的命令。需要 Git 和 Git Bash（或 Linux/macOS 的 Bash 4+）；脚本使用常见的 `find`、`awk`、`sed`、`grep`，不依赖 Python 或 Node。

### 2. 每个克隆启用一次钩子

```bash
git config core.hooksPath .githooks
git config --get core.hooksPath
```

最后一条应输出 `.githooks`。这条配置只对当前克隆生效，不会提交到仓库。

启用后：

- `pre-commit` 会在提交前跑 `coop-lint.sh`，检查协作块格式、占位符、缺字段和删除。
- `commit-msg` 会检查 `Cooperate-block: 编号` 是否顶格、是否在提交说明末尾、编号是否存在、提交有没有正文，以及被引用的块还有没有未决的 `[Open]`。

### 3. 验证协作脚本

```bash
bash .cursor/skills/agents-cooperation/assets/coop-lint.sh -q
bash .cursor/skills/agents-cooperation/assets/coop-selftest.sh
```

还没有协作块时，`coop-lint.sh` 会跳过；`coop-selftest.sh` 会在临时仓库里跑完整回归测试，应全部通过。CI 会在 Linux 和 Windows 上各跑一遍：协作块格式、脚本自测、提交说明里的 `Cooperate-block`，以及每个 `done` 块是否至少有一笔引用提交。

### 4. 选择编辑器或 agent

- **Cursor**：打开仓库根目录，`.cursor/rules` 和 `.cursor/skills` 自动生效；`AGENTS.md` 作为项目说明补充。
<!-- 技能目录没变，仍是 opencode.json 里的 .cursor/skills。这里补上新增的技能 ID，避免只写 agents-cooperation。 -->
- **OpenCode**：从仓库根目录启动。OpenCode 会读取根目录的 `AGENTS.md`；`opencode.json` 把 `.cursor/skills` 注册为技能目录。技能 ID 有 `agents-cooperation`、`code-review`、`frontend-design`，以及 `ponytail`、`ponytail-review`、`ponytail-audit`、`ponytail-debt`、`ponytail-gain`、`ponytail-help`。刚克隆或改过配置后，重启一次 OpenCode。
- 不要从子目录启动 OpenCode。`skills` 是相对当前工作目录解析的，从子目录启动会找不到技能。

### 5. Windows 环境

Git for Windows 自带 Git Bash，脚本可以直接跑。不要用 WSL 的 bash，也不要在 PowerShell 里直接执行 `bash`，除非确认它指向的是 Git Bash。

在仓库根目录用 `cmd.exe` 运行：

```bat
.\.cursor\skills\agents-cooperation\assets\coop.cmd lint
.\.cursor\skills\agents-cooperation\assets\coop.cmd selftest
.\.cursor\skills\agents-cooperation\assets\coop.cmd history
.\.cursor\skills\agents-cooperation\assets\coop.cmd done
.\.cursor\skills\agents-cooperation\assets\coop.cmd index
.\.cursor\skills\agents-cooperation\assets\coop.cmd scope 3
```

`coop.cmd` 会自动查找 Git Bash，并把子命令转给对应的 `.sh`。支持 `index`、`find`、`new`、`close`、`cancel`、`log`、`brief`、`lint`、`selftest`、`check-msg`、`history`、`done`、`scope`。

如果已经是在 Git Bash 里，继续用文档里的 `bash .cursor/...` 即可。PowerShell 里也可以显式调用：

```powershell
& "C:\Program Files\Git\bin\bash.exe" .cursor/skills/agents-cooperation/assets/coop-lint.sh
```

如果 `where.exe bash` 指向 WSL，或者提示找不到 `bash`，把 `C:\Program Files\Git\bin` 加到 PATH，或者在 Cursor 里把默认终端切成 Git Bash（命令面板搜索 `Terminal: Select Default Profile`），然后重启编辑器。

Git 钩子在 Windows 上由 Git for Windows 自带的 `sh.exe` 执行。`.gitattributes` 已经把脚本和钩子固定为 LF；如果钩子报 `No such file or directory`，先执行一次 `git add --renormalize .`。

### 6. 新建一个需求

```bash
bash .cursor/skills/agents-cooperation/assets/coop-new-block.sh -f 主题 -t "需求标题" -a opencode-agent
```

`-a` 在 Cursor 里写 `cursor-agent`，在 OpenCode 里写 `opencode-agent`。第一次建块时脚本会自动创建 `agents-cooperation/`。建好后替换 `[Comments]`、`[Out]`、`[Accept]`、`[Open]` 里的占位符：

- `[Out]`：这次明确不做什么，至少一条。
- `[Accept]`：做成什么样算完成，一条一行，用 `GIVEN/WHEN/THEN`。
- `[Open]`：还没定、会影响实现的问题；没有就写 `none`。

`[Open]` 不是 `none` 时不要写代码，先把问题问清楚。效果没说清时，一次问一个问题，最多 5 个，最后回放一遍让用户确认。

`[Touch]` 是可选的：多 agent 并行或改动面大时，写上允许改的文件（逗号分隔，放在 `[Accept]` 和 `[Open]` 之间），提交前可以跑范围检查。

需求做完后把状态改成 `done`：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-close.sh 编号
```

需求取消时不要删块：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-cancel.sh 编号 "取消原因"
```

`coop-cancel.sh` 会把 `[Valid]` 改成 `false`、`[State]` 改成 `cancelled`，并把原因写到 `[Comments]` 第一行。

### 7. 接手已有需求

先只列还需要做的块：

```bash
bash .cursor/skills/agents-cooperation/assets/get-index.sh
```

需要正文时按编号打印。`done` 块仍可追溯，废弃块不会展示正文：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-find.sh --id 编号
```

列出引用了这块的提交，并先看交接摘要：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-log.sh 编号
bash .cursor/skills/agents-cooperation/assets/coop-brief.sh 编号
```

`coop-brief.sh` 只用来建立全貌，不能代替完整 diff。对每一笔提交仍要执行：

```bash
git show -m --first-parent <这一笔的完整 hash>
```

从第 1 笔读到最后一笔，先看提交说明，再看这一笔自己的 diff，读完再写后续代码。不要只看最新一笔。如果块里的 `[Open]` 不是 `none`，先问清楚，不要接着写。

### 8. 提交约定

提交作者写 agent 自己，不要写成用户，也不要改全局 Git 配置：

```bash
git commit --author="cursor-agent <cursor-agent@local>"
git commit --author="opencode-agent <opencode-agent@local>"
```

第一行是类型加一句专业说明，类型用 `feat`、`fix`、`refactor`、`docs`、`test`、`chore`。正文写清实现思路：怎么做的、为什么这样。末尾先写 `Skipped:` 说明这次故意没做什么，再写引用的协作块：

```text
feat: 在已加载列表上按关键字过滤条目

说明怎么做的、为什么这样。

Skipped: 没加排序、分页和高亮，没改后端接口。
Cooperate-block: 3
Cooperate-block: 4
```

改动面大、写了 `[Touch]` 时，先 `git add`，再查这次要提交的范围：

```bash
bash .cursor/skills/agents-cooperation/assets/coop-check-scope.sh 编号 --staged
```

超范围的文件要么删掉，要么加进 `[Touch]` 并说明原因。默认只提醒；加 `--strict` 时有超范围就退出 1。不加 `--staged` 时会连未提交的其它改动一起算。

修 bug、改文档、改注释、改格式、改文案时不要建协作块；只有新需求或继续已有需求时才用。

### 9. 常见问题

- **提交时钩子没跑**：检查 `git config --get core.hooksPath` 是否输出 `.githooks`，并确认 `.githooks/pre-commit`、`.githooks/commit-msg` 有执行权限。
- **脚本提示不在 git 仓库里**：在仓库内部执行，脚本用 `git rev-parse` 定位根目录。
- **OpenCode 里看不到技能**：从仓库根目录启动，并确认根目录有 `opencode.json`；改完后重启 OpenCode。
- **Windows 检出后脚本跑不起来**：`.gitattributes` 已把脚本固定为 LF。如果旧工作区已经有 CRLF，执行一次 `git add --renormalize .` 再提交。
- **确实要跳过钩子**：可以执行 `git commit --no-verify`，但不建议；跳过后的协作块和追溯链要自己保证正确。
