PERFECT WORLD SERVER FOR WINDOWS
================================

Português: LEIA-ME.txt    中文: README-zh.txt

How to use
----------
1. Double-click pwserver.exe.
   The first time, it creates:
     server.properties   settings (ports, zone, maps, events...)
     accounts.db         database of the players' accounts (SQLite)
     run\                working folders and databases of each service
     logs\               logs (see "Logs" below)

2. Create an account in the console:
     account create myaccount mypassword
     op myaccount           (optional: makes the account a GM)

3. Point the client to the IP of this machine, port 29000 (link-port).
   To play over the internet, open that port in the firewall and router.

To shut down, type  exit  or close the window / Ctrl+C.
pwserver saves the databases before closing.

The language of the console, notices, logs and server.properties is the
language option (pt-br, en or zh). Some file and folder names stay in
Portuguese in every language; this guide explains each one.


World data (required to enter the game)
---------------------------------------
The map server (gs) needs the world data, which is not part of the source
code: the "gamed" folder of a server of the SAME version as the client
(config\elements.data, config\tasks.data, config\npcgen.data, world\, maps
a01, a02..., gs.conf etc.).

Put that folder next to pwserver.exe with the name  gamed
(or set gamed-dir in server.properties). The gamed folder of a Linux server
works unchanged: pwserver fixes the paths (/PWServer/gamed/config) in
gs.conf and gsalias.conf by itself and keeps the originals as
gs.conf.linux / gsalias.conf.linux. Without it, all the other services start
normally (login, database, factions), but the gs does not start and it is
not possible to enter a map.

The server data must be the same as the client's:
  - config\elements.data and config\tasks.data equal to those in the
    client's element\data\ (otherwise items, quests and EXP come out wrong
    and the client may close);
  - the portals and areas of each map (config\<map>\region.sev and
    precinct.sev) of the same version as the client's (element\maps\<map>\
    region.clt and precinct.clt). See "The zone's map data is not in sync"
    in Common problems.

In gamed\ptemplate.conf, leave  debug_command_mode = inactive : with
active, GM accounts can use the map's test commands (create money, level
up, get items).

The map names shown by the maps command come from gamed\maps.txt (one line
per map:  is05=Map name). If it does not exist, pwserver creates one with
the maps of gs.conf, already with the names of the maps it knows; after that
the file is yours and is not changed again.


Console commands
----------------
  help                             list of commands
  status                           state of each service
  list                             online players (with the roleid of each character)

Accounts
  accounts                         list of accounts (with the last login)
  account create <account> <password>
                                   creates an account
  account passwd <account> <password>
                                   changes the password
  account delete <account>         deletes the account and its characters
                                   (disconnects it if online)
  op <account> / deop <account>    gives / removes GM (takes effect at the next login)
  kick <account>                   disconnects the player
  backup                           backup of the accounts, characters and names in
                                   backups\manual_<date> (can run with the
                                   server on; see "Backup" below)

Bans (see "Bans" below)
  ban <account> [time] [reason]    bans the account (e.g. ban john 7d Cheating).
                                   Without a time, the ban is permanent
  ban-hwid <account> [time] [reason]
                                   bans the computer of the account's last login:
                                   no account can log in from it
  ban-ip <account|IP> [time] [reason]
                                   bans the IP of the account's last login, or an IP
  unban <account|number>           lifts the ban; with the account, lifts all those
                                   made from it
  bans                             active bans, with number, deadline and reason

Players
  give <roleid> <item> [qty]       sends items by mail (e.g. give 1024 19)
  give all <item> [qty]            sends the item to every player who is in the
                                   game at that moment (e.g. give all 19 5)
  gold <account> <amount>          sends shop gold to the account (e.g. gold myaccount 1000)
  unstuck <roleid>                 takes the (online) player to the nearest town
  tp <roleid> <map>                takes the (online) player to a safe point of the map
                                   (e.g. tp 1024 is61). The player can also be the
                                   character name or the account, and the map its
                                   number (e.g. tp 1024 122). The map must be running.
                                   A GM enters battlefields (is44-47, is71)
                                   even without an active battle

