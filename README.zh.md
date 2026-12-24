# PW Server — Windows

[Português](README.md) | [English](README.en.md) | **中文**

完美世界 1.5.3 服务器源代码，已移植为可在 Windows 上原生运行（32 位，MinGW）。
自带的管理程序 `pwserver.exe` 在一个控制台窗口中启动所有服务，使用方式类似
Minecraft 服务器：一个 `server.properties` 文件加控制台命令。控制台、公告、日志和
`server.properties` 支持葡萄牙语、英语和中文（选项 `language`）。

> [!WARNING]
> **不建议用于正式运营。** 真人测试仅限少量玩家同时在线。2.7 版通过了最多 1500 名模拟
> 玩家的压力测试，没有掉线，但测试在服务器本机上进行，只开启主地图，且仅持续数分钟。
> 请用于学习、测试和小型服务器，并做好备份。
>
> **请使用最新版本。** 3.1 及之前的版本，玩家组队时地图会崩溃；2.0 至 2.6 版在玩家很多时
> 也会崩溃（测试中约 500 人）。

**从零开始？** 请看[分步教程](docs/TUTORIAL.zh.md)：编译、组装服务器文件夹、配置客户端
并进入游戏。

服务器管理员指南（命令、设置、日志、文件）见
[win32/README-zh.txt](win32/README-zh.txt)，它也包含在成品文件夹（`dist`）中。

**遇到错误？** 请看[故障排除](docs/TROUBLESHOOTING.zh.md)：消息、可能的原因和处理方法。

各版本的变化：[docs/CHANGELOG.zh.md](docs/CHANGELOG.zh.md)。

## 客户端与世界数据（gamed）

游戏客户端和 `gamed` 文件夹（世界数据）不属于本仓库。两者均已为本服务器准备好，
可从 MediaFire 下载：

