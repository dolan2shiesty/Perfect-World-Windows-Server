完美世界 WINDOWS 服务器
=======================

Português: LEIA-ME.txt    English: README-en.txt

使用方法
--------
1. 双击 pwserver.exe。
   首次运行时它会创建：
     server.properties   设置（端口、区号、地图、活动等）
     accounts.db         玩家账号数据库（SQLite）
     run\                各服务的工作文件夹和数据库
     logs\               日志（见下文“日志”）

2. 在控制台创建账号：
     account create myaccount mypassword
     op myaccount           （可选：设为 GM）

3. 让客户端指向本机的 IP，端口 29000（link-port）。
   要通过互联网游戏，请在防火墙和路由器中开放该端口。

要关闭，请输入  exit  或关闭窗口 / Ctrl+C。
pwserver 会在退出前保存数据库。

控制台、公告、日志和 server.properties 的语言由 language 选项决定
（pt-br、en 或 zh）。部分文件和文件夹的名称在任何语言下都是葡萄牙语，
本指南会逐一说明。


世界数据（进入游戏所必需）
--------------------------
地图服务器（gs）需要世界数据，它不属于源代码：即与客户端版本相同的服务器的
“gamed”文件夹（config\elements.data、config\tasks.data、
config\npcgen.data、world\、地图 a01、a02……、gs.conf 等）。

把该文件夹放在 pwserver.exe 旁边，名称为  gamed
（或修改 server.properties 中的 gamed-dir）。Linux 服务器的 gamed 文件夹
无需修改即可使用：pwserver 会自动修正 gs.conf 和 gsalias.conf 中的路径
（/PWServer/gamed/config），并把原文件保留为 gs.conf.linux /
gsalias.conf.linux。没有它时，其他服务仍会正常启动（登录、数据库、帮派），
但 gs 不会启动，无法进入地图。

服务器数据必须与客户端一致：
  - config\elements.data 和 config\tasks.data 与客户端 element\data\ 中的
    相同（否则物品、任务和经验会出错，客户端可能退出）；
  - 每张地图的传送点和区域（config\<地图>\region.sev 和 precinct.sev）与
    客户端（element\maps\<地图>\region.clt 和 precinct.clt）版本相同。见
    “常见问题”中的“区域的地图数据与服务器不同步”。

在 gamed\ptemplate.conf 中请保持  debug_command_mode = inactive ：设为
active 时，GM 账号可以使用地图的测试命令（生成金币、升级、获取物品）。

maps 命令显示的地图名称来自 gamed\maps.txt（每行一张地图：
is05=地图名称）。如果不存在，pwserver 会根据 gs.conf 的地图创建，并填入它
已知的名称；之后该文件由你管理，不会再被修改。


控制台命令
----------
  help                             命令列表
  status                           各服务的状态
  list                             在线玩家（及每个角色的 roleid）

账号
  accounts                         账号列表（含最后登录）
  account create <账号> <密码>     创建账号
  account passwd <账号> <密码>     修改密码
  account delete <账号>            删除账号及其角色（在线则踢下线）
  op <账号> / deop <账号>          授予 / 取消 GM（下次登录时生效）
  kick <账号>                      踢玩家下线
  backup                           把账号、角色和名称备份到
                                   backups\manual_<日期>（服务器可保持运行；
                                   见下文“备份”）

封禁（见下文“封禁”）
  ban <账号> [时长] [原因]         封禁账号（例：ban john 7d 使用外挂）。
                                   不填时长则为永久
  ban-hwid <账号> [时长] [原因]    封禁该账号最后登录的电脑：任何账号都无法
                                   从该电脑登录
  ban-ip <账号|IP> [时长] [原因]   封禁该账号最后登录的 IP，或指定的 IP
  unban <账号|编号>                解除封禁；填账号时解除由该账号产生的全部封禁
  bans                             有效的封禁，含编号、期限和原因