Clans (the character and the clan can be the name or the number; they work with
everyone offline)
  clan list                        the server's clans: number, level, members and leader
  clan info <clan>                 leader, level, notice and members with rank and contribution
  clan of <character>              the character's clan and rank
  clan add <character> <clan>      puts the character in the clan as a member. They
                                   cannot be in another clan, and the clan has a
                                   member limit by level (50, 100, 200)
  clan kick <character>            removes the character from the clan right away
                                   (without the delay the game gives to those with a
                                   lot of contribution)
  clan rank <character> <rank>     changes the rank: vice, major, captain or member
                                   (at most 2 vices, 4 majors and 12 captains)
  clan leader <character>          hands the leadership to the member; the old leader
                                   becomes a member
  In Portuguese: clan de, adicionar, expulsar, cargo and lider.

Events
  exp [<mult> [duration] | off]    EXP event: 1 to 10, in steps of 0.5
                                   (e.g. exp 2 3h, exp 1.5 1d, exp off)
  drop [on [duration] | off]       double item drop (e.g. drop on 3h, drop off)
  Duration: 30m, 3h, 1d... Without a duration, the event holds until turned off.
  The event goes on if the server is restarted.
  events                           scheduled events, with number and next date
  events add <days> <start>-<end> [exp <mult>] [drop]
                                   schedules a weekly event
                                   (e.g. events add sat 20:00-23:00 exp 2 drop)
  events remove <number>           removes an event from the schedule

Starting characters
  templates export                 generates modelos\<Class>.txt, one simple file per
                                   class: level, attributes, coins, birthplace,
                                   items (ID and quantity) and skills. ALL.txt holds
                                   for every class
  templates apply                  checks and applies the edited .txt files; if there
                                   is a mistake, it shows the file and the line and
                                   changes nothing. Holds for characters created
                                   after restart gamedbd
  templates export xml / apply xml
                                   the complete data, in modelos\xml (advanced)
  Both can run with the server on (they work on a copy of the database).
  Birthplace: the whole number of the client's minimap is cut, not rounded
  (512 can be 512.0 or 512.9). To hit the spot, use one decimal place, e.g.
  birthplace = 512.5 648.3

Services and maps
  maps [filter]                    maps of gs.conf and which ones are running
  start <map> / stop <map>         starts / stops a map (e.g. start is05)
  restart <service|map>            restarts a service or map (e.g. restart glinkd)
  start / stop                     starts / stops all the services
  exit                             shuts everything down and closes

Notices and restart (see "Notices and restart" below)
  announce <text>                  notice to every online player
                                   (e.g. announce EXP event at 20:00!)
  notices [<time> | off | now]     sends the texts of avisos.txt from time to time
                                   (e.g. notices 30m). Alone, shows the current
                                   state; now = sends the next one right away
  reboot [time] [reason]           restarts the whole server, warning the
                                   players first (e.g. reboot 10m Maintenance).
                                   Without a time, restarts right away
  exit <time> [reason]             shuts down and closes, warning the players first
                                   (e.g. exit 5m)
  cancel                           cancels the scheduled restart or shutdown

Client updater (see "Client updater" below)
  update                           current version and files waiting in
                                   atualizador\novos
  update publish                   publishes what is in atualizador\novos
                                   as a new version

The Portuguese names of the commands also work in every language: anunciar
(announce), eventos (events), avisos (notices), reiniciar (reboot), cancelar
(cancel), modelos exportar / aplicar (templates export / apply) and
atualizacao publicar (update publish).


Settings (server.properties)
----------------------------
pwserver only reads the file when it opens. To change an option:
  1. shut down with  exit ;
  2. edit server.properties and save it;
  3. open pwserver again.

Do not edit it with pwserver open: the exp, drop, events and notices commands
write the file again, and your change is lost. The restart and reboot
commands do not read the file either. What you change with exp, drop, events
and notices takes effect at once.

The file has the same sections as below, with an index at the top, and shows
the description and the default value of each option. true = on, false = off.
When pwserver is updated, the new options appear by themselves and your
values are kept, but comments of your own in the file may be erased.

