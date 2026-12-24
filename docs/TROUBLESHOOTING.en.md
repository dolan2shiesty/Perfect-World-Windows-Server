# Troubleshooting

[Português](TROUBLESHOOTING.md) | **English** | [中文](TROUBLESHOOTING.zh.md)

Errors that may appear when assembling, starting and using the server, with
the probable cause and what to do. Names and numbers in the messages change
from case to case.

1. [Where to start](#1-where-to-start)
2. [The server does not start](#2-the-server-does-not-start)
3. [The map does not load or crashes](#3-the-map-does-not-load-or-crashes)
4. [The player cannot enter](#4-the-player-cannot-enter)
5. [Errors inside the game](#5-errors-inside-the-game)
6. [Options that seem not to work](#6-options-that-seem-not-to-work)
7. [Console commands](#7-console-commands)
8. [Client updater](#8-client-updater)
9. [Building](#9-building)
10. [How to ask for help](#10-how-to-ask-for-help)

## 1. Where to start

1. Type `status`: it shows which services are running.
2. Open `logs\latest.log` and look for the **first** error message. The next
   ones are usually a consequence of it.
3. For more details, see `logs\mapas\<map>\` (maps) and `logs\servicos\`
   (services).
4. Before replacing files or restoring data, shut down with `exit` and keep a
   copy of what you are going to change.

## 2. The server does not start

| Message or symptom | Probable cause | What to do |
|---|---|---|
| Windows or the antivirus blocks `pwserver.exe` | The programs have no digital signature | Make sure the zip came from the [Releases](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/releases) page. Only then allow the server folder; do not turn the whole antivirus off. |
| `folders bin\ and templates\ not found next to pwserver.exe` | `pwserver.exe` was opened from inside the zip or moved alone | Extract the whole zip and open `pwserver.exe` from the extracted folder. |
| `gs.exe not found` (or another service) | The file is missing from `bin\`; the antivirus may have removed it | Copy the file again from the zip and check the antivirus quarantine. |
| `template ... not found` | Incomplete `templates\` folder | Copy `templates\` from the zip of the same version. |
| `port 29000 is already in use` | Another pwserver or another program uses the port | Close the other server. To find the program: `netstat -ano` and look for `:29000`; the last number is the PID. |
| `without the account database the server cannot authenticate` | `accounts.db` could not be opened: folder without write permission, file in use or damaged | Use a normal folder such as `C:\PW\Server` (not `Program Files`), close programs that have the file open, or restore a backup. |
| `... ended right after starting` / `ended while starting (code ...)` | The service found an error in the settings or the data | See the messages just above and `logs\servicos\`. If you changed something in `templates\`, go back to the original version. |
| `... did not open port ... within ... s` | The service froze or the computer is very slow | Restart pwserver. If it happens again, see that service's log. |
| File errors that only happen in one folder | Accents in the path | Use a path without accents or symbols. |

## 3. The map does not load or crashes

| Message or symptom | Probable cause | What to do |
|---|---|---|
| `world data not found in gamed\config\` | The `gamed` folder is missing, or it was nested (`gamed\gamed\`) | Keep `gamed\config\` right below the server folder, or adjust `gamed-dir`. |
| `instance ... does not exist in gs.conf - ignored` | Wrong name in `gs-instances` | See the names with the `maps` command. |
| `the gs ended before loading the main world` | Incomplete or incompatible world data | See `logs\mapas\gs01\`. If you edited the data, go back to the originals and test again. |
| `the main world was not ready within ... s` | Slow computer, or the map froze while loading | Wait: the login opens when it connects. If it does not, see the `gs01` log. |
| `... stopped unexpectedly (code 0x...)` | The service crashed. `0xc0000005` is an invalid memory access | With `auto-restart=true` it comes back by itself. Write down the time and what the players were doing, and keep the logs. |
| `... crashed 4 times in 5 minutes - automatic restart disabled` | The error repeats at every start | Fix the cause (see the log) and use `restart <map>`. |
| The map loads, but NPCs, monsters or resources are missing | Entries that do not exist in the data | With pwserver closed, set `log-load-warnings=true`; open it and see the list in the log. Turn it off afterwards. |
| The map crashes with code `0xc000001d` when players form a party | Defect of the versions up to 3.1 | Update to the latest version. |
| The main map crashes (the gs stops unexpectedly) with many players | Defect of versions 2.0 to 2.6: the log of player actions fell behind and froze the map | Update to the latest version. |
| A player's map is off | The map is not in `gs-instances` | Start it with `start <map>`. Meanwhile, the player enters at `fallback-pos`. |

## 4. The player cannot enter

The texts in quotes are from this project's client, translated from
Portuguese; another client may show other words.

| Message or symptom | Probable cause | What to do |
|---|---|---|
| "Cannot connect to the server" | Server off, wrong IP or port in `serverlist.txt`, or port blocked | First test on the server's own computer with `127.0.0.1`. Then check the IP, the Windows Firewall and the router (port 29000 TCP). |
| Works on the local network but not over the internet | Port not forwarded, or a provider that shares the public IP (CGNAT) | Forward port 29000 TCP. If the router's internet IP differs from the one shown by "my IP" sites, ask the provider about CGNAT. |
| From inside the house, the public IP does not connect | The router does not loop back to its own network | On the local network, use the server's local IP. |
| The server list is empty or wrong | `serverlist.txt` saved in another encoding or without TABs | Save it in UTF-16 LE and separate the fields with TAB ([step 7](TUTORIAL.en.md#7-set-up-the-client)). |
| Account or password refused | The account does not exist or the password is wrong | Check the account with `accounts`. If it does not exist, the console says `login refused: account ... does not exist`. To change the password: `account passwd <account> <password>`. |
| "The server is under maintenance" | The main world is still loading, or less than 1 minute is left for a scheduled shutdown | Wait for `server started`, or use `cancel`. |
| "Prevented from logging in" | Account, computer or IP banned | `bans` shows it and `unban` lifts it. |
| "Repeated login, the account is locked" | The account is still connected | Wait a few seconds or use `kick <account>`. |
| Only some players of the same house or internet café can enter | Limit of connections per IP | Raise `max-conn-per-ip` and open pwserver again. |
| "Failed to create character" | Blocked race (`race-*=false`) | Set the option to `true` and open pwserver again, or choose another race. |

## 5. Errors inside the game

| Message or symptom | Probable cause | What to do |
|---|---|---|
| Wrong EXP bar, swapped items or client closing | Different `elements.data` or `tasks.data` in the client and the server | Use the files of the same package on both sides. |
| "The zone's map data is not in sync with the server" | Portals and areas of the map are of different versions | Use `region` and `precinct` of the same package in the client and the server. The game goes on, but portals may fail. |
| Wrong items or prices in the shop | `gshopsev.data` / `gshopsev1.data` do not match the client's shop | Use the files of the same version. |
| "Service not available" or "This service is not available here" | Service turned off in `server.properties` (`remote-*`, `astrolabe`, `meridian`, `cards`) or NPC too far away | Check the option. With `remote-*=false`, talk to the NPC in town. |
| The bank, mail, refine, stone or pet buttons do not open even with `true` | NPC 60066 does not exist in the map the player is in | Use a `gamed` that has this NPC in the map. |
| In Pan Gu, the character is pulled back when walking, or a leap does not work | Closed region (`region-*=false`) | This is expected. GMs can enter. |
| Cannot change equipment in combat | `combat-swap-weapon`, `combat-swap-armor` or `combat-swap-accessories` set to `false` | This is expected; leave combat or change the option. |
| "There is no such item in the bag" when turning on the auto pot | One of the items of `auto-pot-items` is missing | Give the item, or leave the option empty to allow everyone. |
| The bonus of the astrolabe, meridians or cards is gone | The system is turned off | Set it back to `true` and open pwserver again. Nothing is erased. |
| Auction: "the auction house is not open" | `auctionid.txt` differs from the client's | See "Common problems" in README-en.txt. |
| The calendar sign-in button does nothing | `calendar-signin=false` | This is expected; to allow it, set it back to `true` and open pwserver again. |
| The game refuses the refine and spends no material | The item reached the level of `refine-max` | This is expected. To allow more, raise the option (up to 12). Up to version 2.7 the limit was always +8. |
| The new character is born a little away from the spot chosen in `templates` | The client's minimap cuts the decimal place of the coordinate | Use one decimal place in `birthplace`, for example `512.5 648.3`. |
| Stuck character | Invalid position | `unstuck <roleid>`, with the player online. |

## 6. Options that seem not to work

| Symptom | Probable cause | What to do |
|---|---|---|
| I changed `server.properties` and nothing happened | The file is read when pwserver opens | Shut down with `exit`, edit and open it again. |
| I changed `server.properties` and it went back | It was edited with pwserver open, and a command (`exp`, `drop`, `events` or `notices`) wrote the file again | Close pwserver before editing. |
| I used `restart` or `reboot` and the option did not change | Those commands do not read `server.properties` | Close pwserver with `exit` and open it again. |
| I changed a `gamesys.conf` and it went back | The edit was made in `run\` | Edit it in `templates\` and restart pwserver. |
| `restart <service>` did not pick up the change | `restart` does not recreate the settings | Restart the whole pwserver. |
| A modified client ignores `auto-pot` | This option is obeyed only by the client | The server cannot enforce it through the option. |
| `restart-schedule: invalid time` | Wrong format | Use `HH:MM`, for example `05:00`. |
| `event-schedule: invalid event` | Wrong day, time or multiplier | Write it like `sat 20:00-23:00 exp 2 drop`. The wrong event is ignored. |
| The scheduled event did not start | Wrong PC clock, or a manual event in progress | Check the Windows time and the `events`, `exp` and `drop` commands. |
| The automatic notices do not appear | `avisos.txt` only has lines with `#`, or nobody is in the game | See the `notices` command. |
| `refine-max=... is invalid` | Value outside 1 to 12 | Fix the number; until then 12 applies. |
| `max-level=... is invalid` or `pk-min-level=... is invalid` | Value outside 1 to 150 | Fix the number; until then the default applies. |

## 7. Console commands

| Message | Probable cause | What to do |
|---|---|---|
| `gamedbd did not answer` / `gfactiond did not answer` / `gdeliveryd is not connected` | The service is still starting or has crashed | See `status` and try again. |
| `character ... not found` | The number is not a character's | Use the roleid shown by `list`. |
| `item ... does not exist in the server's elements.data` | Wrong ID, or one from another version | Check the ID in the server's `elements.data`. |
| `the mail refused the letter` | Mailbox full | Ask the player to empty it and repeat `give`. |
| `a delivery to everyone is still in progress` | The previous `give all` has not finished | Wait for the message with the total. |
| `unstuck only works with the player online` | The player left | Repeat it when they enter. |
| `the backup in ... is incomplete` | Disk full or file in use | See the messages above and the free space. Do not rely on this backup. |
| `... line ...` and `mistake(s): fix them and use 'templates apply' again` | A wrong value or ID in `modelos\<Class>.txt` | Fix the line shown and repeat. Nothing was changed. |
| I applied the template and the new character is still the same | gamedbd still uses the old templates | Use `restart gamedbd` and create another character. Existing ones do not change. |
| I need to restore a backup | - | Follow the `RESTORE.txt` that is inside the backup's folder. |

## 8. Client updater

| Message or symptom | Probable cause | What to do |
|---|---|---|
| "Update server failed" | `update-server=false`, port 29080 blocked, or an old key/address in the client | Check the option and the firewall, and copy `atualizador\client\patcher` to the game again. |
| "Update server busy" | The client's version is higher than the server's | Set the client's `config\element\version.sw` back to the server's version. |
| `update: could not use port 29080` | Another program uses the port | Close it; or change `update-port` and copy the `patcher` folder to the client again. |
| `update: ... - nothing was published` | A file could not be read or written | Close programs that have the files open and repeat `update publish`. |

## 9. Building

| Message or symptom | Probable cause | What to do |
|---|---|---|
| `MSYS2 not found` / `toolchain not found` | MSYS2 not installed or in another folder | Run `win32\setup-msys2.bat`, or set `MSYS2_ROOT`. |
| The computer freezes | Too many files compiled at once | Use `build.bat -j 4` or less. |
| `Permission denied` when generating an `.exe` | The server is open from `build-win32\` | Close it and build again. |

## 10. How to ask for help

Open an [issue](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/issues) with:

- the version (first line of the console, for example `pwserver 3.2`) and
  the Windows version;
- what you did, what you expected and what happened;
- the first error message and a few lines before it;
- whether you use this project's client and `gamed` or others.

> [!CAUTION]
> Issues are public. **Never send** `accounts.db`, the `backups\` and `run\`
> folders, or `atualizador\chave-privada.pem` (the private key). Before
> pasting a log, erase account names, IP addresses and the players' chats.