玩家
  give <roleid> <物品> [数量]      通过邮件发送物品（例：give 1024 19）
  give all <物品> [数量]           向当时在游戏中的每位玩家发送物品
                                   （例：give all 19 5）
  gold <账号> <数量>               向账号发送商城元宝（例：gold myaccount 1000）
  unstuck <roleid>                 把（在线的）玩家送到最近的城镇
  tp <roleid> <地图>               把（在线的）玩家送到该地图的安全点
                                   （例：tp 1024 is61）。玩家也可以用角色名或
                                   账号表示，地图也可以用编号表示
                                   （例：tp 1024 122）。地图必须正在运行。
                                   GM 可在没有战斗时进入战场（is44-47、is71）

帮派（角色和帮派可以用名字或编号表示；所有人都不在线时也能使用）
  clan list                        服务器的帮派：编号、等级、成员数和帮主
  clan info <帮派>                 帮主、等级、公告，以及成员的职位和贡献度
  clan of <角色>                   角色所在的帮派和职位
  clan add <角色> <帮派>           将角色作为帮众加入帮派。角色不能已在其他帮派，
                                   帮派按等级有人数上限（50、100、200）
  clan kick <角色>                 立即将角色开除出帮派（不使用游戏对高贡献成员的
                                   延时开除）
  clan rank <角色> <职位>          更改职位：副帮主、长老、堂主 或 帮众（英文：vice、
                                   major、captain、member；最多 2 名副帮主、4 名
                                   长老、12 名堂主）
  clan leader <角色>               把帮主移交给该成员；原帮主降为帮众

活动
  exp [<倍数> [时长] | off]        经验活动：1 到 10，步长 0.5
                                   （例：exp 2 3h、exp 1.5 1d、exp off）
  drop [on [时长] | off]           物品双倍掉落（例：drop on 3h、drop off）
  时长：30m、3h、1d……不填时长则持续到手动关闭。
  服务器重启后活动继续有效。
  events                           已安排的活动，含编号和下次日期
  events add <日期> <开始>-<结束> [exp <倍数>] [drop]
                                   安排每周活动
                                   （例：events add sat 20:00-23:00 exp 2 drop）
  events remove <编号>             从日程中删除活动

初始角色
  templates export                 生成 modelos\<职业>.txt，每个职业一个简单文件：
                                   等级、属性、金币、出生地、物品（ID 和数量）和技能。
                                   全部职业.txt 对所有职业生效
  templates apply                  检查并应用编辑后的 .txt；如有错误，会显示文件和
                                   行号，且不做任何更改。对 restart gamedbd 之后
                                   创建的角色生效
  templates export xml / apply xml
                                   完整数据，位于 modelos\xml（高级）
  两者都可在服务器运行时使用（使用数据库的副本）。
  出生地：客户端小地图显示的整数是截断的，不是四舍五入（512 可能是 512.0 或
  512.9）。要准确定位，请使用一位小数，例：出生地 = 512.5 648.3

服务和地图
  maps [过滤]                      gs.conf 中的地图以及哪些正在运行
  start <地图> / stop <地图>       启动 / 停止地图（例：start is05）
  restart <服务|地图>              重启服务或地图（例：restart glinkd）
  start / stop                     启动 / 停止所有服务
  exit                             关闭全部并退出

公告与重启（见下文“公告与重启”）
  announce <文字>                  向所有在线玩家发布公告
                                   （例：announce 20 点开始经验活动！）
  notices [<时间> | off | now]     定时发送 avisos.txt 中的文本（例：notices 30m）。
                                   不带参数则显示当前状态；now = 立即发送下一条
  reboot [时间] [原因]             先通知玩家，再重启整个服务器
                                   （例：reboot 10m 维护）。不填时间则立即重启
  exit <时间> [原因]               先通知玩家，再关闭并退出（例：exit 5m）
  cancel                           取消预定的重启或关闭

客户端更新器（见下文“客户端更新器”）
  update                           当前版本以及 atualizador\novos 中等待发布的
                                   文件
  update publish                   把 atualizador\novos 中的内容发布为新版本