1. SERVER AND NETWORK
  language          language of pwserver: pt-br (Portuguese), en (English) or
                    zh (Chinese). Holds for the console, the notices to the
                    players, the logs and the comments of server.properties.
                    When it creates the file, pwserver uses the language of
                    Windows. The language of the game is the client's
  server-name       name shown in the console (default Perfect World)
  link-port         TCP port of the players (default 29000)
  max-players       limit of connected players (default 3000)
  max-conn-per-ip   simultaneous connections per IP (default 10; 0 = no limit)
  link-bind-address network card that receives the players (default 0.0.0.0 =
                    all)
  auth-port         internal login port (default 29200). Do not open it on
                    the router
  zone-id / aid     identification of the server: preferably leave 1

2. MAPS
  gs-instances      maps started along with the server (default gs01,is61;
                    e.g. gs01,is61,is05). The maps command shows the names
  fallback-pos      where a player whose map is off enters: "X Y" as in the
                    game's map, in the main world (gs01), and an optional
                    height (default 510 650). Empty = off
  start-gs          auto = starts the maps if there is world data (default);
                    true / false
  gamed-dir         folder with the world data (default gamed)

3. AUTOMATIC RESTART
  auto-restart      brings back by itself a service or map that crashes
                    (default true)
  restart-schedule  daily restart of the whole server, warning the players:
                    HH:MM, or several separated by commas (e.g.
                    05:00,17:00). Empty = off (default)
  restart-warning   how long before the daily restart the warnings begin
                    (default 10m)

4. ACCOUNTS AND BACKUP
  accounts-db       file of the account database (default accounts.db)
  gm-on-create      new accounts are already GM (default false)
  backup-interval   automatic backup: 30m, 6h, 1d... (default 6h, minimum 5m;
                    0 = off)
  backup-keep       how many automatic backups to keep (default 10; 0 = all)

5. EXP AND DROP EVENTS (see "Scheduled events" below)
  exp-rate / exp-rate-until / drop-rate / drop-rate-until
                    event in progress and its end. Use the exp and drop
                    commands
  event-schedule    weekly events, separated by semicolons. Use the events
                    command. Empty = none (default)
  event-announce    tell the players when a scheduled event starts and ends
                    (default true)

6. AUTOMATIC NOTICES (see "Automatic notices" below)
  notice-interval   how often to send the next text of avisos.txt (e.g. 30m;
                    minimum 1m). 0 = off (default). Use the notices command

7. LEVEL, REFINE AND SKILLS
  max-level         maximum level of the characters, from 1 to 150. Empty =
                    that of gamed\ptemplate.conf (logic_level_limit, normally
                    105). On reaching it, the character stops gaining EXP
  refine-max        maximum equipment refine level, from 1 to 12 (default
                    12). At that level the server refuses the refine and
                    spends no material. Items already above the limit stay
                    as they are
  skill-learn-anywhere
                    buying skills in the skill window (R) from anywhere on
                    the map (default true). false = as in version 1.2.6: only
                    by talking to the class master

8. PK AND COMBAT
  pk-mandatory      mandatory PK (default true): everyone from pk-min-level
                    on always has PK on. false = each player turns their own
                    PK on and off (once on, it can only be turned off 1 hour
                    later)
  pk-min-level      minimum level for PK, from 1 to 150 (default 30). Below
                    it, the player neither attacks nor is attacked by other
                    players. With mandatory PK, PK turns on by itself at that
                    level, and the beginner areas protect those up to level
                    29
  combat-swap-weapon / combat-swap-armor / combat-swap-accessories
                    changing in combat mode the weapon / the armor (helmet,
                    cape, chest, leggings, boots and bracers) / the
                    accessories (necklace, belt and rings), also with the
                    equipment macro (default true). false = the server
                    refuses ("invalid operation in combat"). Arrows, charms,
                    tome, cards, flight and fashion remain free

9. CHARACTER SYSTEMS
  astrolabe / meridian / cards
                    astrolabe, meridians and cards (default true). false =
                    the window does not open, they cannot be equipped or
                    upgraded, and the bonus of those who have them is
                    suspended. Nothing is deleted: everything comes back when
                    turned on again
  calendar-signin   calendar sign-in (default true): gives EXP and spirit for
                    each day marked, and the awards. With false, the server
                    refuses the sign-in, the late sign-in and the awards, with
                    any client. The button stays in the client but does nothing
  auto-pot          automatic use of potions by the client (default true)
  auto-pot-items    items that activate the auto pot: having one of them in
                    the inventory is enough. IDs separated by commas, up to
                    16 (default 36764,36765,36766,36767). Empty = free for
                    everyone
  Astrolabe, meridians and cards are blocked by the server, with any client.
  The auto pot, however, is done by the client: auto-pot and auto-pot-items
  only hold in this project's client, and a client from elsewhere may ignore
  them.

