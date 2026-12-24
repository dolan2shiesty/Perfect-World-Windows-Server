# Tutorial: from the code to a running server

[Português](TUTORIAL.md) | **English** | [中文](TUTORIAL.zh.md)

Step by step to build the server on Windows, assemble the server folder,
enter the game and look after the server day to day.

**Contents**

1. [What you need](#1-what-you-need)
2. [Get the code](#2-get-the-code)
3. [Install the tools (MSYS2)](#3-install-the-tools-msys2)
4. [Build](#4-build)
5. [Assemble the server folder](#5-assemble-the-server-folder)
6. [First start](#6-first-start)
7. [Set up the client](#7-set-up-the-client)
8. [Play over the internet](#8-play-over-the-internet)
9. [Day to day](#9-day-to-day)
10. [Update the server](#10-update-the-server)
11. [Common problems](#11-common-problems)
12. [For those who will change the code](#12-for-those-who-will-change-the-code)

---

## 1. What you need

- Windows 10 or 11, 64-bit.
- About 10 GB free for the code and the build, plus the space of the world
  data (about 3 GB).
- [Git for Windows](https://git-scm.com/download/win).
- [MSYS2](https://www.msys2.org) (the compiler; see step 3).
- The **world data** (`gamed` folder) of a server of the same version as the
  client (Perfect World 1.5.3). It is not part of the code.
- The game **client**, with the same `elements.data` and `tasks.data` as the
  server (see [step 5](#5-assemble-the-server-folder)).

> The client and the `gamed` folder already prepared for this server are on
> MediaFire: [Perfect World - 2.5.zip](https://www.mediafire.com/file/xh9v3dftlqtqaen/Perfect_World_-_2.5.zip/file)
> (13.39 GB; about 14 GB more once extracted) and
> [gamed.zip](https://www.mediafire.com/file/pw0tnmilm8itiql/gamed.zip/file)
> (1 GB; about 2.3 GB more once extracted). Details in the
> [README](../README.en.md#client-and-world-data-gamed).
>
> To edit this data, we recommend
> [MyAceEditor](https://github.com/ipasetto/MyAceEditor). Read the
> [warning about the packages](../README.en.md#editing-the-client-and-the-server)
> first.

## 2. Get the code

> **Don't want to build?** Download the ready zip of the latest version in
> [Releases](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/releases),
> extract it to a folder and skip to [step 5](#5-assemble-the-server-folder).
> Steps 2 to 4 are only for those who will build the code.

The repository is public. In a terminal (Command Prompt, PowerShell or Git
Bash):

```
git clone https://github.com/dolan2shiesty/Perfect-World-Windows-Server.git PWServer
```

> Use a folder without accents or Chinese characters in the path, for
> example `C:\PW\PWServer`.

## 3. Install the tools (MSYS2)

1. Download and install MSYS2 from <https://www.msys2.org>, in the default
   folder `C:\msys64`.
2. In the code folder, double-click `win32\setup-msys2.bat`. It installs the
   compiler (32-bit GCC), CMake, Ninja and the libraries used by the server.
   It may take a few minutes.

If MSYS2 is in another folder, set the `MSYS2_ROOT` environment variable to
its path before running the `.bat` files.

## 4. Build

Double-click `build.bat` (or run it in a terminal, in the code folder).

- The first build takes a while (from 20 minutes to over an hour, depending
  on the computer). The next ones only rebuild what changed.
- At the end, `[build] OK` appears.

The result is in `build-win32\dist\`, already in the server's layout:

```
build-win32\dist\
  pwserver.exe     the server manager
  bin\             the services (gs, glinkd, gdeliveryd, gamedbd...)
  templates\       settings of each service
  README-en.txt    guide to commands and files (LEIA-ME.txt: Portuguese,
                   README-zh.txt: Chinese)
  LICENSE          license (GPL-3.0)
```

> If the computer freezes or becomes very slow, limit the parallel build:
> `build.bat -j 4`.

## 5. Assemble the server folder

1. Create the server folder, for example `C:\PW\Server`, and copy all the
   contents of `build-win32\dist\` into it.
2. Copy the **`gamed`** folder (world data) into it, next to `pwserver.exe`.
   The `gamed` folder of a Linux server works unchanged: pwserver fixes the
   Linux paths of `gs.conf` and `gsalias.conf` by itself (the originals are
   kept as `*.linux`).
3. **The data must be the same as the client's.** The files
   `gamed\config\elements.data` and `gamed\config\tasks.data` must be the
   same as the client's (`element\data\`). If they are of different
   versions, experience and items come out wrong and the client may close.
   When in doubt, copy the client's to `gamed\config\` (keep the originals).
   The same goes for the shop: `gshopsev.data` and `gshopsev1.data`.
4. `gamed\maps.txt` holds the map names, one line per map
   (`is05=Map name`). If it does not exist, pwserver creates one with the
   maps of `gs.conf` at the first start; edit the names as you like. They
   appear in the `maps`, `start` and `stop` commands.

Result:

```
C:\PW\Server\
  pwserver.exe
  bin\
  templates\
  gamed\           world data
  README-en.txt
  LICENSE
```

## 6. First start

1. Double-click `pwserver.exe`. The first time, it creates:
   - `server.properties`: the settings;
   - `accounts.db`: the account database;
   - `run\`: the working folders and databases of each service;
   - `logs\`: the logs (`latest.log` is the main one; see "Logs" in
     README-en.txt).
2. The services start in order. When
   `server started - players connect on port 29000` appears, it is ready.
3. Create an account and, if you want, make it a GM:
   ```
   account create myaccount mypassword
   op myaccount
   ```
4. To choose which maps start along with the server, edit `gs-instances` in
   `server.properties` (e.g. `gs01,is61,is05`) with pwserver closed and open
   it again. To see every available map, use the `maps` command.

**Language:** the first time, pwserver uses the language of Windows
(Portuguese, Chinese or, for all others, English). To change it, edit
`language` in `server.properties` (`pt-br`, `en` or `zh`) with
pwserver closed.

To shut down, type `exit` (or close the window). The databases are saved
before closing.

## 7. Set up the client

The client finds the server through the file
`element\userdata\server\serverlist.txt`. It is a **UTF-16** text file (in
Notepad: Save as → Encoding: UTF-16 LE). Example to play on the same machine
as the server:

```
Test
Auth1	29000:127.0.0.1	1
```

- The first line is the name of the server group.
- On the second, separated by TAB: the server name, `port:IP` and the zone
  number (1).
- For another machine on the network, replace `127.0.0.1` with the IP of the
  server computer. Over the internet, with the public IP (step 8).

Open the game with `ElementClient.bat` (or its shortcut) and log in with the
account created in step 6. If you use the client updater (step 9), players
open the game with `patcher\patcher.exe`, which updates it first.

## 8. Play over the internet

1. In `server.properties`, keep `link-bind-address=0.0.0.0`.
2. Open port **29000 TCP** in Windows Firewall (Inbound Rules → New Rule →
   Port → TCP 29000).
3. On the router, forward port 29000 TCP to the IP of the server computer.
4. Players use your public IP in `serverlist.txt`.

Only port 29000 needs to be open, and also **29080 TCP** if you use the
client updater (`update-server=true`). The other ports (29100, 29200,
29400...) are internal and must not be opened.

## 9. Day to day

All the commands are in `README-en.txt` and in the `help` command. The most
used:

| Command | What for |
|---|---|
| `status` | state of each service |
| `list` | online players, with the roleid of each character |
| `give <roleid> <item> [qty]` | sends items by mail |
| `give all <item> [qty]` | sends the item to everyone in the game |
| `gold <account> <amount>` | sends shop gold |
| `clan info <clan>` / `clan add <character> <clan>` | looks up and manages clans, also with everyone offline (`clan` shows all the commands) |
| `unstuck <roleid>` | frees a stuck player (takes them to a town) |
| `tp <roleid> <map>` | takes a player to a safe point of another map |
| `exp 2 3h` / `drop on 3h` | EXP and drop events |
| `events add sat 20:00-23:00 exp 2 drop` | event that turns on and off by itself every week (`events` lists) |
| `restart <service\|map>` | restarts a service or map |
| `backup` | backup of accounts, characters and names in `backups\` (with the server running) |
| `announce <text>` | notice to every online player |
| `notices 30m` | sends a text of `avisos.txt` every 30 minutes |
| `ban <account> 7d reason` / `ban-hwid <account>` | bans the account or its computer (`unban` undoes it, `bans` lists) |
| `reboot 10m` / `exit 10m` | restarts or shuts down, warning the players first (`cancel` undoes it) |
| `update publish` | publishes the client updates that are in `atualizador\novos\` |

**Settings:** `server.properties` has an index at the top and 15 sections,
with the description and the default value of each option. **Close pwserver
before editing:** it only reads the file when it opens, and some commands
write the file again. The complete list is in `README-en.txt`. The most used:

| Option | What for |
|---|---|
| `gs-instances` | maps started along with the server |
| `max-level` / `refine-max` | maximum level of the characters and of the refine |
| `calendar-signin` | calendar sign-in: EXP, spirit and awards |
| `pk-mandatory` / `pk-min-level` | mandatory PK and the level at which it starts |
| `combat-swap-*` | changing weapon, armor and accessories in combat |
| `remote-*` | services opened from anywhere (warehouse, mail, refine...) |
| `race-*` / `region-*` | races that can be created and open regions |

**Daily restart:** with `restart-schedule=05:00` in `server.properties`, the
server restarts by itself every day at that time, warning the players 10
minutes before (`restart-warning`).

**Backups:** pwserver automatically backs up the accounts, characters and
names every 6 hours (`backup-interval`), in `backups\`. The `backup` command
makes one right away. Keep copies of the `backups\` folder somewhere else.

**Astrolabe, meridians, cards and auto pot:** they can be turned off in the
"CHARACTER SYSTEMS" section of `server.properties`. `auto-pot-items` sets
which items in the inventory activate the auto pot (empty = free for
everyone).

**Service settings:** edit them in `templates\<service>\`, never in `run\`.
pwserver recreates the files of `run\` from `templates\` at every start.

**Ping:** glinkd sends the packets at intervals that change with the number
of players (`sender_interval_steps` in `templates\glinkd\gamesys.conf`). See
the section "Ping and send interval" of `README-en.txt`.

**Updating the players' client:** with `update-server=true`, pwserver
distributes new client files and the game's patcher (`patcher\patcher.exe`)
installs them by itself. Put the files in `atualizador\novos\` and type
`update publish`. In the preparation, pwserver creates by itself the key and
the folder `atualizador\client\`, which you copy to the game folder. The
patcher must be the new patcher, which is part of the client (it does not
come with the server). The step by step is in the section "Client updater"
of `README-en.txt`.

## 10. Update the server

1. Get the new code (`git pull`) and build it (`build.bat`), or download the
   zip of the new version in
   [Releases](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/releases).
2. Shut the server down (`exit`).
3. Copy from `build-win32\dist\` (or from the zip folder) to the server
   folder:
   - `pwserver.exe`;
   - `bin\*.exe` → `bin\`;
   - `templates\` → `templates\`, if the new version changes the templates
     (save your own changes first).
4. **Do not replace** `accounts.db`, `run\`, `gamed\` or
   `server.properties`.
5. Start the server.

## 11. Common problems

The most frequent ones are here; the complete list is in
[Troubleshooting](TROUBLESHOOTING.en.md).

The messages in quotes are from the game client, translated from
Portuguese.

| Symptom | Cause and solution |
|---|---|
| `port 29000 is already in use` | Another server (or another pwserver) is running. Close it. |
| The gs does not start / cannot enter the map | The `gamed` folder is missing, or `gamed-dir` in `server.properties` points to the wrong place. |
| Wrong EXP bar, strange items, client closes | The server's `elements.data`/`tasks.data` differ from the client's (step 5). |
| "The zone's map data is not in sync with the server" | The map's portals and areas in the client (`element\maps\<map>\`) and in the server (`gamed\config\<map>\`) are of different versions. See "Common problems" in README-en.txt. |
| I changed a `gamesys.conf` and nothing happened | The change was made in `run\`. Make it in `templates\` and restart pwserver. |
| `restart <service>` did not pick up the new setting | `restart` does not recreate the settings: restart the whole pwserver. |
| Stuck player | `unstuck <roleid>` (the player must be online). |
| "Prevented from logging in" | The player's account, computer or IP is banned. See it with `bans` and lift it with `unban`. |
| "The server is under maintenance" | The main world is still loading, or less than 1 minute is left for a scheduled `reboot`/`exit` (`cancel` undoes it). |
| "Repeated login, the account is locked" | Wait a few seconds or disconnect the account with `kick <account>`. |
| The build freezes the PC | Use `build.bat -j 4` (or less). |
| Patcher: "Update server failed" | `update-server=false`, the folder `atualizador\client\patcher` was not copied to the game after changing the key or the address, or port 29080 is blocked in the firewall. |
| Auction: "the auction house is not open" | The server's `auctionid.txt` does not match the client's. See "Common problems" in README-en.txt. |

The main log of each run is in `logs\latest.log` (start and stop of the
services, errors and a summary of each map). The complete messages of each
map and service are in `logs\mapas\` (maps) and `logs\servicos\` (services),
and the actions of the players and GMs in `logs\jogadores\` (players) and
`logs\gm\`.

## 12. For those who will change the code

- The structure of the code and the decisions of the port are in the
  [README](../README.en.md).
- To rebuild only a part, open the **MSYS2 MINGW32** terminal and use Ninja
  in the code folder:
  ```
  ninja -C build-win32 -j 6 gs glinkd dist
  ```
  The `dist` target updates `build-win32\dist\`.
- The account database (`accounts.db`) is documented in
  [ACCOUNTS-DB.en.md](../win32/pwserver/ACCOUNTS-DB.en.md), for websites or
  external panels.
- Several files of the original code are in GBK (Chinese). Edit them with an
  editor that preserves the encoding.
