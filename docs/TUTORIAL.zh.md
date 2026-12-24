# 教程：从源代码到运行服务器

[Português](TUTORIAL.md) | [English](TUTORIAL.en.md) | **中文**

逐步说明如何在 Windows 上编译服务器、组装服务器文件夹、进入游戏以及日常维护。

**目录**

1. [准备工作](#1-准备工作)
2. [下载代码](#2-下载代码)
3. [安装工具（MSYS2）](#3-安装工具msys2)
4. [编译](#4-编译)
5. [组装服务器文件夹](#5-组装服务器文件夹)
6. [首次启动](#6-首次启动)
7. [配置客户端](#7-配置客户端)
8. [通过互联网游戏](#8-通过互联网游戏)
9. [日常维护](#9-日常维护)
10. [更新服务器](#10-更新服务器)
11. [常见问题](#11-常见问题)
12. [修改代码的说明](#12-修改代码的说明)

---

## 1. 准备工作

- 64 位 Windows 10 或 11。
- 约 10 GB 可用空间用于代码和编译，另加世界数据的空间（约 3 GB）。
- [Git for Windows](https://git-scm.com/download/win)。
- [MSYS2](https://www.msys2.org)（编译器；见第 3 步）。
- 与客户端版本相同（完美世界 1.5.3）的服务器的**世界数据**（`gamed` 文件夹）。它不
  属于代码。
- 游戏**客户端**，其 `elements.data` 和 `tasks.data` 须与服务器相同（见
  [第 5 步](#5-组装服务器文件夹)）。

> 已为本服务器准备好的客户端和 `gamed` 文件夹可从 MediaFire 下载：
> [Perfect World - 2.5.zip](https://www.mediafire.com/file/xh9v3dftlqtqaen/Perfect_World_-_2.5.zip/file)
> （13.39 GB；解压后另需约 14 GB）和
> [gamed.zip](https://www.mediafire.com/file/pw0tnmilm8itiql/gamed.zip/file)
> （1 GB；解压后另需约 2.3 GB）。详情见
> [README](../README.zh.md#客户端与世界数据gamed)。
>
> 要编辑这些数据，推荐使用 [MyAceEditor](https://github.com/ipasetto/MyAceEditor)。
> 请先阅读[关于包文件的提示](../README.zh.md#编辑客户端和服务器)。

## 2. 下载代码

> **不想编译？** 在
> [Releases](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/releases)
> 下载最新版本的成品 zip，解压到一个文件夹，然后直接跳到
> [第 5 步](#5-组装服务器文件夹)。第 2 至 4 步仅适用于要编译代码的人。

仓库是公开的。在终端（命令提示符、PowerShell 或 Git Bash）中运行：

```
git clone https://github.com/dolan2shiesty/Perfect-World-Windows-Server.git PWServer
```

> 请使用路径中不含中文或重音字符的文件夹，例如 `C:\PW\PWServer`。

## 3. 安装工具（MSYS2）

1. 从 <https://www.msys2.org> 下载并安装 MSYS2，使用默认文件夹 `C:\msys64`。
2. 在代码文件夹中双击 `win32\setup-msys2.bat`。它会安装编译器（32 位 GCC）、CMake、
   Ninja 以及服务器使用的库，可能需要几分钟。

如果 MSYS2 在其他文件夹，请在运行 `.bat` 之前把环境变量 `MSYS2_ROOT` 设为其路径。

## 4. 编译

双击 `build.bat`（或在代码文件夹的终端中运行）。

- 首次编译较慢（视电脑而定，20 分钟到一个多小时）。之后只重新编译有改动的部分。
- 结束时显示 `[build] OK`。

结果位于 `build-win32\dist\`，已是服务器的文件夹结构：

```
build-win32\dist\
  pwserver.exe     服务器管理程序
  bin\             各服务（gs、glinkd、gdeliveryd、gamedbd 等）
  templates\       各服务的配置
  README-zh.txt    命令和文件指南（LEIA-ME.txt：葡萄牙语，
                   README-en.txt：英语）
  LICENSE          许可证（GPL-3.0）
```

> 如果电脑卡死或变得很慢，请限制并行编译：`build.bat -j 4`。

## 5. 组装服务器文件夹

1. 创建服务器文件夹，例如 `C:\PW\Server`，并把 `build-win32\dist\` 的全部内容复制
   进去。
2. 把 **`gamed`** 文件夹（世界数据）复制到其中，放在 `pwserver.exe` 旁边。Linux 服务器
   的 `gamed` 文件夹无需修改即可使用：pwserver 会自动修正 `gs.conf` 和
   `gsalias.conf` 中的 Linux 路径（原文件保留为 `*.linux`）。
3. **数据必须与客户端一致。** `gamed\config\elements.data` 和
   `gamed\config\tasks.data` 必须与客户端（`element\data\`）相同。版本不同会导致经验和
   物品错误，客户端也可能退出。不确定时，把客户端的文件复制到 `gamed\config\`（保留
   原文件）。商城文件 `gshopsev.data` 和 `gshopsev1.data` 同理。
4. `gamed\maps.txt` 保存地图名称，每行一个地图（`is05=地图名称`）。如果不存在，
   pwserver 会在首次启动时根据 `gs.conf` 的地图创建；名称可随意修改。它们会显示在
   `maps`、`start` 和 `stop` 命令中。

结果：

```
C:\PW\Server\
  pwserver.exe
  bin\
  templates\
  gamed\           世界数据
  README-zh.txt
  LICENSE
```

## 6. 首次启动

1. 双击 `pwserver.exe`。首次运行时它会创建：
   - `server.properties`：设置；
   - `accounts.db`：账号数据库；
   - `run\`：各服务的工作文件夹和数据库；
   - `logs\`：日志（主日志是 `latest.log`；见 README-zh.txt 中的“日志”）。
2. 各服务按顺序启动。出现 `服务器已启动 - 玩家连接端口 29000` 时即可使用。
3. 创建账号，如有需要可设为 GM：
   ```
   account create myaccount mypassword
   op myaccount
   ```
4. 要选择随服务器启动的地图，请编辑 `server.properties` 中的 `gs-instances`
   （例如 `gs01,is61,is05`），编辑前先关闭 pwserver。用 `maps` 命令可查看所有可用地图。

**语言：** 首次运行时，pwserver 使用 Windows 的语言（葡萄牙语、中文，其他语言则为
英语）。要更改，请编辑 `server.properties` 中的 `language`（`pt-br`、`en` 或 `zh`）并
先关闭 pwserver 再编辑。

要关闭，请输入 `exit`（或关闭窗口）。关闭前会保存数据库。

## 7. 配置客户端

客户端通过文件 `element\userdata\server\serverlist.txt` 查找服务器。它是 **UTF-16**
文本文件（在记事本中：另存为 → 编码：UTF-16 LE）。在服务器本机上游戏的示例：

```
Test
Auth1	29000:127.0.0.1	1
```

- 第一行是服务器组的名称。
- 第二行用 TAB 分隔：服务器名称、`端口:IP` 和区号（1）。
- 局域网内的其他电脑，请把 `127.0.0.1` 换成服务器电脑的 IP；通过互联网则使用公网 IP
  （第 8 步）。

用 `ElementClient.bat`（或其快捷方式）打开游戏，并用第 6 步创建的账号登录。如果使用
客户端更新器（第 9 步），玩家应通过 `patcher\patcher.exe` 打开游戏，它会先进行更新。

## 8. 通过互联网游戏

1. 在 `server.properties` 中保持 `link-bind-address=0.0.0.0`。
2. 在 Windows 防火墙中开放 **29000 TCP** 端口（入站规则 → 新建规则 → 端口 →
   TCP 29000）。
3. 在路由器上把 29000 TCP 端口转发到服务器电脑的 IP。
4. 玩家在 `serverlist.txt` 中使用你的公网 IP。

只需开放 29000 端口；如果使用客户端更新器（`update-server=true`），还需开放
**29080 TCP**。其他端口（29100、29200、29400 等）为内部端口，不应开放。

## 9. 日常维护

所有命令见 `README-zh.txt` 和 `help` 命令。最常用的有：

| 命令 | 用途 |
|---|---|
| `status` | 各服务的状态 |
| `list` | 在线玩家及每个角色的 roleid |
| `give <roleid> <物品> [数量]` | 通过邮件发送物品 |
| `give all <物品> [数量]` | 向游戏中的所有玩家发送物品 |
| `gold <账号> <数量>` | 发送商城元宝 |
| `clan info <帮派>` / `clan add <角色> <帮派>` | 查询和管理帮派，所有人都不在线时也可以（`clan` 显示全部命令） |
| `unstuck <roleid>` | 解救卡住的玩家（送往城镇） |
| `tp <roleid> <地图>` | 把玩家送到另一地图的安全点 |
| `exp 2 3h` / `drop on 3h` | 经验和掉落活动 |
| `events add sat 20:00-23:00 exp 2 drop` | 每周自动开启和关闭的活动（`events` 列出） |
| `restart <服务\|地图>` | 重启某个服务或地图 |
| `backup` | 把账号、角色和名称备份到 `backups\`（服务器可保持运行） |
| `announce <文字>` | 向所有在线玩家发布公告 |
| `notices 30m` | 每 30 分钟发送 `avisos.txt` 中的一条文本 |
| `ban <账号> 7d 原因` / `ban-hwid <账号>` | 封禁账号或其电脑（`unban` 解除，`bans` 列出） |
| `reboot 10m` / `exit 10m` | 先通知玩家，再重启或关闭（`cancel` 取消） |
| `update publish` | 发布 `atualizador\novos\` 中的客户端更新 |

**设置：** `server.properties` 开头有目录，共 15 个分区，包含每个选项的说明和默认值。
**编辑前请先关闭 pwserver：** 它只在打开时读取该文件，而且部分命令会重新写入文件。
完整列表见 `README-zh.txt`。最常用的有：

| 选项 | 用途 |
|---|---|
| `gs-instances` | 随服务器启动的地图 |
| `max-level` / `refine-max` | 角色最高等级和精炼上限 |
| `calendar-signin` | 日历签到：经验、元神和奖励 |
| `pk-mandatory` / `pk-min-level` | 强制 PK 及其开始等级 |
| `combat-swap-*` | 战斗中更换武器、防具和饰品 |
| `remote-*` | 可在任何地方打开的服务（仓库、邮件、精炼等） |
| `race-*` / `region-*` | 可创建的种族和开放的区域 |

**每日重启：** 在 `server.properties` 中设置 `restart-schedule=05:00` 后，服务器每天
在该时间自动重启，并提前 10 分钟通知玩家（`restart-warning`）。

**备份：** pwserver 每 6 小时（`backup-interval`）自动把账号、角色和名称备份到
`backups\`。`backup` 命令可立即备份。请把 `backups\` 文件夹另存到其他地方。

**星盘、经脉、卡牌和自动喝药：** 可在 `server.properties` 的“角色系统”分区中关闭。
`auto-pot-items` 设定背包中哪些物品可启用自动喝药（留空 = 所有人可用）。

**服务配置：** 请在 `templates\<服务>\` 中编辑，切勿在 `run\` 中编辑。pwserver 每次
启动都会根据 `templates\` 重新创建 `run\` 中的文件。

**延迟：** glinkd 按随玩家数量变化的间隔发送数据包（`templates\glinkd\gamesys.conf`
中的 `sender_interval_steps`）。见 `README-zh.txt` 的“延迟与发送间隔”。

**更新玩家的客户端：** 设置 `update-server=true` 后，pwserver 会分发新的客户端文件，
游戏的 patcher（`patcher\patcher.exe`）会自动安装。把文件放入 `atualizador\novos\` 并
输入 `update publish`。准备时，pwserver 会自动创建密钥和 `atualizador\client\`
文件夹，请将其内容复制到游戏文件夹。patcher 必须是新的 patcher，它属于客户端（不随
服务器提供）。详细步骤见 `README-zh.txt` 的“客户端更新器”。

## 10. 更新服务器

1. 获取新代码（`git pull`）并编译（`build.bat`），或在
   [Releases](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/releases)
   下载新版本的 zip。
2. 关闭服务器（`exit`）。
3. 从 `build-win32\dist\`（或 zip 解压后的文件夹）复制到服务器文件夹：
   - `pwserver.exe`；
   - `bin\*.exe` → `bin\`；
   - `templates\` → `templates\`，仅当新版本修改了模板时（请先保存自己的修改）。
4. **不要替换** `accounts.db`、`run\`、`gamed\` 和 `server.properties`。
5. 启动服务器。

## 11. 常见问题

这里列出最常见的问题；完整列表见[故障排除](TROUBLESHOOTING.zh.md)。

引号中的消息来自游戏客户端，由葡萄牙语翻译而来。

| 现象 | 原因与解决方法 |
|---|---|
| `端口 29000 已被占用` | 有另一个服务器（或另一个 pwserver）在运行。请关闭它。 |
| gs 不启动 / 无法进入地图 | 缺少 `gamed` 文件夹，或 `server.properties` 的 `gamed-dir` 指向错误的位置。 |
| 经验条错误、物品异常、客户端退出 | 服务器的 `elements.data`/`tasks.data` 与客户端不同（第 5 步）。 |
| “区域的地图数据与服务器不同步” | 客户端（`element\maps\<地图>\`）和服务器（`gamed\config\<地图>\`）的传送点与区域版本不同。见 README-zh.txt 的“常见问题”。 |
| 修改了 `gamesys.conf` 却没有效果 | 修改的是 `run\` 中的文件。请在 `templates\` 中修改并重启 pwserver。 |
| `restart <服务>` 没有使用新配置 | `restart` 不会重新创建配置：请重启整个 pwserver。 |
| 玩家卡住 | `unstuck <roleid>`（玩家必须在线）。 |
| “禁止登录” | 玩家的账号、电脑或 IP 已被封禁。用 `bans` 查看，用 `unban` 解除。 |
| “服务器维护中” | 主世界仍在加载，或距离预定的 `reboot`/`exit` 不足 1 分钟（`cancel` 取消）。 |
| “重复登录，账号已锁定” | 等待几秒，或用 `kick <账号>` 踢下线。 |
| 编译时电脑卡死 | 使用 `build.bat -j 4`（或更小的值）。 |
| Patcher：“更新服务器失败” | `update-server=false`；或更改密钥或地址后没有把 `atualizador\client\patcher` 文件夹复制到游戏；或 29080 端口被防火墙阻止。 |
| 拍卖：“拍卖行未开放” | 服务器的 `auctionid.txt` 与客户端不一致。见 README-zh.txt 的“常见问题”。 |

每次运行的主日志是 `logs\latest.log`（服务的启动和停止、错误以及每张地图的摘要）。各
地图和服务的完整消息在 `logs\mapas\`（地图）和 `logs\servicos\`（服务）中，玩家和 GM 的
操作在 `logs\jogadores\`（玩家）和 `logs\gm\` 中。

## 12. 修改代码的说明

- 代码结构和移植决策见 [README](../README.zh.md)。
- 只重新编译一部分时，打开 **MSYS2 MINGW32** 终端，在代码文件夹中使用 Ninja：
  ```
  ninja -C build-win32 -j 6 gs glinkd dist
  ```
  `dist` 目标会更新 `build-win32\dist\`。
- 账号数据库（`accounts.db`）的说明见
  [ACCOUNTS-DB.zh.md](../win32/pwserver/ACCOUNTS-DB.zh.md)，供网站或外部面板使用。
- 原始代码中有多个文件为 GBK 编码（中文）。请使用能保留编码的编辑器修改。