命令的葡萄牙语名称在任何语言下也可使用：anunciar（announce）、
eventos（events）、avisos（notices）、reiniciar（reboot）、cancelar（cancel）、modelos exportar / aplicar
（templates export / apply）和 atualizacao publicar（update publish）。


设置（server.properties）
-------------------------
pwserver 只在打开时读取该文件。要修改选项：
  1. 用  exit  关闭服务器；
  2. 编辑 server.properties 并保存；
  3. 重新打开 pwserver。

不要在 pwserver 打开时编辑：exp、drop、events 和 notices 命令会重新写入该文件，
你的修改会丢失。restart 和 reboot 命令也不会读取该文件。用 exp、drop、events 和
notices 命令所做的更改会立即生效。

文件的分区与下文相同，开头有目录，并显示每个选项的说明和默认值。true = 开启，
false = 关闭。更新 pwserver 时，新选项会自动出现，你的设置会保留，但你在文件中自己
写的注释可能会被删除。

1. 服务器与网络
  language          pwserver 的语言：pt-br（葡萄牙语）、en（英语）或 zh
                    （中文）。用于控制台、玩家公告、日志和
                    server.properties 的注释。创建该文件时，pwserver 使用
                    Windows 的语言。游戏的语言由客户端决定
  server-name       控制台显示的名称（默认 Perfect World）
  link-port         玩家的 TCP 端口（默认 29000）
  max-players       最大连接玩家数（默认 3000）
  max-conn-per-ip   每个 IP 的同时连接数（默认 10；0 = 不限）
  link-bind-address 接收玩家连接的网卡地址（默认 0.0.0.0 = 全部）
  auth-port         内部登录端口（默认 29200）。不要在路由器中开放
  zone-id / aid     服务器标识：建议保持为 1

2. 地图
  gs-instances      随服务器启动的地图（默认 gs01,is61；例：
                    gs01,is61,is05）。maps 命令会显示名称
  fallback-pos      所在地图已关闭的玩家的进入位置：主世界（gs01）中与游戏地图
                    相同的“X Y”，高度可选（默认 510 650）。留空 = 关闭
  start-gs          auto = 有世界数据时启动地图（默认）；true / false
  gamed-dir         世界数据文件夹（默认 gamed）

3. 自动重启
  auto-restart      自动重新启动崩溃的服务或地图（默认 true）
  restart-schedule  每日重启整个服务器并通知玩家：HH:MM，多个时间用逗号分隔
                    （例：05:00,17:00）。留空 = 关闭（默认）
  restart-warning   每日重启前提前多久开始通知（默认 10m）

4. 账号与备份
  accounts-db       账号数据库文件（默认 accounts.db）
  gm-on-create      新账号直接成为 GM（默认 false）
  backup-interval   自动备份间隔：30m、6h、1d……（默认 6h，最少 5m；0 = 关闭）
  backup-keep       保留多少个自动备份（默认 10；0 = 全部）

5. 经验与掉落活动（见下文“定时活动”）
  exp-rate / exp-rate-until / drop-rate / drop-rate-until
                    进行中的活动及其结束时间。请使用 exp 和 drop 命令
  event-schedule    每周活动，用分号分隔。请使用 events 命令。留空 = 无（默认）
  event-announce    定时活动开始和结束时通知玩家（默认 true）

6. 自动公告（见下文“自动公告”）
  notice-interval   每隔多久发送 avisos.txt 中的下一条文本（例：30m；最少 1m）。
                    0 = 关闭（默认）。请使用 notices 命令

7. 等级、精炼与技能
  max-level         角色最高等级，1 到 150。留空 = 使用
                    gamed\ptemplate.conf 的值（logic_level_limit，通常为
                    105）。达到后角色不再获得经验
  refine-max        装备精炼的最高等级，1 到 12（默认 12）。达到后服务器拒绝
                    精炼，不消耗材料。已超过上限的装备保持不变
  skill-learn-anywhere
                    可在地图任何位置通过技能窗口（R）学习技能（默认 true）。
                    false = 与 1.2.6 版本相同：只能找职业导师学习