10. REMOTE SERVICES
  remote-bank (warehouse), remote-mail, remote-repair, remote-refine,
  remote-add-socket, remote-add-stone and remote-remove-stone (embed and
  remove stones), remote-pet-hatch and remote-pet-restore (hatch a pet and
  return it to the egg)
                    buttons of the inventory and of the pet window that open
                    services from anywhere (default true). false = the window
                    does not open (the client shows "This service is not
                    available here") and the server refuses the service at a
                    distance; the NPCs keep working

11. CHARACTER CREATION
  race-human, race-untamed, race-winged-elf, race-tideborn,
  race-earthguard, race-nightshade
                    races that can be created (default true). false = the
                    server refuses to create the two classes of the race (the
                    client shows "Failed to create character"); those who
                    already exist keep playing

12. PAN GU REGIONS
  region-tideborn (south), region-earthguard (City of Tellus, southwest),
  region-nightshade (east)
                    open regions (default true). false = nobody enters
                    walking, with a skill or by teleport (they are pulled
                    back or refused); GMs can. Whoever leaves the game inside
                    comes back at fallback-pos

13. CLIENT UPDATER (see "Client updater" below)
  update-server     turns on the update server (default false)
  update-address    address the players use to reach this PC (goes into the
                    updateserver.txt of atualizador\client). Empty = the IP
                    of this PC on the local network (default)
  update-port       TCP port that the patcher accesses (default 29080)
  update-base-version
                    version of the distributed client: the first number of
                    its config\element\version.sw ("2 0" = 2; default 2)
  update-pid        the pid= of the client's patcher\server\pid.ini (default
                    101); the patcher only updates if it is the same

14. LOGS (see "Logs" below)
  log-player-actions
                    records in logs\jogadores what the players do (default
                    true)
  log-chat          records the conversations in logs\chat (default false).
                    They are private messages of the players: turn it on only
                    if you need it. Note: logservice keeps the chat apart in
                    run\logservice\logs\world2.chat (encoded)
  log-keep-days     deletes log files older than N days (never latest.log).
                    0 = keep all (default)

15. DIAGNOSTICS (leave off in everyday use)
  debug             shows in the console the debug messages of the login and
                    the common messages of the services (default false)
  log-load-warnings each map lists in the log, when it starts, the data with
                    errors: NPC, mine, monster or recipe that does not
                    exist... Turn it on to check and off afterwards (default
                    false)
  log-performance   each map writes a performance report every 40 s (CPU of
                    the threads, task queue, timers, memory), of about 250
                    lines. Turn it on only to investigate and off afterwards
                    (default false)


Logs
----
  logs\latest.log              main log (the same as the console): start and
                               stop of the services, errors and warnings,
                               state of the main world and a summary of each
                               map. The previous log is kept with its date
  logs\mapas\<map>\<day>.log   (mapas = maps) everything the map writes
                               (gs01, is155...): loading messages, data
                               warnings (log-load-warnings), performance
                               (log-performance)
  logs\jogadores\<day>.log     (jogadores = players) what the players do, with
                               map, name, position and item names, for example:
                               [gs01 (Pan Gu)] John (1024) gathered
                               <mine> [id] at 495, 663 and received
                               3x <item> [id]
                               Records: entering/leaving the game, gathering,
                               picking up/dropping items and coins (and who
                               dropped them), buying/selling at an NPC (which
                               NPC) and in the personal shop, crafting (at
                               which NPC), leveling up, dying (to which
                               monster or player), storing/taking items and
                               coins in the warehouses and the account chest,
                               mail (sending, taking attachments, system
                               mail), completed quests (name and rewards),
                               direct trade between players, auction and
                               purchases in the cash shop (log-player-actions)
  logs\gm\<day>.log            GM actions: in-game commands (teleports,
                               creating monsters, deleting items,
                               invisibility, events...), GM logins, kicks and
                               account blocks, changes of settings (always
                               recorded)
  logs\chat\<day>.log          conversations: channels, whispers and faction.
                               Only with log-chat=true (off by default)
  logs\servicos\<service>\<day>.log
                               (servicos = services) everything each service
                               writes (gdeliveryd, glinkd, gamedbd,
                               logservice...)
