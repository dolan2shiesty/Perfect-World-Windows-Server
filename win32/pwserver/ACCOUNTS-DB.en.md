# pwserver account database (accounts.db)

[Português](ACCOUNTS-DB.md) | **English** | [中文](ACCOUNTS-DB.zh.md)

pwserver keeps the accounts in an SQLite database: `accounts.db`, in the
`pwserver.exe` folder (or the path in `accounts-db` in `server.properties`).
pwserver queries the database at each login and command, without a cache:
whatever a website or panel writes takes effect right away, with the server
running.

The database uses WAL mode. The files `accounts.db-wal` and `accounts.db-shm`
next to it are normal; do not delete them with the server running. Open the
connection with a timeout (for example 5 s) to wait if pwserver is writing.

Backup with the server running: the `backup` command in the console, which
writes to `backups\manual_<date>\accounts.db` (pwserver also makes automatic
backups in `backups\auto_<date>\`). With the server off, just copy
`accounts.db`.

## Tables

### accounts

| column     | type    | contents                                              |
|------------|---------|-------------------------------------------------------|
| userid     | INTEGER | key; multiple of 16 (a Perfect World rule)            |
| name       | TEXT    | login, unique; 3-32 characters: letters, digits, _ - . |
| passkey    | TEXT    | md5(name + password) in lowercase hex                 |
| gm         | INTEGER | 1 = GM (takes effect at the next login)               |
| created    | INTEGER | creation (unix time)                                  |
| last_login | INTEGER | last login (unix time), written by pwserver           |
| last_ip    | TEXT    | IP of the last login, written by pwserver             |
| last_hwid  | TEXT    | identification of the computer of the last login (empty = the client did not send it) |

`passkey` uses the name exactly as it was registered (case matters).
pwserver refuses names that differ only in case; a website must do the same:
`SELECT 1 FROM accounts WHERE name = ? COLLATE NOCASE`.

### meta

`key = 'next_userid'`: next new userid.

### free_userids

Ids of deleted accounts (`account delete` command, which also deletes the
characters). `reusable = 0` while the server that deleted them is still
running; it becomes 1 at the next start of pwserver.

### bans

Bans (commands `ban`, `ban-hwid`, `ban-ip`, `unban`, `bans`). pwserver
queries the table at each login: a ban written by a website takes effect at
the next login. To disconnect someone already online, use `kick`.

| column  | type    | contents                                                 |
|---------|---------|----------------------------------------------------------|
| id      | INTEGER | key (the number shown in `bans`)                         |
| kind    | TEXT    | `conta` (account), `ip` or `hwid`, in any language       |
| value   | TEXT    | the account name, the IP or the computer identification  |
| account | TEXT    | the account it was made from (used by `unban <account>`) |
| reason  | TEXT    | reason, shown to the player (may be empty)               |
| created | INTEGER | when it was made (unix time)                             |
| until   | INTEGER | until when it holds (unix time); 0 = permanent           |

The ban that applies is the active one (`until = 0` or `until` in the
future) that matches the account (ignoring case), the IP or the computer
identification sent in that login. To lift a ban, delete the row.

## Creating an account (as pwserver does)

```sql
BEGIN IMMEDIATE;
-- 1) reusable id
SELECT userid FROM free_userids
 WHERE reusable = 1 AND userid NOT IN (SELECT userid FROM accounts)
 ORDER BY userid LIMIT 1;
--    found:     DELETE FROM free_userids WHERE userid = :id;
--    not found: :id = next_userid from meta, and
--               UPDATE meta SET value = :id + 16 WHERE key = 'next_userid';
-- 2)
INSERT INTO accounts(userid, name, passkey, gm, created)
VALUES(:id, :name, lower(hex(md5(:name || :password))), 0, strftime('%s','now'));
COMMIT;
```

SQLite has no `md5()`: compute it in the website (PHP:
`md5($name . $password)`).

Deleting an account through the website removes only the login: the
characters remain in the game database. To delete everything, use
`account delete` in the pwserver console.