8. PK 与战斗
  pk-mandatory      强制 PK（默认 true）：达到 pk-min-level 的所有人始终开启
                    PK。false = 每个玩家自行开关 PK（开启后 1 小时才能
                    关闭）
  pk-min-level      PK 的最低等级，1 到 150（默认 30）。低于该等级的玩家不能
                    攻击其他玩家，也不会被攻击。强制 PK 时，达到该等级会自动
                    开启 PK，新手区域保护 29 级及以下的玩家
  combat-swap-weapon / combat-swap-armor / combat-swap-accessories
                    在战斗状态下更换武器 / 防具（头盔、披风、上衣、护腿、
                    鞋子和护腕）/ 饰品（项链、腰带和戒指），包括通过装备宏
                    （默认 true）。false = 服务器拒绝（“战斗中操作无效”）。
                    箭矢、护符、天书、卡牌、飞行器和时装不受限制

9. 角色系统
  astrolabe / meridian / cards
                    星盘、经脉和卡牌（默认 true）。false = 窗口无法打开，不能
                    装备或升级，已拥有者的加成暂停。不会删除任何内容：重新开启
                    后全部恢复
  calendar-signin   日历签到（默认 true）：每次签到获得经验和元神，以及签到奖励。
                    设为 false 时，服务器拒绝签到、补签和领取奖励，对任何客户端
                    都有效。客户端中的按钮仍在，但不起作用
  auto-pot          客户端自动喝药（默认 true）
  auto-pot-items    启用自动喝药的物品：背包中有其中一个即可。ID 用逗号分隔，
                    最多 16 个（默认 36764,36765,36766,36767）。留空 = 所有人
                    可用
  星盘、经脉和卡牌由服务器禁用，对任何客户端都有效。而自动喝药由客户端执行：
  auto-pot 和 auto-pot-items 只在本项目的客户端中有效，其他来源的客户端可能会
  忽略它们。

10. 远程服务
  remote-bank（仓库）、remote-mail（邮件）、remote-repair（修理）、
  remote-refine（精炼）、remote-add-socket（打孔）、
  remote-add-stone 和 remote-remove-stone（镶嵌和拆除魂石）、
  remote-pet-hatch 和 remote-pet-restore（孵化宠物和还原为蛋）
                    背包和宠物窗口中可在任何地方打开服务的按钮（默认 true）。
                    false = 窗口无法打开（客户端显示“此服务在这里不可用”），
                    服务器拒绝远程服务；NPC 仍可使用

11. 创建角色
  race-human（人族）、race-untamed（妖族）、race-winged-elf（羽族）、
  race-tideborn（汐族）、race-earthguard（灵族）、race-nightshade（影族）
                    可以创建的种族（默认 true）。false = 服务器拒绝创建该种族
                    的两个职业（客户端显示“创建角色失败”）；已有角色可继续
                    游戏

12. 盘古大陆区域
  region-tideborn（汐族，南部）、region-earthguard（灵族，西南部）、
  region-nightshade（影族，东部）
                    开放的区域（默认 true）。false = 任何人都不能步行、用技能或
                    传送进入（会被拉回或被拒绝）；GM 可以。在其中下线的玩家会
                    回到 fallback-pos

13. 客户端更新器（见下文“客户端更新器”）
  update-server     开启更新服务器（默认 false）
  update-address    玩家访问本机所用的地址（写入 atualizador\client 的
                    updateserver.txt）。留空 = 本机的局域网 IP（默认）
  update-port       patcher 访问的 TCP 端口（默认 29080）
  update-base-version
                    所分发客户端的版本：其 config\element\version.sw 的第一个
                    数字（“2 0” = 2；默认 2）
  update-pid        客户端 patcher\server\pid.ini 中的 pid=（默认 101）；
                    只有相同时 patcher 才会更新