One new file per day in each folder. With debug=true the console also shows
the common messages of the services. log-keep-days deletes the old ones.

The names of items, monsters and maps in the logs come from the world data,
in the language of that data.

The character names in the logs come from run\nomes-personagens.txt, which
pwserver fills by itself when each character enters the game. Those who have
not entered yet appear as "character <roleid>".


Ping and send interval
----------------------
glinkd gathers the packets of each player and sends them at intervals. The
interval changes with the number of players in the game, by the
sender_interval_steps line of templates\glinkd\gamesys.conf:

  sender_interval_steps = 0:10000, 51:20000, 200:35000, 500:50000, 800:80000

Each pair is  players:microseconds  (10000 = 10 ms). Smaller intervals give
a lower ping; larger ones save network and CPU with many players. At each
change of range the console shows the number of players and the new interval.


Connection limit per IP
-----------------------
Each IP can keep at most 10 connections open with glinkd; the others are
closed right away and appear in the log. This prevents a single machine from
taking all the login slots. Connections from the machine itself (127.0.0.1)
do not count. To change it, use max-conn-per-ip in server.properties (0 = no
limit).


Scheduled events
----------------
The schedule turns EXP and drop on and off by itself, every week:

  events add sat 20:00-23:00 exp 2 drop      Saturday, EXP 2x and double drop
  events add mon-fri 12:00-13:00 exp 1.5     Monday to Friday, EXP 1.5x
  events add fri,sat 22:00-02:00 drop        goes past midnight
  events add all 19:00-20:00 exp 2           every day

Days: sun mon tue wed thu fri sat. The clock is that of the server's PC. Changes
apply at once, with no restart. The players are told at the start and at the end
(event-announce=false turns this off).

  - An event turned on with the exp or drop command replaces the scheduled one.
  - exp off (or drop off) during a scheduled event ends that one; the schedule
    applies again after its time. If pwserver is closed and opened within that
    time, the event comes back.
  - With two events at the same time, the larger multiplier holds (they do not
    add up).


Automatic notices
-----------------
Write the texts in avisos.txt (created next to pwserver.exe), one per line, and
turn them on with: notices 30m. Every 30 minutes one text is sent, in the order
of the file, and then it goes back to the first. Changes to the file apply at
once.

  - Lines that start with # are ignored. Maximum of 300 characters per text
    (accented letters count as two).
  - {event} becomes the scheduled event in progress or the next one, e.g.
    "EXP 2x + double drop - Saturday 20:00-23:00". With no event scheduled,
    the line is skipped.
  - With no players in the game, nothing is sent.


Notices and restart
-------------------
The announce command shows a text to every online player: a banner that
passes at the top of the screen and an orange line in the chat.

The reboot and exit commands with a time schedule a restart or shutdown and
warn the players in the same way: when scheduled and when 1 h, 30 min,
15 min, 10 min, 5 min, 3 min, 2 min, 1 min, 30 s and 10 s are left (only
those that fit in the time), with the reason, if any. In the last minute, new
logins are refused with "server under maintenance". When the time comes,
reboot stops and starts all the services again, with pwserver open (the
players are disconnected and enter again when the world has loaded); exit
shuts everything down and closes, like exit without a time. The cancel
command undoes whatever is scheduled and tells the players.

With restart-schedule (e.g. 05:00), pwserver does this by itself every day,
starting the warnings restart-warning before (default 10 min). If a restart
or shutdown is already scheduled at that time, the daily one is skipped. If
the PC is off or suspended at that moment, it waits for the next day.