| 下载 | 大小 | 说明 |
|---|---|---|
| [Perfect World - 2.5.zip](https://www.mediafire.com/file/xh9v3dftlqtqaen/Perfect_World_-_2.5.zip/file) | 13.39 GB | 游戏客户端 |
| [gamed.zip](https://www.mediafire.com/file/pw0tnmilm8itiql/gamed.zip/file) | 1 GB | 世界数据，解压到 `pwserver.exe` 旁边 |

客户端文字为葡萄牙语。`language` 选项只改变服务器，不改变客户端。

要确认下载完整，请核对 SHA-256（在 PowerShell 中：
`Get-FileHash "Perfect World - 2.5.zip"`）：

```
490e098dca13748c3135586c41cafdc4c82d3c57b6605c6edc00c6881571f2ff  Perfect World - 2.5.zip
e306a2386fe5e2e6261110ebf2d1c9f5722e33522dc28da1ed7fced0da34d89d  gamed.zip
```

客户端版本号与服务器版本号不同步：客户端 2.5 是当前版本，适用于服务器 3.2。

安装方法：[教程第 5 步](docs/TUTORIAL.zh.md#5-组装服务器文件夹)（服务器）和
[第 7 步](docs/TUTORIAL.zh.md#7-配置客户端)（客户端）。

### 编辑客户端和服务器

要编辑数据（`elements.data`、`tasks.data`、商城、`.pck` 包等），推荐使用
[MyAceEditor](https://github.com/ipasetto/MyAceEditor)，一款免费的开源编辑器
（GPL-3.0）。它由其他作者开发，不属于本项目。

> [!IMPORTANT]
> **编辑客户端的包（`.pck` 或 `.pkx`）之前，请先复制一份。** 为节省空间，同一个包内
> 内容相同的文件共用同一份数据。MyAceEditor 和客户端更新器可以正确处理，解包后重新
> 打包也是安全的；但直接在原文件上覆盖写入的编辑器，可能会同时改动与其相同的文件。

## 在 Windows 上编译

1. 安装 [MSYS2](https://www.msys2.org)（默认文件夹 `C:\msys64`）。
2. 运行一次 `win32\setup-msys2.bat`：它会安装 MINGW32 环境的 GCC、CMake、Ninja 和
   所需的库（OpenSSL、PCRE2、libiconv、libxml2、SQLite、zlib、Python）。
3. 运行 `build.bat`。

结果位于 `build-win32\`：

| 文件夹 | 内容 |
|---|---|
| `build-win32\bin\` | 编译好的可执行文件 |
| `build-win32\dist\` | 可直接复制使用的服务器：`pwserver.exe`、`bin\`、`templates\`、`README-zh.txt`（以及 `LEIA-ME.txt`、`README-en.txt`）、`LICENSE` |

只重新编译一部分时，可在 MINGW32 shell 中直接使用 Ninja，例如
`ninja -C build-win32 -j 6 gs glinkd dist`。请限制并行任务数（`-j`）：全部并行编译会
占用大量内存。

`gamed` 文件夹（世界数据）不属于代码：见 README-zh.txt 中的“世界数据”。

## 结构

| 文件夹 | 内容 |
|---|---|
| `cnet/` | 网络服务：`gdeliveryd`、`glinkd`、`gamedbd`、`gfactiond`、`uniquenamed`、`logservice`，以及 gs 的网络部分（`gamed/`） |
| `cgame/` | 地图服务器 `gs`（`cgame/gs/`）及其库 |
| `share/`、`iolib/`、`PWSL/` | 公共库（GNET 网络、线程、配置） |
| `cskill/` | 技能 |
| `win32/compat/` | 所有服务使用的 POSIX → Windows 兼容层（套接字、`poll`、`fork`、信号、定时器等） |
| `win32/include/` | 供 MinGW 使用的 POSIX 替代头文件 |
| `win32/pwserver/` | 管理程序 `pwserver.exe` |
| `win32/templates/` | 复制到 `dist\templates` 的服务配置 |
| `win32/tools/` | 编译工具（`itemdb.exe`、ELF→COFF 汇编转换器） |
| `win32/dist.cmake` | 组装 `dist` 文件夹 |
| `CMakeLists.txt`、`build.bat` | Windows 编译 |

### pwserver

| 文件 | 职责 |
|---|---|
| `main.cpp` | 启动和控制台循环 |
| `console.cpp/.h` | `help` 以及各命令的处理 |
| `players.cpp/.h` | 针对玩家的命令：`give`、`gold`、`unstuck`、`tp` |
| `clans.cpp/.h` | 帮派命令（`clan`）：从 gamedbd 读取，并以帮主身份通过 gfactiond（`cnet/gfaction/factionadminop.hrp`）进行更改 |
| `actions.cpp/.h` | 根据各服务的标记行生成 `jogadores`（玩家）、`gm` 和 `chat` 日志的文字 |
| `events.cpp/.h` | 经验和掉落活动 |
| `schedule.cpp/.h` | 定时活动（`events`、`event-schedule`）和自动公告（`notices`、`avisos.txt`） |
| `backup.cpp/.h` | 账号、角色和名称的备份（`backup` 命令和 `backup-interval` 自动备份），附 `RESTORE.txt` |
| `templates.cpp/.h` | `templates export` / `templates apply`：各职业的初始角色 |
| `bans.cpp/.h` | 按账号、电脑（hwid）和 IP 封禁（`ban`、`ban-hwid`、`ban-ip`、`unban`、`bans`） |
| `shutdown.cpp/.h` | `announce`，以及带倒计时的重启和关闭（`reboot`、`exit <时间>`、`restart-schedule`） |
| `updater.cpp/.h` | 客户端更新器：`update` 命令、签名发布，以及供游戏 patcher 访问的 HTTP 服务器 |
| `services.h` | 各服务：工作文件夹、生成 `gamesys.conf`、启动和停止顺序、看门狗、地图、读取各服务的输出 |
| `mapnames.h` | 地图名称，在 `gamed\maps.txt` 不存在时用于创建它 |
| `auth.h` | 内置 auth（替代 `gauthd`）：登录（含封禁）、在线列表、邮件、元宝 |
| `accounts.h` | 账号数据库 `accounts.db`（SQLite）；格式见 [ACCOUNTS-DB.zh.md](win32/pwserver/ACCOUNTS-DB.zh.md) |
| `lang.h`、`lang.cpp` | 翻译：以代码中的葡萄牙语文字为键，`T()` 返回英文或中文 |
| `gnet.h` | GNET 网络格式和对各服务的单次 RPC |
| `props.h` | `server.properties`（选项、分区和说明）以及 INI 文件编辑 |
| `common.h` | 头文件、工具函数和日志（控制台、`logs\latest.log` 和 `logs\` 的每日文件） |

## 移植要点

- **配置：** pwserver 每次启动都会根据 `templates\` 重新创建
  `run\<服务>\gamesys.conf`。永久修改请放在 `win32/templates/`（代码）或
  `templates\`（已安装的服务器）。
- **gs ↔ glinkd 通信：** Linux 上使用 unix 套接字；Windows 上使用本地 TCP，并开启
  `tcp_nodelay`。
- **glinkd 发送间隔：** 动态调整，由 `sender_interval_steps` 行决定（见
  README-zh.txt）。glinkd 的时钟以 10 毫秒为步长。
- **pwserver 发给 gs 的命令：** 通过 gdeliveryd 使用 `GMSetGameAttri`。属性 230
  （`unstuck`）和 231（`tp`）为 pwserver 专用：只转发给 gs，不保存。
- **`give` 的物品：** 物品内容由 gs 自身生成
  （`gs.exe --itembody <elements.data> <id>`），因此在邮件中就能看到属性。
- **`templates`：** 各职业每级的属性和技能列表也由 gs 提供
  （`gs.exe --modelinfo <elements.data>`）。
- **服务中的 `server.properties` 选项：** pwserver 通过环境变量传递服务所需的选项
  （`PW_LOG_ACTIONS`、`PW_BLOCKED_REGIONS`、`PW_COMBAT_SWAP_OFF`、
  `PW_BLOCKED_CLASSES`、`PW_MAX_LEVEL`、`PW_PK_MIN_LEVEL`、`PW_REFINE_MAX`、`PW_SIGNIN_OFF`、`PW_AUTO_POT_ITEMS`、
  `PW_LANG` 等），在 `cgame/gs/config.h`、`cgame/gs/playertemplate.cpp` 和
  gdeliveryd 中读取。`pk-mandatory` 对应 gdeliveryd 的 `gamesys.conf` 中的 `pvp`。
- **语言：** pwserver 的新文字需要在 `lang.cpp` 中添加一行；玩家操作的文字在
  `cgame/gs/actionlang.h` 中。没有翻译的文字以葡萄牙语显示。
- **日志：** pwserver 读取各服务的输出并分类写入 `logs\`。操作以标记行的形式出现在
  服务输出中：`@@act`（gs，文字在 `cgame/gs/actionlog.h` 中生成）、`@@gm` 和 `@@fl`
  （GM 记录和 “formatlog”，镜像自 `cnet/logclient/glog.cpp` 和
  `share/common/log.h`）、`@@mail`（gamedbd），以及 glinkd 和 gfactiond 的 `chat :`
  行。pwserver 在 `win32/pwserver/actions.cpp` 中翻译这些行；它们不会写入服务的普通
  日志。
- **封禁：** 每次登录时，auth 向 gdeliveryd 发送该账号的 `QueryUserForbid_Re`：有封禁
  时，gdeliveryd 拒绝登录并向玩家显示原因和时间（`AnnounceForbidInfo`）；没有封禁时，
  空列表会清除它之前保存的内容。
- **客户端更新器：** pwserver 通过 HTTP 以游戏 patcher 可读取的格式提供文件
  （RSA/SHA-1 签名的列表、base64 文件名、zlib 压缩的文件）。格式说明见
  `win32/pwserver/updater.cpp` 开头。

## Linux

本仓库只能在 Windows 上编译。原来的 Linux 编译文件（Makefile 和脚本）已移除，仍保留在
git 历史中。

## 许可证

本项目创建的部分是自由软件，采用
[GNU 通用公共许可证第 3 版](LICENSE)（GPL-3.0）：

- 管理程序 `pwserver`（`win32/pwserver/`）；
- Windows 兼容层（`win32/compat/`、`win32/include/`）；
- 编译工具和脚本（`win32/tools/`、`win32/dist.cmake`、`win32/setup-msys2.bat`、
  `build.bat`、`CMakeLists.txt`）；
- 文档（`README*.md`、`docs/`、`win32/LEIA-ME.txt`、`win32/README-*.txt`）；
- 本项目对原始代码所做的修改。

Copyright (C) 2026 dolan2shiesty 及贡献者。

**完美世界服务器的原始代码**（仓库的其余部分，如 `cnet/`、`cgame/`、`share/`、
`iolib/`、`PWSL/`、`cskill/` 以及 `win32/templates/` 中的配置）归其各自的所有者所有，
**不**受本许可证保护：本项目对其没有任何权利，也无法授权。