14. 日志（见下文“日志”）
  log-player-actions
                    在 logs\jogadores 中记录玩家的操作（默认 true）
  log-chat          在 logs\chat 中记录聊天（默认 false）。这些是玩家的私人
                    消息：仅在需要时开启。注意：logservice 另外在
                    run\logservice\logs\world2.chat 中保存聊天（已编码）
  log-keep-days     删除超过 N 天的日志文件（不会删除 latest.log）。
                    0 = 全部保留（默认）

15. 诊断（日常使用请保持关闭）
  debug             在控制台显示登录的调试消息和各服务的普通消息
                    （默认 false）
  log-load-warnings 每张地图启动时在日志中列出有错误的数据：不存在的 NPC、
                    矿点、怪物或配方等。检查时开启，之后关闭（默认 false）
  log-performance   每张地图每 40 秒写一份性能报告（线程 CPU、任务队列、
                    定时器、内存），约 250 行。仅在排查问题时开启，之后关闭
                    （默认 false）


日志
----
  logs\latest.log              主日志（与控制台相同）：服务的启动和停止、错误和
                               警告、主世界的状态以及每张地图的摘要。上一份日志
                               会带日期保留
  logs\mapas\<地图>\<日期>.log
                               （mapas = 地图）地图输出的全部内容（gs01、
                               is155……）：加载消息、数据警告
                               （log-load-warnings）、性能（log-performance）
  logs\jogadores\<日期>.log    （jogadores = 玩家）玩家的操作，含地图、名称、
                               位置和物品名称，例如：
                               [gs01 (Pan Gu)] John (1024) 采集了 <矿点> [id]
                               （495, 663），获得 3x <物品> [id]
                               记录内容：进入/离开游戏、采集、拾取/丢弃物品和
                               金币（及丢弃者）、在 NPC（哪个 NPC）和个人摊位
                               买卖、制造（在哪个 NPC）、升级、死亡（被哪个怪物
                               或玩家）、在仓库和账号仓库存取物品和金币、邮件
                               （发送、领取附件、系统邮件）、完成的任务（名称和
                               奖励）、玩家间直接交易、拍卖和商城购买
                               （log-player-actions）
  logs\gm\<日期>.log           GM 操作：游戏内命令（传送、生成怪物、删除物品、
                               隐身、活动等）、GM 登录、踢人和封号、设置更改
                               （始终记录）
  logs\chat\<日期>.log         聊天：频道、私聊和帮派。仅当 log-chat=true
                               （默认关闭）
  logs\servicos\<服务>\<日期>.log
                               （servicos = 服务）各服务输出的全部内容
                               （gdeliveryd、glinkd、gamedbd、logservice 等）
每个文件夹每天一个新文件。debug=true 时控制台也会显示各服务的普通消息。
log-keep-days 会删除旧文件。

日志中物品、怪物和地图的名称来自世界数据，语言与该数据相同。

日志中的角色名来自 run\nomes-personagens.txt，pwserver 会在每个角色进入游戏时
自动填写。尚未进入过的角色显示为“角色 <roleid>”。


延迟与发送间隔
--------------
glinkd 汇总每个玩家的数据包并按间隔发送。间隔随游戏中的玩家数量变化，由
templates\glinkd\gamesys.conf 的 sender_interval_steps 行决定：

  sender_interval_steps = 0:10000, 51:20000, 200:35000, 500:50000, 800:80000

每一对为  玩家数:微秒  （10000 = 10 毫秒）。间隔越小延迟越低；间隔越大，在玩家
很多时越节省网络和 CPU。每次切换档位时，控制台会显示玩家数量和新的间隔。


每个 IP 的连接限制
------------------
每个 IP 最多可与 glinkd 保持 10 个连接；超出的连接会立即关闭并记录在日志中。
这可以防止一台电脑占满所有登录名额。来自本机（127.0.0.1）的连接不计算在内。
要更改，请使用 server.properties 的 max-conn-per-ip（0 = 不限）。


定时活动
--------
日程每周自动开启和关闭经验和掉落活动：

  events add sat 20:00-23:00 exp 2 drop      周六，经验 2 倍和双倍掉落
  events add mon-fri 12:00-13:00 exp 1.5     周一至周五，经验 1.5 倍
  events add fri,sat 22:00-02:00 drop        跨过午夜
  events add all 19:00-20:00 exp 2           每天

