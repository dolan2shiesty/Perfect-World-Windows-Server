# Version history

[Português](CHANGELOG.md) | **English** | [中文](CHANGELOG.zh.md)

To update an installed server, with it off: copy `pwserver.exe` and
`bin\*.exe` over the old ones. Do not replace `accounts.db`, `run\`,
`gamed\` or `server.properties`: the new options are added to
`server.properties` by themselves at the first start.

Up to version 2.4 the commands had only their Portuguese names; below, the
English name comes in parentheses.

## 3.2

The client stays the same. Replace `pwserver.exe` and `bin\gs.exe`.

- **Fixed: the map crashed when players formed a party (every version up to
  3.1).** The error came from the original code: a function ended without
  returning its value, and the map closed with code `0xc000001d`.
- Fixed three other functions with the same error: one of a skill and two of
  the arena, which is off.
- Fixed: the map crashed (code `0xc0000094`) when a list of randomly drawn
  quests had no quest in the server data.

## 3.1

The client stays the same. Replace `pwserver.exe`, `bin\gs.exe` and
`bin\gdeliveryd.exe`.

- `calendar-signin`: turns the calendar sign-in on or off (default `true`, as
  it always was). With `false`, the server refuses the sign-in, the late
  sign-in and the awards, with any client: nobody gains EXP or spirit from
  it. The button stays in the client but does nothing.
- The Guan Yu arena (3x3/6x6) no longer opens at 21:30 or notifies the
  players. It already did not work, because no map of the server hosts it.
  There is no option to turn it back on: that takes changing
  `ARENABATTLE_ENABLED` (`cnet/gdeliveryd/arenabattleman.h`) and
  `ARENA_ENABLED` (`cgame/gs/config.h`) to 1, compiling, and having a map
  that hosts it.
- Documentation reviewed.

## 3.0

The client stays the same. Replace `pwserver.exe` and `bin\gfactiond.exe`.

- Clan commands in the console, which also work with the leader and the
  members offline:
  - `clan list`, `clan info <clan>` and `clan of <character>`: lookup.
  - `clan add <character> <clan>`: puts the character in the clan as a member.
  - `clan kick <character>`: removes them from the clan right away.
  - `clan rank <character> <rank>`: changes the rank (vice, major, captain or
    member).
  - `clan leader <character>`: hands the leadership over; the old leader
    becomes a member.

  The changes follow the game's rules (member and rank limits), and those
  online see them at once, as if the leader had done it in the game.

## 2.8

The client stays the same. Replace `pwserver.exe` and `bin\gs.exe`.

- `refine-max`: maximum equipment refine level, from 1 to 12 (default 12). Up
  to 2.7 the limit was +8, fixed in the server; to keep it as it was, use
  `refine-max=8`.
- `server.properties` reorganized: an index at the top, 15 numbered sections,
  shorter texts and the default value of each option. Your file is converted
  at the first start, and the values are kept.
- Documentation reviewed. Important correction: the options of
  `server.properties` only take effect when pwserver is closed and opened
  again. The guides said "when the maps restart", which did not work.

## 2.7

Only the server changed; the client stays the same. Replacing `pwserver.exe`
is enough.

- **Fixed: the map crashed with many players (versions 2.0 to 2.6).** For each player action
  written to `logs\jogadores`, pwserver read the list of maps again; with
  hundreds of players the log fell behind, the gs waited to write and was
  ended. Writing is now fast, and a late log no longer holds the services.
- Scheduled events (`event-schedule`, command `events`): EXP and drop turn on
  and off by themselves every week, telling the players (`event-announce`).
  E.g. `events add sat 20:00-23:00 exp 2 drop`.
- Automatic notices (`notice-interval`, command `notices`): the texts of
  `avisos.txt` are sent to the players from time to time. `{event}` shows the
  current event or the next one.
- `give all <item> [qty]`: sends the item by mail to every player in the game.

## 2.6

Only the server changed; the client stays the same.

- `combat-swap-accessories` (new option): changing the necklace, belt and
  rings in combat left `combat-swap-armor`, which now covers only helmet,
  cape, chest, leggings, boots and bracers. When updating, it starts with the
  same value as your `combat-swap-armor`.
- `equip-macro` removed: the equipment macro is always available, and
  `combat-swap-*` still decides whether a change in combat is accepted. Those
  who used `equip-macro=false` see the button again; the line leaves
  `server.properties` by itself.
- `templates export` / `templates apply` (starting characters) now use one
  simple text file per class instead of the `.xml`: level, attributes, coins,
  birthplace, items by ID and skills.
  - When the level changes, HP, MP and attribute points follow.
  - `ALL.txt` gives the same items to every class.
  - The files are checked first: a mistake shows the file and the line, and
    nothing is changed.
  - The complete `.xml` is still there in `templates export xml` / `templates
    apply xml`, in the folder `modelos\xml`.
- Fixed: the console could hang when `templates` or `give` was used while the
  services were still starting.

## 2.5.1

Only the server changed; the client stays the same.

- Remote service buttons (`remote-*`): with `false`, the server also refuses
  the service when a modified client calls the remote service NPC directly.
  Before, this was a way around the option, including for the repair and the
  account bank. Normal NPCs keep working.
- Pan Gu regions (`region-*`): with `false`, nobody can enter with leaping
  skills either, nor by being pushed or pulled.
- Documentation: new [troubleshooting](TROUBLESHOOTING.en.md) guide;
  `equip-macro` is obeyed only by the client.

## 2.5

- Languages: the console, the notices to the players, the logs and
  `server.properties` come in Portuguese, English or Chinese (new option
  `language`: `pt-br`, `en` or `zh`). A server already installed stays in
  Portuguese. The documentation is also in the three languages.
- The Portuguese commands accept their English name: `announce`, `reboot`,
  `cancel`, `templates export`/`apply` and `update publish`.
- New options `astrolabe`, `meridian` and `cards` (default `true`): with
  `false`, the system is blocked and the bonus of those who already have it
  is suspended. Nothing is deleted: everything comes back when turned on
  again.
- New options `auto-pot` (default `true`) and `auto-pot-items`: they turn
  off the automatic use of potions, or choose which items in the inventory
  activate it (empty = free for everyone). They hold in this project's
  client; a client from elsewhere may ignore them.
- License: the parts created by this project (pwserver, Windows
  compatibility, build and documentation) are now GPL-3.0 (`LICENSE` file,
  which now ships in the server folder). The original code of the Perfect
  World server is not covered by it.
- Blocked race (`race-*`): when refusing the creation, the server answers
  with the game's standard error ("Failed to create character"), which does
  not need a modified client to appear. Before, it used a message of its
  own.
- Documentation: direct links to download the client and the `gamed` folder,
  and the recommendation of MyAceEditor to edit the data.

## 2.4

**Game rules**

- New option `skill-learn-anywhere` (default `true`, as before): with
  `false`, skills are only bought by talking to the class master, as in
  version 1.2.6; the skill window (R) no longer buys at a distance.

**Security**

- The default `ptemplate.conf` (used when `gamed` does not bring one) comes
  with `debug_command_mode = inactive`: the map's test commands are off. An
  existing `gamed\ptemplate.conf` is not changed.

**Map names**

- `is40` is now called "Palácio Subterrâneo de Morai/Base Clã" (Morai
  underground palace/faction base; the map also has parts of the faction
  base).
- `arena01` to `arena04` are the arenas of the cities: City of Swords (where
  the Theatre of Blood takes place), City of the Lost, City of the Plume and
  Archosaur.

## 2.3

**Security**

- The test commands of the map server (turned on by
  `debug_command_mode = active` in `gamed\ptemplate.conf`) now work only for
  GM accounts. Before, with that option on, any player with a modified
  client could create money, level up and get items. Recommended: leave
  `debug_command_mode = inactive`.
- The 3x3/6x6 arena is off: no map of the server hosts it, and the ticket
  request gave a free item to any player. The requests to queue, to accept
  the fight and for the ticket are now refused.

**Map names**

- If `gamed\maps.txt` does not exist, pwserver creates one with the maps of
  `gs.conf`, already with the Portuguese names of the maps it knows. An
  existing `maps.txt` is never changed. The old list in English, with maps
  that most packages do not have, is gone.
- The default `gs.conf` (used when `gamed` does not bring one) no longer has
  `gs02__` (a disabled copy of the main world) or `a106` (a map the 1.5.3
  client does not have).

## 2.2

**Notices and restart with a countdown**

- New command `anunciar <text>` (`announce`): notice to every online player,
  in a banner at the top of the screen and in the chat.
- New commands `reiniciar [time] [reason]` (`reboot`) and
  `exit <time> [reason]`: they restart or shut down the server, warning the
  players first (for example, 10, 5, 2 and 1 minute before). In the last
  minute, new logins are refused. `cancelar` (`cancel`) undoes whatever is
  scheduled.
- Automatic daily restart: `restart-schedule` (e.g. `05:00`) and
  `restart-warning` (how early the warnings begin, default `10m`), in the
  "PROCESSES AND MAPS" section of `server.properties`.

**Game rules**

- `max-level`: maximum level of the characters (1 to 150). Empty = that of
  the world data (normally 105).
- `pk-mandatory`: PK mandatory for everyone (`true`, as before) or optional,
  turned on and off by each player (`false`).
- `pk-min-level`: minimum level for PK (default 30). With mandatory PK,
  those below it are now out of PK on the whole map (before, only in the
  beginner areas).
- With optional PK, the forced PK from level 90 on no longer exists.

**Bans**

- New commands `ban`, `ban-hwid` and `ban-ip`
  (`<account> [time] [reason]`): they ban the account, the computer of its
  last login or the IP. Without a time, the ban is permanent. Whoever is
  online is disconnected, and whoever tries to enter sees the reason and the
  time left. `unban` lifts the ban and `bans` lists the active ones.
- `accounts.db` gets the `bans` table and the `last_hwid` column in
  `accounts`, created by themselves at the first start.

**Security**

- The port through which the maps (gs) connect to glinkd (29301) now accepts
  connections only from the computer itself. Before, it was open to the
  network, protected only by the firewall.

## 2.1

**Client updater**

- pwserver distributes client updates to the game's patcher
  (`patcher\patcher.exe`), which downloads and installs the files by itself,
  inside or outside the `.pck` packages.
- New command `atualizacao` (`update`): shows the current version;
  `atualizacao publicar` (`update publish`) publishes what is in
  `atualizador\novos\` as a new version.
- The updates are signed with `atualizador\chave-privada.pem` (private key),
  created by pwserver at the first start, and the patcher only accepts those
  signed by the matching key.
- At each start, pwserver assembles `atualizador\client\` with the server's
  address and the public key: just copy the `patcher` folder from there to
  the game folder.
- New section in `server.properties`, "CLIENT UPDATER": `update-server`
  (default `false`), `update-port` (default `29080`), `update-address`
  (default empty = the PC's IP on the local network), `update-pid` (default
  `101`) and `update-base-version` (default `2`).
- The step by step is in the section "Client updater" of `README-en.txt`.

**Others**

- The executables no longer keep the path of the folder where they were
  built.

## 2.0

**Separate and detailed logs**

- The console and `logs\latest.log` show only the essentials: start and stop
  of the services, errors, warnings, the state of the main world and one
  summary line per map. Before, each map dumped thousands of lines when
  starting.
- New folders in `logs\`, with one file per day:
  - `mapas\<map>\`: everything each map writes;
  - `servicos\<service>\`: everything each service writes;
  - `jogadores\` (players): what the players do, with map, name, position
    and item names: entering and leaving, gathering (mine and items),
    picking up and dropping items and coins (and who dropped them), buying
    and selling at an NPC (which NPC) and in the personal shop, crafting (at
    which NPC), leveling up, dying (to which monster or player), warehouses
    and account chest, mail, completed quests (name and rewards), direct
    trade between players, auction and cash shop;
  - `gm\`: in-game GM commands (with the destination of the teleports), GM
    logins, kicks, account blocks and changes of settings;
  - `chat\`: channels, whispers and faction, only with `log-chat=true`.
- New options in `server.properties`: `log-player-actions` (default `true`),
  `log-chat` (default `false`), `log-keep-days` (deletes old logs; default
  `0` = keep all), `log-load-warnings` and `log-performance` (map
  diagnostics, default `false`).
- The character names in the logs are kept in `run\nomes-personagens.txt`.

**server.properties organized in sections**: server, processes and maps,
accounts and backup, events, game rules, character creation, Pan Gu regions,
client, logs and diagnostics. An old `server.properties` is reorganized by
itself at the first start, keeping the values.

**New rules**

- `race-human`, `race-untamed`, `race-winged-elf`, `race-tideborn`,
  `race-earthguard`, `race-nightshade`: they block the creation of
  characters of a race ("This race is blocked on this server"). Those who
  already exist keep playing.
- `combat-swap-weapon` and `combat-swap-armor`: they forbid changing the
  weapon or the set in combat mode, also with the equipment macro.
- `region-nightshade`, `region-tideborn`, `region-earthguard`: they close
  the regions of the races in Pan Gu, walking or by teleport (GMs can
  enter).

**Fixes**

- The `gold` command shows the amount with a thousands separator, without
  scientific notation.

**Documentation:** README with the settings by section and a section of
common problems (for example the auction refusing items with "the auction
house is not open" when the server's `auctionid.txt` does not match the
client's); version history in this file.

**For those who build:** the services pass the marked log records (`@@act`,
`@@gm`, `@@fl`, `@@mail`) on to pwserver; see "Logs" in the README.

## 1.9

- Configurable remote service buttons: `remote-bank`, `remote-mail`,
  `remote-add-socket`, `remote-refine`, `remote-remove-stone`,
  `remote-add-stone`, `remote-repair`, `equip-macro`, `remote-pet-hatch` and
  `remote-pet-restore`. With `false` the window does not open and the server
  refuses the service at a distance; the NPCs keep working.
- The remote repair charges by the player's VIP level (from ×3 without VIP
  to ×2.0 at VIP 6), the same amount the client shows.

## 1.8

- Command `tp <roleid> <map>`: takes an online player to a safe point of
  another map.
- GMs enter battlefields (is44 to is47, is71) even without an active battle.
- A character saved in a map that is off no longer breaks the character
  list: it appears at `fallback-pos`.
- A lost connection takes the character out of the game; only the personal
  shop's "stay online" exit keeps it in the world, until the shop is empty.

## 1.5

- The height of `fallback-pos` is read in the same scale the game shows.
- Tutorial with the shortcut of downloading the ready zip.

## 1.4

- Automatic backup every `backup-interval` (default 6h), keeping the
  `backup-keep` most recent ones, with instructions to restore.
- The `backup` command makes the complete backup right away.
- `max-conn-per-ip` in `server.properties`.
- Fix of a memory error in the access to the database files.

## 1.2

- Editable starting characters: `modelos exportar` (`templates export`) and
  `modelos aplicar` (`templates apply`).
- Login blocked ("server under maintenance") until the main world has
  loaded.
- Connection limit per IP in glinkd.
- Genie: the unlock for trading takes 30 minutes.
- Help requests and reports reach the online GMs (Ctrl+G).

## 1.0

- First version of the server for Windows: `pwserver.exe` (manager), `bin\`
  (services), `templates\` (settings) and `LEIA-ME.txt`.
