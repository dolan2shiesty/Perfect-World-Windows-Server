# pwserver 账号数据库（accounts.db）

[Português](ACCOUNTS-DB.md) | [English](ACCOUNTS-DB.en.md) | **中文**

pwserver 把账号保存在 SQLite 数据库 `accounts.db` 中，位于 `pwserver.exe` 所在文件夹
（或 `server.properties` 中 `accounts-db` 指定的路径）。pwserver 每次登录和执行命令时都
直接查询数据库，没有缓存：网站或面板写入的内容立即生效，服务器无需停止。

数据库使用 WAL 模式。旁边的 `accounts.db-wal` 和 `accounts.db-shm` 是正常文件；服务器
运行时不要删除。打开连接时请设置超时（例如 5 秒），以便在 pwserver 写入时等待。

服务器运行时备份：在控制台使用 `backup` 命令，它会写入
`backups\manual_<日期>\accounts.db`（pwserver 也会自动备份到 `backups\auto_<日期>\`）。
服务器关闭时，直接复制 `accounts.db` 即可。

## 表

### accounts

| 列         | 类型    | 内容                                          |
|------------|---------|-----------------------------------------------|
| userid     | INTEGER | 主键；16 的倍数（完美世界的规则）             |
| name       | TEXT    | 登录名，唯一；3-32 个字符：字母、数字、_ - .  |
| passkey    | TEXT    | md5(name + 密码)，小写十六进制                |
| gm         | INTEGER | 1 = GM（下次登录时生效）                      |
| created    | INTEGER | 创建时间（unix 时间）                         |
| last_login | INTEGER | 最后登录时间（unix 时间），由 pwserver 写入   |
| last_ip    | TEXT    | 最后登录的 IP，由 pwserver 写入               |
| last_hwid  | TEXT    | 最后登录的电脑标识（空 = 客户端未发送）       |

`passkey` 使用注册时的原始名称（区分大小写）。pwserver 拒绝仅大小写不同的名称；网站也
应如此：`SELECT 1 FROM accounts WHERE name = ? COLLATE NOCASE`。

### meta

`key = 'next_userid'`：下一个新 userid。

### free_userids

已删除账号的 id（`account delete` 命令，同时删除角色）。执行删除的服务器仍在运行时
`reusable = 0`；pwserver 下次启动时变为 1。

### bans

封禁（命令 `ban`、`ban-hwid`、`ban-ip`、`unban`、`bans`）。pwserver 每次登录都会查询此
表：网站写入的封禁在下次登录时生效。要踢掉已在线的玩家，请使用 `kick`。

| 列      | 类型    | 内容                                                 |
|---------|---------|------------------------------------------------------|
| id      | INTEGER | 主键（`bans` 中显示的编号）                          |
| kind    | TEXT    | `conta`（账号）、`ip` 或 `hwid`，与所选语言无关      |
| value   | TEXT    | 账号名、IP 或电脑标识                                |
| account | TEXT    | 封禁所依据的账号（`unban <账号>` 使用）              |
| reason  | TEXT    | 原因，会显示给玩家（可为空）                         |
| created | INTEGER | 创建时间（unix 时间）                                |
| until   | INTEGER | 截止时间（unix 时间）；0 = 永久                      |

有效的封禁（`until = 0` 或 `until` 在将来）只要与该次登录的账号（不区分大小写）、IP 或
电脑标识相符即生效。要解除封禁，删除该行即可。

## 创建账号（与 pwserver 的做法相同）

```sql
BEGIN IMMEDIATE;
-- 1) 可重复使用的 id
SELECT userid FROM free_userids
 WHERE reusable = 1 AND userid NOT IN (SELECT userid FROM accounts)
 ORDER BY userid LIMIT 1;
--    找到：  DELETE FROM free_userids WHERE userid = :id;
--    未找到：:id = meta 中的 next_userid，并且
--            UPDATE meta SET value = :id + 16 WHERE key = 'next_userid';
-- 2)
INSERT INTO accounts(userid, name, passkey, gm, created)
VALUES(:id, :name, lower(hex(md5(:name || :password))), 0, strftime('%s','now'));
COMMIT;
```

SQLite 没有 `md5()`：请在网站中计算（PHP：`md5($name . $password)`）。

通过网站删除账号只会删除登录信息：角色仍保留在游戏数据库中。要全部删除，请在 pwserver
控制台使用 `account delete`。