日期：sun mon tue wed thu fri sat。以服务器电脑的时钟为准。更改立即生效，无需重启。
活动开始和结束时会通知玩家（event-announce=false 可关闭）。

  - 用 exp 或 drop 命令开启的活动会代替定时活动。
  - 在定时活动期间使用 exp off（或 drop off）会结束该次活动；过了其结束时间后日程
    恢复有效。如果在该时段内关闭并重新打开 pwserver，活动会恢复。
  - 同一时间有两个活动时，以较大的倍数为准（不会叠加）。


自动公告
--------
把文本写在 avisos.txt 中（在 pwserver.exe 旁自动创建），每行一条，然后用
notices 30m 开启。每 30 分钟按文件顺序发送一条，发完后从头开始。对文件的修改
立即生效。

  - 以 # 开头的行会被忽略。每条最多 300 字节（约 100 个汉字）。
  - {event} 会替换为正在进行或下一个定时活动，例如
    “EXP 2x + 双倍掉落 - 周六 20:00-23:00”。没有安排活动时跳过该行。
  - 没有玩家在游戏中时不发送。


公告与重启
----------
announce 命令向所有在线玩家显示一段文字：屏幕上方的滚动横幅和聊天中的一行橙色
文字。

带时间的 reboot 和 exit 命令会预定重启或关闭，并以同样的方式通知玩家：预定时，
以及剩余 1 小时、30 分、15 分、10 分、5 分、3 分、2 分、1 分、30 秒和 10 秒时
（仅限时间范围内的），如有原因也会显示。最后一分钟内，新的登录会被拒绝并提示
“服务器维护中”。时间到时，reboot 会停止并重新启动所有服务，pwserver 保持打开
（玩家会断线，世界加载后可重新进入）；exit 会关闭全部并退出，与不带时间的 exit
相同。cancel 命令取消已预定的操作并通知玩家。

设置 restart-schedule（例：05:00）后，pwserver 每天自动执行，并提前
restart-warning（默认 10 分钟）开始通知。如果该时间已有预定的重启或关闭，则跳过
当天的每日重启。如果当时电脑关机或休眠，则等到第二天。


封禁
----
封禁会阻止登录。如果玩家在线，会立即被踢下线。再次尝试进入时，会看到登录被禁止、
原因以及剩余时间。

  ban       封禁账号。
  ban-hwid  封禁电脑：游戏每次登录都会发送电脑标识（处理器、主板和硬盘），
            pwserver 保存每个账号最后登录的标识。任何账号都无法从该电脑登录，
            包括新账号。
  ban-ip    封禁网络地址。注意：许多运营商会不时更换客户的 IP，有时多户家庭
            共用同一个 IP。

时长：30m、12h、7d……不填则为永久。原因可选，会显示给玩家。要彻底封禁，请对同一
账号同时使用 ban 和 ban-hwid。

ban-hwid 是最强的保护，但并非万无一失：标识由客户端计算，修改客户端的人可以更换
它。旧客户端或无法读取硬件的客户端不会发送标识；这种情况下 ban-hwid 会提示并且
不封禁。

封禁保存在 accounts.db（bans 表）中，服务器重启后仍然有效。过期的封禁会自动忽略。
网站或面板可以在同一张表中读取和创建封禁（见源代码中的 ACCOUNTS-DB.zh.md）。


备份
----
服务器运行时，pwserver 每隔 backup-interval（默认 6h）自动备份到
backups\auto_<日期>，并保留最近的 backup-keep 个（默认 10）。backup 命令可立即备份到
backups\manual_<日期>；这些备份不会被自动删除。

每个备份包含：
  accounts.db           账号
  gamedbd\              角色、物品、帮派……以及 clsconfig（角色模板）
  uniquenamed\          角色和帮派的名称
  RESTORE.txt           恢复步骤，含本服务器的确切文件夹

服务器可保持运行：角色数据库在定期保存时（每 10 秒）复制，不会暂停游戏。