Bans
----
A ban prevents the login. If the player is online, they are disconnected
right away. On trying to enter, they see that the login was prevented, the
reason and the time left.

  ban       blocks the account.
  ban-hwid  blocks the computer: the game sends an identification of the
            computer (processor, motherboard and disk) at each login, and
            pwserver keeps that of the last login of each account. No account
            can log in from that computer, not even new ones.
  ban-ip    blocks the internet address. Careful: many providers change the
            customer's IP from time to time and sometimes share one IP among
            several homes.

Time: 30m, 12h, 7d... Without a time, the ban is permanent. The reason is
optional and is shown to the player. To ban for good, use ban and ban-hwid
on the same account.

ban-hwid is the strongest protection, but it is not infallible: the
identification is calculated by the client, and whoever modifies the client
can change it. Old clients, or clients that cannot read the hardware, send no
identification; in that case ban-hwid says so and does not ban.

The bans are kept in accounts.db (bans table) and still hold if the server is
restarted. Expired ones are ignored by themselves. A website or panel can
read and create bans in the same table (see ACCOUNTS-DB.en.md in the source
code).


Backup
------
pwserver makes an automatic backup every backup-interval (default 6h) while
the server is on, in backups\auto_<date>, and keeps the backup-keep most
recent ones (default 10). The backup command makes one right away, in
backups\manual_<date>; those are never deleted automatically.

Each backup contains:
  accounts.db           accounts
  gamedbd\              characters, items, factions... and clsconfig (templates)
  uniquenamed\          names of characters and factions
  RESTORE.txt           the step by step, with the exact folders of this server

It can run with the server on: the character database is copied at the
moment of the periodic save (every 10 seconds), without pausing the game.


Client updater
--------------
pwserver can distribute new client files: the game's patcher
(patcher\patcher.exe) downloads and installs the published updates by
itself, and then opens the game.

Prepare (once):
  1. With pwserver closed, in server.properties: update-server=true and update-base-version with
     the version of the distributed client (the first number of
     config\element\version.sw). Open pwserver again.
  2. At the first start, pwserver creates the key that signs the updates,
     atualizador\chave-privada.pem (private key). Keep a copy of it in a safe
     place and NEVER distribute it: whoever has it can send updates to your
     players. If it is lost, the clients need to receive the folder of step
     3 again.
  3. At each start, pwserver assembles atualizador\client\ with what the
     client needs: patcher\server\updateserver.txt (the address of this
     server) and patcher\server\chave-publica.pem (the public key, which
     confirms that the updates come from this server). Copy the patcher
     folder from there over the game's patcher folder and distribute the
     client like that.
  4. The address is the IP of this PC on the local network. For players over
     the internet, put the public IP (or a domain) in update-address
     (with pwserver closed) and open it before copying the folder.
  5. For players on other computers, open port 29080 TCP in Windows Firewall
     (and on the router, to play over the internet).
  The game's patcher must be the new patcher, which is part of the client (it
  does not come with this server): the original does not read the key from
  the file and damages surfaces.pck at the end of each update.

Publish an update:
  1. Put the files in atualizador\novos\ with the same folders they have in
     element\. A file from inside a package goes in a folder with the name of
     the package: novos\surfaces\iconset\x.dds goes into surfaces.pck.
  2. In the console: update publish
     Each publication is a new version (previous version + 1). Files equal to
     those already published are ignored.
  3. The players receive it when they open the patcher.

Folders in atualizador\:
  chave-privada.pem     private key: signs the updates (created at the first
                        start; never distribute it)
  chave-publica.pem     its public part, which goes to the client
  client\               what to copy to the game folder (recreated at each
                        start)
  novos\                (new) what will be published by the next
                        "update publish"
  publicados\<version>\ (published) copy of the files of each published
                        version
  versoes.txt           history: version, file and md5
  site\                 what the patcher downloads. The lists are recreated
                        at each start of pwserver, but the update files
                        (site\element\element\) are only generated when
                        publishing: do not delete this folder

Limitations:
  - The version only goes up. To go back to an old file, publish its previous
    version again (the copies are in publicados\).
  - There is no way to delete a file from the players through the updater.
  - Starting over: with the server off, delete site\, publicados\ and
    versoes.txt (not the key) and set config\element\version.sw of each
    client back to the base version. A client with a version higher than the
    server's shows "Update server busy" in the patcher.


