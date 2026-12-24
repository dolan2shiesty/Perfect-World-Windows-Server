# 版本历史

[Português](CHANGELOG.md) | [English](CHANGELOG.en.md) | **中文**

更新已安装的服务器：先关闭服务器，再用新的 `pwserver.exe` 和 `bin\*.exe` 覆盖旧文件。
不要替换 `accounts.db`、`run\`、`gamed\` 和 `server.properties`：新选项会在首次启动时
自动添加到 `server.properties`。

2.4 及之前的版本，命令只有葡萄牙语名称；下文在括号中给出英文名称。

## 3.2

客户端不变。请替换 `pwserver.exe` 和 `bin\gs.exe`。

- **已修复：玩家组队时地图崩溃（3.1 及之前的所有版本）。** 错误来自原始代码：一个函数结束时
  没有返回值，地图以代码 `0xc000001d` 关闭。
- 修复了另外三个有同样错误的函数：一个属于技能，两个属于竞技场（已关闭）。
- 已修复：服务器数据中某个随机抽取的任务列表没有任何任务时，地图崩溃（代码 `0xc0000094`）。

## 3.1

客户端不变。请替换 `pwserver.exe`、`bin\gs.exe` 和 `bin\gdeliveryd.exe`。

- `calendar-signin`：开启或关闭日历签到（默认 `true`，与以前相同）。设为 `false` 时，
  服务器拒绝签到、补签和领取奖励，对任何客户端都有效：不会再由此获得经验和元神。
  客户端中的按钮仍在，但不起作用。
- 关羽竞技场（3x3/6x6）不再于 21:30 开启，也不再通知玩家。它原本就无法使用，因为服务器
  没有承载它的地图。没有重新开启的选项：需要将 `ARENABATTLE_ENABLED`
  （`cnet/gdeliveryd/arenabattleman.h`）和 `ARENA_ENABLED`（`cgame/gs/config.h`）改为 1，
  重新编译，并有承载它的地图。
- 修订文档。

## 3.0

客户端不变。请替换 `pwserver.exe` 和 `bin\gfactiond.exe`。

- 控制台的帮派命令，帮主和成员不在线时也能使用：
  - `clan list`、`clan info <帮派>` 和 `clan of <角色>`：查询。
  - `clan add <角色> <帮派>`：将角色作为帮众加入帮派。
  - `clan kick <角色>`：立即开除出帮派。
  - `clan rank <角色> <职位>`：更改职位（副帮主、长老、堂主 或 帮众）。
  - `clan leader <角色>`：移交帮主；原帮主降为帮众。

  这些更改遵循游戏规则（成员和职位的人数上限），在线的人会立即看到，就像帮主在游戏中操作一样。

## 2.8

客户端不变。请替换 `pwserver.exe` 和 `bin\gs.exe`。

- `refine-max`：装备精炼的最高等级，1 到 12（默认 12）。2.7 及之前的版本上限固定为 +8；
  如需保持原样，请使用 `refine-max=8`。
- 重新整理 `server.properties`：开头有目录，15 个编号分区，说明更简短，并显示每个选项的
  默认值。你的文件会在首次启动时转换，设置会保留。
- 修订文档。重要更正：`server.properties` 的选项只有在关闭并重新打开 pwserver 后才生效。
  以前的指南写的是“重启地图后生效”，这并不正确。

## 2.7

只更新了服务器，客户端不变。只需替换 `pwserver.exe`。

- **修复：玩家很多时地图崩溃（2.0 至 2.6 版）。** 每向 `logs\jogadores` 写入一条玩家操作，pwserver
  都会重新读取地图列表；有数百名玩家时日志滞后，gs 一直等待写入并被终止。现在写入
  很快，日志滞后也不再阻塞各服务。
- 定时活动（`event-schedule`，命令 `events`）：经验和掉落活动每周自动开启和关闭，
  并通知玩家（`event-announce`）。例：`events add sat 20:00-23:00 exp 2 drop`。
- 自动公告（`notice-interval`，命令 `notices`）：定时向玩家发送 `avisos.txt` 中的
  文本。`{event}` 显示当前或下一个活动。
- `give all <物品> [数量]`：通过邮件向游戏中的每位玩家发送物品。

## 2.6

只更新了服务器，客户端不变。

- `combat-swap-accessories`（新选项）：战斗中更换项链、腰带和戒指从 `combat-swap-armor`
  中分离，后者现在只包括头盔、披风、上衣、护腿、鞋子和护腕。更新时，新选项的初始值与
  您的 `combat-swap-armor` 相同。
- 移除 `equip-macro`：装备宏始终可用，战斗中能否更换仍由 `combat-swap-*` 决定。使用
  `equip-macro=false` 的服务器会重新显示该按钮；该行会自动从 `server.properties` 中删除。
- `templates export` / `templates apply`（初始角色）现在为每个职业使用一个简单的文本文件，
  代替 `.xml`：等级、属性、金币、出生地、按 ID 填写的物品和技能。
  - 更改等级时，生命、法力和属性点会随之变化。
  - `全部职业.txt` 给所有职业相同的物品。
  - 文件会先经过检查：如有错误，会显示文件和行号，且不做任何更改。
  - 完整的 `.xml` 仍可通过 `templates export xml` / `templates apply xml` 使用，
    位于 `modelos\xml` 文件夹。
- 修复：在服务仍在启动时使用 `templates` 或 `give`，控制台可能会卡住。

## 2.5.1

只更新了服务器，客户端不变。

- 远程服务按钮（`remote-*`）：设为 `false` 时，即使修改过的客户端直接呼叫远程服务
  NPC，服务器也会拒绝服务。以前可以这样绕过该选项，包括修理和账号仓库。普通 NPC
  仍可使用。
- 盘古大陆区域（`region-*`）：设为 `false` 时，也不能通过位移技能、被击退或被拉扯
  进入。
- 文档：新增[故障排除](TROUBLESHOOTING.zh.md)指南；`equip-macro` 只由客户端执行。

## 2.5

- 语言：控制台、玩家公告、日志和 `server.properties` 支持葡萄牙语、英语和中文（新选项
  `language`：`pt-br`、`en` 或 `zh`）。已安装的服务器保持葡萄牙语。文档也提供三种
  语言。
- 葡萄牙语命令可使用英文名称：`announce`、`reboot`、`cancel`、
  `templates export`/`apply` 和 `update publish`。
- 新选项 `astrolabe`、`meridian` 和 `cards`（默认 `true`）：设为 `false` 时，该系统
  （星盘、经脉、卡牌）被禁用，已拥有者的加成暂停。不会删除任何内容：重新开启后全部
  恢复。
- 新选项 `auto-pot`（默认 `true`）和 `auto-pot-items`：关闭自动喝药，或指定背包中哪些
  物品可启用它（留空 = 所有人可用）。仅在本项目的客户端中有效，其他来源的客户端可能会
  忽略。
- 许可证：本项目创建的部分（pwserver、Windows 兼容层、编译和文档）改为 GPL-3.0
  （`LICENSE` 文件，现在也包含在服务器文件夹中）。完美世界服务器的原始代码不受其
  保护。
- 禁用种族（`race-*`）：拒绝创建时，服务器返回游戏的标准错误（“创建角色失败”），无需
  修改过的客户端即可显示。以前使用自定义消息。
- 文档：提供客户端和 `gamed` 文件夹的直接下载链接，并推荐用 MyAceEditor 编辑数据。

## 2.4

**游戏规则**

- 新选项 `skill-learn-anywhere`（默认 `true`，与以前相同）：设为 `false` 时，只能找职业
  导师学习技能，与 1.2.6 版本相同；技能窗口（R）不再支持远程学习。

**安全**

- 默认的 `ptemplate.conf`（`gamed` 中没有时使用）改为
  `debug_command_mode = inactive`：关闭地图的测试命令。已有的
  `gamed\ptemplate.conf` 不会被修改。

**地图名称**

- `is40` 改名为 “Palácio Subterrâneo de Morai/Base Clã”（该地图也包含帮派基地的
  部分）。
- `arena01` 至 `arena04` 是各主城的竞技场：剑仙城（血战剧场所在地）、万化城、积羽城和
  祖龙城。

## 2.3

**安全**

- 地图服务器的测试命令（由 `gamed\ptemplate.conf` 的
  `debug_command_mode = active` 开启）现在仅对 GM 账号有效。以前开启该选项后，任何使用
  修改版客户端的玩家都能生成金币、升级和获取物品。建议保持
  `debug_command_mode = inactive`。
- 3x3/6x6 竞技场已关闭：服务器没有承载它的地图，而且领取门票的请求会免费给任何玩家
  一个物品。排队、接受战斗和领取门票的请求现在都会被拒绝。

**地图名称**

- 如果 `gamed\maps.txt` 不存在，pwserver 会根据 `gs.conf` 的地图创建，并填入已知地图的
  葡萄牙语名称。已有的 `maps.txt` 不会被修改。包含多数数据包没有的地图的旧英文列表已
  移除。
- 默认的 `gs.conf`（`gamed` 中没有时使用）不再包含 `gs02__`（主世界的停用副本）和
  `a106`（1.5.3 客户端没有的地图）。

## 2.2

**公告与带倒计时的重启**

- 新命令 `anunciar <文字>`（`announce`）：向所有在线玩家发布公告，显示在屏幕上方的横幅
  和聊天中。
- 新命令 `reiniciar [时间] [原因]`（`reboot`）和 `exit <时间> [原因]`：先通知玩家
  （例如提前 10、5、2 和 1 分钟），再重启或关闭服务器。最后一分钟内拒绝新的登录。
  `cancelar`（`cancel`）取消预定的操作。
- 每日自动重启：`restart-schedule`（例：`05:00`）和 `restart-warning`（提前通知的时间，
  默认 `10m`），位于 `server.properties` 的“进程与地图”分区。

**游戏规则**

- `max-level`：角色最高等级（1 到 150）。留空 = 使用世界数据的值（通常为 105）。
- `pk-mandatory`：所有人强制 PK（`true`，与以前相同）或由每个玩家自行开关（`false`）。
- `pk-min-level`：PK 的最低等级（默认 30）。强制 PK 时，低于该等级的玩家现在在整个地图
  都不参与 PK（以前仅限新手区域）。
- 可选 PK 时，不再从 90 级起强制 PK。

**封禁**

- 新命令 `ban`、`ban-hwid` 和 `ban-ip`（`<账号> [时长] [原因]`）：封禁账号、其最后登录的
  电脑或 IP。不填时长则为永久。在线者会被踢下线，尝试进入者会看到原因和剩余时间。
  `unban` 解除封禁，`bans` 列出有效的封禁。
- `accounts.db` 新增 `bans` 表，`accounts` 表新增 `last_hwid` 列，均在首次启动时自动
  创建。

**安全**

- 地图（gs）连接 glinkd 的端口（29301）现在只接受本机连接。以前它对网络开放，仅靠
  防火墙保护。

## 2.1

**客户端更新器**

- pwserver 向游戏的 patcher（`patcher\patcher.exe`）分发客户端更新，patcher 会自动下载并
  安装文件，无论在 `.pck` 包内还是包外。
- 新命令 `atualizacao`（`update`）：显示当前版本；`atualizacao publicar`
  （`update publish`）把 `atualizador\novos\` 中的内容发布为新版本。
- 更新使用 `atualizador\chave-privada.pem`（私钥）签名，由 pwserver 在首次启动时创建；
  patcher 只接受由对应密钥签名的更新。
- 每次启动时，pwserver 会在 `atualizador\client\` 中准备服务器地址和公钥：只需把其中的
  `patcher` 文件夹复制到游戏文件夹。
- `server.properties` 的新分区“客户端更新器”：`update-server`（默认 `false`）、
  `update-port`（默认 `29080`）、`update-address`（默认留空 = 本机的局域网 IP）、
  `update-pid`（默认 `101`）和 `update-base-version`（默认 `2`）。
- 详细步骤见 `README-zh.txt` 的“客户端更新器”。

**其他**

- 可执行文件不再保留编译时的文件夹路径。

## 2.0

**分类且详细的日志**

- 控制台和 `logs\latest.log` 只显示要点：服务的启动和停止、错误、警告、主世界的状态以及
  每张地图一行摘要。以前每张地图启动时都会输出数千行。
- `logs\` 中的新文件夹，每天一个文件：
  - `mapas\<地图>\`：每张地图输出的全部内容；
  - `servicos\<服务>\`：每个服务输出的全部内容；
  - `jogadores\`（玩家）：玩家的操作，含地图、名称、位置和物品名称：进入和离开、采集
    （矿点和物品）、拾取和丢弃物品和金币（及丢弃者）、在 NPC（哪个 NPC）和个人摊位
    买卖、制造（在哪个 NPC）、升级、死亡（被哪个怪物或玩家）、仓库和账号仓库、邮件、
    完成的任务（名称和奖励）、玩家间直接交易、拍卖和商城；
  - `gm\`：游戏内 GM 命令（含传送目的地）、GM 登录、踢人、封号和设置更改；
  - `chat\`：频道、私聊和帮派，仅当 `log-chat=true`。
- `server.properties` 的新选项：`log-player-actions`（默认 `true`）、`log-chat`（默认
  `false`）、`log-keep-days`（删除旧日志；默认 `0` = 全部保留）、`log-load-warnings` 和
  `log-performance`（地图诊断，默认 `false`）。
- 日志中的角色名保存在 `run\nomes-personagens.txt`。

**server.properties 按分区组织**：服务器、进程与地图、账号与备份、活动、游戏规则、创建
角色、盘古大陆区域、客户端、日志和诊断。旧的 `server.properties` 会在首次启动时自动
重新整理，并保留原有的值。

**新规则**

- `race-human`、`race-untamed`、`race-winged-elf`、`race-tideborn`、`race-earthguard`、
  `race-nightshade`：禁止创建某一种族的角色（“本服务器已禁用该种族”）。已有角色可继续
  游戏。
- `combat-swap-weapon` 和 `combat-swap-armor`：禁止在战斗状态下更换武器或装备，包括通过
  装备宏。
- `region-nightshade`、`region-tideborn`、`region-earthguard`：关闭盘古大陆中各种族的
  区域，步行和传送均不可进入（GM 可以）。

**修复**

- `gold` 命令显示的数额带千位分隔符，不再使用科学计数法。

**文档：** 说明文件按分区列出设置，并新增常见问题（例如服务器的 `auctionid.txt` 与客户端
不一致时，拍卖会以“拍卖行未开放”拒绝物品）；版本历史即本文件。

**编译者须知：** 各服务把带标记的日志记录（`@@act`、`@@gm`、`@@fl`、`@@mail`）转交给
pwserver；见 README 的“日志”。

## 1.9

- 可配置的远程服务按钮：`remote-bank`、`remote-mail`、`remote-add-socket`、
  `remote-refine`、`remote-remove-stone`、`remote-add-stone`、`remote-repair`、
  `equip-macro`、`remote-pet-hatch` 和 `remote-pet-restore`。设为 `false` 时窗口无法
  打开，服务器拒绝远程服务；NPC 仍可使用。
- 远程修理按玩家的 VIP 等级收费（无 VIP 为 ×3，VIP 6 为 ×2.0），与客户端显示的金额
  相同。

## 1.8

- 命令 `tp <roleid> <地图>`：把在线玩家送到另一地图的安全点。
- GM 可在没有战斗时进入战场（is44 至 is47、is71）。
- 保存在已关闭地图中的角色不再导致角色列表出错：它会出现在 `fallback-pos`。
- 断线会让角色离开游戏；只有个人摊位的“离线摆摊”会让角色留在世界中，直到摊位售空。

## 1.5

- `fallback-pos` 的高度按游戏显示的比例读取。
- 教程增加了直接下载成品 zip 的方法。

## 1.4

- 每隔 `backup-interval`（默认 6h）自动备份，保留最近的 `backup-keep` 个，并附恢复说明。
- `backup` 命令立即进行完整备份。
- `server.properties` 中的 `max-conn-per-ip`。
- 修复访问数据库文件时的一个内存错误。

## 1.2

- 可编辑的初始角色：`modelos exportar`（`templates export`）和 `modelos aplicar`
  （`templates apply`）。
- 主世界加载完成前阻止登录（“服务器维护中”）。
- glinkd 限制每个 IP 的连接数。
- 小精灵：解锁交易需要 30 分钟。
- 求助和举报会发送给在线的 GM（Ctrl+G）。

## 1.0

- Windows 服务器的第一个版本：`pwserver.exe`（管理程序）、`bin\`（服务）、`templates\`
  （配置）和 `LEIA-ME.txt`。
