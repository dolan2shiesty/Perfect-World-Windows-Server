# PW Server — Windows

[Português](README.md) | **English** | [中文](README.zh.md)

Source code of the Perfect World 1.5.3 server, ported to run natively on
Windows (32-bit, MinGW). A manager of its own, `pwserver.exe`, runs every
service in a single console window, in the style of a Minecraft server: one
`server.properties` and console commands. The console, the notices, the logs
and `server.properties` come in Portuguese, English or Chinese (option
`language`).

> [!WARNING]
> **Not recommended for production.** With real people, this server has only
> been tested by a few players at a time. Version 2.7 went through a load
> test with up to 1500 simulated players, with no disconnections, but on the
> server's own PC, only with the main map and for a few minutes. Use it for
> study, tests and small servers, and keep backups.
>
> **Use the latest version.** Up to 3.1, the map crashes when players form a
> party; from 2.0 to 2.6, also with many players (about 500 in the test).

**Starting from zero?** Follow the [step-by-step tutorial](docs/TUTORIAL.en.md):
build, assemble the server folder, set up the client and play.

The guide for whoever runs the server (commands, settings, logs, files) is
in [win32/README-en.txt](win32/README-en.txt), which also ships in the ready
folder (`dist`).

**Got an error?** See [Troubleshooting](docs/TROUBLESHOOTING.en.md): messages,
probable causes and what to do.

What changed in each version: [docs/CHANGELOG.en.md](docs/CHANGELOG.en.md).

## Client and world data (gamed)

The game client and the `gamed` folder (world data) are not part of this
repository. Both, already prepared for this server, are on MediaFire:

| Download | Size | What it is |
|---|---|---|
| [Perfect World - 2.5.zip](https://www.mediafire.com/file/xh9v3dftlqtqaen/Perfect_World_-_2.5.zip/file) | 13.39 GB | the game client |
| [gamed.zip](https://www.mediafire.com/file/pw0tnmilm8itiql/gamed.zip/file) | 1 GB | the world data, to extract next to `pwserver.exe` |

The client's texts are in Portuguese. The `language` option changes the
server, not the client.

To check that the download is complete, compare the SHA-256 (in PowerShell:
`Get-FileHash "Perfect World - 2.5.zip"`):

```
490e098dca13748c3135586c41cafdc4c82d3c57b6605c6edc00c6881571f2ff  Perfect World - 2.5.zip
e306a2386fe5e2e6261110ebf2d1c9f5722e33522dc28da1ed7fced0da34d89d  gamed.zip
```

The client number does not follow the server number: client 2.5 is the
current one and works with server 3.2.

How to install: [step 5 of the tutorial](docs/TUTORIAL.en.md#5-assemble-the-server-folder)
(server) and [step 7](docs/TUTORIAL.en.md#7-set-up-the-client) (client).

### Editing the client and the server

To edit the data (`elements.data`, `tasks.data`, shop, `.pck` packages and
others), we recommend [MyAceEditor](https://github.com/ipasetto/MyAceEditor),
a free and open source editor (GPL-3.0). It is by another author and is not
part of this project.

> [!IMPORTANT]
> **Before editing a client package (`.pck` or `.pkx`), make a copy of it.**
> To take less space, identical files inside the same package share the same
> data. MyAceEditor and the client updater handle this well, and extracting
> and rebuilding the package is also safe. An editor that writes over the
> original file, however, may also change the files identical to it.

## Building on Windows

1. Install [MSYS2](https://www.msys2.org) (default folder `C:\msys64`).
2. Run `win32\setup-msys2.bat` once: it installs GCC, CMake, Ninja and the
   libraries (OpenSSL, PCRE2, libiconv, libxml2, SQLite, zlib, Python) of
   the MINGW32 environment.
3. Run `build.bat`.

The result is in `build-win32\`:

| Folder | Contents |
|---|---|
| `build-win32\bin\` | the compiled executables |
| `build-win32\dist\` | the server ready to copy: `pwserver.exe`, `bin\`, `templates\`, `README-en.txt` (and `LEIA-ME.txt`, `README-zh.txt`), `LICENSE` |

To rebuild only a part, use Ninja directly in the MINGW32 shell, for example
`ninja -C build-win32 -j 6 gs glinkd dist`. Limit the jobs (`-j`): building
everything in parallel uses a lot of memory.

The `gamed` folder (world data) is not part of the code: see "World data" in
README-en.txt.

## Structure

| Folder | What it has |
|---|---|
| `cnet/` | network services: `gdeliveryd`, `glinkd`, `gamedbd`, `gfactiond`, `uniquenamed`, `logservice`, and the network part of the gs (`gamed/`) |
| `cgame/` | the map server `gs` (`cgame/gs/`) and its libraries |
| `share/`, `iolib/`, `PWSL/` | common libraries (GNET network, threads, configuration) |
| `cskill/` | skills |
| `win32/compat/` | POSIX → Windows layer (sockets, `poll`, `fork`, signals, timers...) used by every service |
| `win32/include/` | substitute POSIX headers for MinGW |
| `win32/pwserver/` | the `pwserver.exe` manager |
| `win32/templates/` | service settings copied to `dist\templates` |
| `win32/tools/` | build tools (`itemdb.exe`, ELF→COFF assembly converter) |
| `win32/dist.cmake` | assembles the `dist` folder |
| `CMakeLists.txt`, `build.bat` | Windows build |

### pwserver

| File | Responsibility |
|---|---|
| `main.cpp` | startup and the console loop |
| `console.cpp/.h` | `help` and the handling of each command |
| `players.cpp/.h` | commands on players: `give`, `gold`, `unstuck`, `tp` |
| `clans.cpp/.h` | clan commands (`clan`): they read gamedbd and make the changes through gfactiond (`cnet/gfaction/factionadminop.hrp`), as if they were the leader |
| `actions.cpp/.h` | text of the `jogadores` (players), `gm` and `chat` logs, from the marked lines of the services |
| `events.cpp/.h` | EXP and drop events |
| `schedule.cpp/.h` | scheduled events (`events`, `event-schedule`) and automatic notices (`notices`, `avisos.txt`) |
| `backup.cpp/.h` | backups of accounts, characters and names (`backup` and the automatic one of `backup-interval`), with `RESTORE.txt` |
| `templates.cpp/.h` | `templates export` / `templates apply`: starting characters of each class |
| `bans.cpp/.h` | bans by account, computer (hwid) and IP (`ban`, `ban-hwid`, `ban-ip`, `unban`, `bans`) |
| `shutdown.cpp/.h` | `announce`, and the restart and shutdown with a countdown (`reboot`, `exit <time>`, `restart-schedule`) |
| `updater.cpp/.h` | client updater: `update` command, signed publishing and the HTTP server that the game's patcher accesses |
| `services.h` | the services: working folders, generation of the `gamesys.conf` files, start and stop order, watchdog, maps, reading each service's output |
| `mapnames.h` | map names, used to create `gamed\maps.txt` when it does not exist |
| `auth.h` | built-in auth (replaces `gauthd`): login (with the bans), online list, mail, gold |
| `accounts.h` | account database `accounts.db` (SQLite); the format is in [ACCOUNTS-DB.en.md](win32/pwserver/ACCOUNTS-DB.en.md) |
| `lang.h`, `lang.cpp` | translations: the Portuguese text of the code is the key, and `T()` returns the English or the Chinese |
| `gnet.h` | GNET network format and single RPCs to the services |
| `props.h` | `server.properties` (options, sections and descriptions) and INI file editing |
| `common.h` | includes, utilities and the log (console, `logs\latest.log` and the daily files of `logs\`) |

## Important points of the port

- **Settings:** pwserver recreates `run\<service>\gamesys.conf` from
  `templates\` at every start. Permanent changes go in `win32/templates/`
  (code) or in `templates\` (installed server).
- **gs ↔ glinkd communication:** on Linux it used unix sockets; on Windows
  it is local TCP, with `tcp_nodelay` on.
- **glinkd send interval:** dynamic, by the `sender_interval_steps` line
  (see README-en.txt). The glinkd clock moves in 10 ms steps.
- **Commands from pwserver to the gs:** they use `GMSetGameAttri` through
  gdeliveryd. Attributes 230 (`unstuck`) and 231 (`tp`) are exclusive to
  pwserver: they are passed on to the gs without being stored.
- **`give` items:** the item content is generated by the gs itself
  (`gs.exe --itembody <elements.data> <id>`), so that the attributes already
  show in the mail.
- **`templates`:** the attributes per level of each class and the list of
  skills also come from the gs (`gs.exe --modelinfo <elements.data>`).
- **`server.properties` options in the services:** pwserver passes the
  options the services need through environment variables
  (`PW_LOG_ACTIONS`, `PW_BLOCKED_REGIONS`, `PW_COMBAT_SWAP_OFF`,
  `PW_BLOCKED_CLASSES`, `PW_MAX_LEVEL`, `PW_PK_MIN_LEVEL`, `PW_REFINE_MAX`,
  `PW_SIGNIN_OFF`,
  `PW_AUTO_POT_ITEMS`, `PW_LANG`...), read in `cgame/gs/config.h`,
  `cgame/gs/playertemplate.cpp` and gdeliveryd. `pk-mandatory` becomes the
  `pvp` of gdeliveryd's `gamesys.conf`.
- **Languages:** a new pwserver text needs a line in `lang.cpp`; the texts
  of the player actions are in `cgame/gs/actionlang.h`. A text without a
  translation comes out in Portuguese.
- **Logs:** pwserver reads the output of each service and splits it in
  `logs\`. Actions become marked lines in the output of the services:
  `@@act` (gs, text ready in `cgame/gs/actionlog.h`), `@@gm` and `@@fl` (GM
  records and "formatlog", mirrored in `cnet/logclient/glog.cpp` and
  `share/common/log.h`), `@@mail` (gamedbd) and the `chat :` lines of glinkd
  and gfactiond. pwserver translates these lines in
  `win32/pwserver/actions.cpp`; they do not go to the services' common logs.
- **Bans:** at each login, the auth sends gdeliveryd a `QueryUserForbid_Re`
  for the account: with a ban, gdeliveryd refuses the login and shows the
  player the reason and the time (`AnnounceForbidInfo`); without one, the
  empty list erases what it had stored.
- **Client updater:** pwserver serves the files over HTTP in the format the
  game's patcher reads (lists signed with RSA/SHA-1, names in base64, files
  with zlib). The format is described at the top of
  `win32/pwserver/updater.cpp`.

## Linux

This repository builds only for Windows. The original Linux build (Makefiles
and scripts) was removed; it is still in the git history.

## License

The parts created by this project are free software, under the
[GNU General Public License v3](LICENSE) (GPL-3.0):

- the `pwserver` manager (`win32/pwserver/`);
- the Windows compatibility layer (`win32/compat/`, `win32/include/`);
- the build tools and scripts (`win32/tools/`, `win32/dist.cmake`,
  `win32/setup-msys2.bat`, `build.bat`, `CMakeLists.txt`);
- the documentation (`README*.md`, `docs/`, `win32/LEIA-ME.txt`,
  `win32/README-*.txt`);
- the changes made by this project to the original code.

Copyright (C) 2026 dolan2shiesty and contributors.

**The original code of the Perfect World server** (the rest of the
repository, such as `cnet/`, `cgame/`, `share/`, `iolib/`, `PWSL/`,
`cskill/` and the settings in `win32/templates/`) belongs to its respective
owners and is **not** covered by this license: this project has no rights
over it and cannot license it.