Startup order
-------------
logservice -> uniquenamed -> gamedbd -> auth (built-in) -> gdeliveryd
-> gfactiond -> glinkd -> gs

Each service only starts after the previous one is ready. After the gs,
pwserver waits for the main world to load before showing "server started";
until then, whoever tries to enter gets "server under maintenance". If a
service crashes, pwserver restarts it by itself (auto-restart=true), up to 3
times in 5 minutes.

If a map crashes with players inside, they can enter again: those who were in
the world enter at fallback-pos; those who were in an instance (dungeon) go
back to its entrance in the world.


Files
-----
  pwserver.exe          the manager (this is the one you open)
  bin\                  the server's services
  server.properties     settings - edit it with pwserver closed
  accounts.db           accounts (SQLite) - back it up! (backup command)
  avisos.txt            texts of the automatic notices (notices command)
  templates\            settings of each service. To change a service
                        setting, edit it HERE
  run\<service>\        working copy; gamesys.conf is recreated from
                        templates\ + server.properties every time pwserver
                        starts (the restart command of a service does not
                        recreate it: restart pwserver)
  run\gamedbd\          character database: back it up!
  gamed\                world data, gs.conf, maps.txt
  logs\                 latest.log, mapas\, servicos\, jogadores\, gm\,
                        chat\ (see "Logs")
  backups\              backups (automatic and from the backup command) and
                        copies from the templates command
  modelos\              (templates) starting characters, from the templates
                        command
  atualizador\          (updater) client updates (see "Client updater")


Common problems
---------------
Complete list of errors, with cause and solution:
https://github.com/dolan2shiesty/Perfect-World-Windows-Server/blob/main/docs/TROUBLESHOOTING.en.md

The messages in quotes are from the game client, translated from Portuguese.

Auction: "the auction house is not open"
  The server only accepts an item in the auction if the category the client
  sends matches templates\gdeliveryd\auctionid.txt (item, category and name
  per line). The client uses its surfaces\ingame\auctionid.txt (inside
  surfaces.pck, in UTF-16). If your client is of another version, generate
  the server's file from the client's (same numbers, text in GBK or ASCII),
  copy it to templates\gdeliveryd\ and run\gdeliveryd\ and restart the
  server.

I cannot enter the game right after starting the server
  The login stays blocked ("server under maintenance") until the main world
  has loaded; the console shows "server started" at that moment.

A player cannot enter: "Prevented from logging in"
  Their account, computer or IP is banned. See it with the bans command and
  lift it with unban <account> or unban <number>.

A player cannot enter: "The server is under maintenance"
  The main world is still loading, or less than 1 minute is left for a
  scheduled restart or shutdown (cancel it with cancel).

Patcher: "Update server failed"
  The patcher did not reach the update server or did not recognize the key.
  Check update-server=true, whether the patcher folder of atualizador\client
  was copied to the game after the last change of key or address, and port
  29080 TCP in the firewall. The console shows, at the start, the port, the
  version and the address.

Patcher: "Update server busy"
  The client's version is higher than the server's (for example, after
  starting the updater over). Set the client's config\element\version.sw back
  to the server's version.

Game: "The zone's map data is not in sync with the server"
  On entering a map, the client compares its portals and areas
  (element\maps\<map>\ region.clt and precinct.clt) with the server's
  (gamed\config\<map>\ region.sev and precinct.sev). The message appears when
  they are of different versions; the game goes on, but portals and areas may
  not match (portals that do not work or lead elsewhere, different safe and
  town areas).
  Use the files of the same package in the client and the server.

The map does not start
  See the map's summary in logs\latest.log and the complete messages in
  logs\mapas\<map>\. To list the data with errors, close pwserver, turn
  on log-load-warnings in server.properties and open it again.


Updating the server
-------------------
With the server off, copy from the new dist folder:
  pwserver.exe          -> server folder
  bin\*.exe             -> bin\
  templates\            -> templates\ (if the new version changes them; save
                           your own changes first)
Do not replace accounts.db, run\, gamed\ or server.properties.


License
-------
pwserver and the other parts created by this project are free software,
under the GNU General Public License v3 (LICENSE file, in this folder). The
original code of the Perfect World server belongs to its respective owners
and is not covered by that license. Details in the README of the source code.