客户端更新器
------------
pwserver 可以分发新的客户端文件：游戏的 patcher（patcher\patcher.exe）会自动下载
并安装已发布的更新，然后打开游戏。

准备（一次）：
  1. 关闭 pwserver 后，在 server.properties 中设置 update-server=true，并把 update-base-version 设为
     所分发客户端的版本（config\element\version.sw 的第一个数字）。再打开 pwserver。
  2. 首次启动时，pwserver 会创建用于签名更新的密钥
     atualizador\chave-privada.pem（私钥）。请在安全的地方保留一份副本，切勿
     分发：拥有它的人可以向你的玩家发送更新。如果丢失，客户端需要重新获得第 3 步的
     文件夹。
  3. 每次启动时，pwserver 会在 atualizador\client\ 中准备客户端所需的文件：
     patcher\server\updateserver.txt（本服务器的地址）和
     patcher\server\chave-publica.pem（公钥，用于确认更新来自本服务器）。把其中的
     patcher 文件夹覆盖到游戏的 patcher 文件夹，然后分发该客户端。
  4. 地址是本机的局域网 IP。如果玩家通过互联网连接，请在 update-address 中填写公网
     IP（或域名，编辑前先关闭 pwserver），并在复制文件夹之前重新打开 pwserver。
  5. 对于其他电脑上的玩家，请在 Windows 防火墙中开放 29080 TCP 端口（通过互联网
     游戏时也要在路由器中开放）。
  游戏的 patcher 必须是新的 patcher，它属于客户端（不随本服务器提供）：原版不会从
  文件读取密钥，并且每次更新结束时会损坏 surfaces.pck。

发布更新：
  1. 把文件放入 atualizador\novos\，文件夹结构与 element\ 中相同。包内的文件放在与
     包同名的文件夹中：novos\surfaces\iconset\x.dds 会写入 surfaces.pck。
  2. 在控制台输入：update publish
     每次发布都是一个新版本（上一版本 + 1）。与已发布内容相同的文件会被忽略。
  3. 玩家打开 patcher 时即可收到。

atualizador\ 中的文件夹：
  chave-privada.pem     私钥：为更新签名（首次启动时创建；切勿分发）
  chave-publica.pem     对应的公钥，放入客户端
  client\               要复制到游戏文件夹的内容（每次启动时重新创建）
  novos\                （新文件）下一次“update publish”将发布的内容
  publicados\<版本>\    （已发布）每个已发布版本的文件副本
  versoes.txt           历史记录：版本、文件和 md5
  site\                 patcher 下载的内容。列表会在 pwserver 每次启动时重新创建，
                        但更新文件（site\element\element\）只在发布时生成：不要
                        删除此文件夹

限制：
  - 版本只能递增。要恢复旧文件，请重新发布其旧版本（副本在 publicados\ 中）。
  - 无法通过更新器删除玩家的文件。
  - 从头开始：关闭服务器后，删除 site\、publicados\ 和 versoes.txt（不要删除
    密钥），并把每个客户端的 config\element\version.sw 改回基础版本。版本高于
    服务器的客户端会在 patcher 中显示“更新服务器繁忙”。


启动顺序
--------
logservice -> uniquenamed -> gamedbd -> auth（内置）-> gdeliveryd
-> gfactiond -> glinkd -> gs

每个服务在前一个就绪后才启动。gs 启动后，pwserver 会等待主世界加载完成，再显示
“服务器已启动”；在此之前尝试进入的玩家会看到“服务器维护中”。如果某个服务崩溃，
pwserver 会自动重启它（auto-restart=true），5 分钟内最多 3 次。

如果有玩家在内的地图崩溃，他们可以重新进入：原本在世界中的玩家出现在
fallback-pos；原本在副本中的玩家回到副本在世界中的入口。


文件
----
  pwserver.exe          管理程序（要打开的就是它）
  bin\                  服务器的各个服务
  server.properties     设置 - 请在 pwserver 关闭时编辑
  accounts.db           账号（SQLite）- 请备份！（backup 命令）
  avisos.txt            自动公告的文本（notices 命令）
  templates\            各服务的配置。要更改服务配置，请在【这里】编辑
  run\<服务>\           工作副本；每次 pwserver 启动时，都会根据 templates\ +
                        server.properties 重新创建 gamesys.conf（restart 某个
                        服务不会重新创建：请重启 pwserver）
  run\gamedbd\          角色数据库：请备份！
  gamed\                世界数据、gs.conf、maps.txt
  logs\                 latest.log、mapas\、servicos\、jogadores\、gm\、chat\
                        （见“日志”）
  backups\              备份（自动的和 backup 命令的）以及 templates 命令的副本
  modelos\              （模板）templates 命令生成的初始角色
  atualizador\          （更新器）客户端更新（见“客户端更新器”）


常见问题
--------
完整的错误列表（原因和处理方法）：
https://github.com/dolan2shiesty/Perfect-World-Windows-Server/blob/main/docs/TROUBLESHOOTING.zh.md

引号中的消息来自游戏客户端，由葡萄牙语翻译而来。

拍卖：“拍卖行未开放”
  只有当客户端发送的类别与 templates\gdeliveryd\auctionid.txt（每行为物品、类别和
  名称）一致时，服务器才接受拍卖物品。客户端使用自己的
  surfaces\ingame\auctionid.txt（在 surfaces.pck 中，UTF-16 编码）。如果你的客户端
  是其他版本，请根据客户端的文件生成服务器的文件（数字相同，文字用 GBK 或
  ASCII），复制到 templates\gdeliveryd\ 和 run\gdeliveryd\，然后重启服务器。

服务器刚启动时无法进入游戏
  主世界加载完成之前，登录会被阻止（“服务器维护中”）；加载完成时控制台会显示
  “服务器已启动”。

玩家无法进入：“禁止登录”
  其账号、电脑或 IP 已被封禁。用 bans 命令查看，用 unban <账号> 或 unban <编号>
  解除。

玩家无法进入：“服务器维护中”
  主世界仍在加载，或距离预定的重启或关闭不足 1 分钟（用 cancel 取消）。

Patcher：“更新服务器失败”
  patcher 无法连接更新服务器，或无法识别密钥。请检查 update-server=true、上次更改
  密钥或地址后是否已把 atualizador\client 的 patcher 文件夹复制到游戏，以及防火墙的
  29080 TCP 端口。启动时控制台会显示端口、版本和地址。

Patcher：“更新服务器繁忙”
  客户端的版本高于服务器（例如更新器从头开始之后）。请把客户端的
  config\element\version.sw 改回服务器的版本。

游戏：“区域的地图数据与服务器不同步”
  进入地图时，客户端会把自己的传送点和区域（element\maps\<地图>\ 的 region.clt 和
  precinct.clt）与服务器的（gamed\config\<地图>\ 的 region.sev 和 precinct.sev）进行
  比较。版本不同时会出现此消息；游戏可以继续，但传送点和区域可能不一致（传送点无效
  或通向其他地方，安全区和城镇区域不同）。
  请在客户端和服务器中使用同一套文件。

地图不启动
  请查看 logs\latest.log 中的地图摘要和 logs\mapas\<地图>\ 中的完整消息。要列出有
  错误的数据，请关闭 pwserver，在 server.properties 中开启 log-load-warnings，然后重新打开。


更新服务器
----------
关闭服务器后，从新的 dist 文件夹复制：
  pwserver.exe          -> 服务器文件夹
  bin\*.exe             -> bin\
  templates\            -> templates\（仅当新版本修改了模板时；请先保存自己的
                           修改）
不要替换 accounts.db、run\、gamed\ 和 server.properties。


许可证
------
pwserver 以及本项目创建的其他部分是自由软件，采用 GNU 通用公共许可证第 3 版（本文件夹
中的 LICENSE 文件）。完美世界服务器的原始代码归其各自的所有者所有，不受该许可证保护。
详情见源代码的 README。
