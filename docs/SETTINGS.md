# Settings

Put these in `.env` in the top folder, one `NAME=value` per line. Put values with spaces in quotes. `./setup` creates that file and fills in the first two.

## Files

| Setting | Default | What it does |
|---|---|---|
| `LEYLINE_DATA` | set by `./setup` | AzerothCore's extracted game data |
| `LEYLINE_AC` | set by `./setup` | AzerothCore's source code, used to build the world tables |
| `LEYLINE_NATIVE` | off | `1` builds with your own clang instead of in a Docker container. A Mac always does |
| `LEYLINE_STATE` | `state` | Where accounts and characters are saved |
| `LEYLINE_MODS` | `mods.d` | Where mods are loaded from |
| `LEYLINE_SAVE` | `sqlite` | `none` saves nothing, so every start is a fresh world |

Characters, guilds and auctions are saved in `state/world.db`, a normal SQLite file.

## Network

| Setting | Default | What it does |
|---|---|---|
| `LEYLINE_LISTEN` | `127.0.0.1` | Address to listen on. Use `0.0.0.0` to accept other machines |
| `LEYLINE_ADDRESS` | same as `LEYLINE_LISTEN` | Address that clients are told to connect to. Set this to your public address if you listen on `0.0.0.0` |
| `LEYLINE_LOGIN_PORT` | `3725` | Login port |
| `LEYLINE_WORLD_PORT` | `8086` | World port |
| `LEYLINE_TRUST_CLIENTS` | off | `1` lets mods run that [take players' games at their word](MODDING.md#whom-the-server-believes). Someone with a changed game can cheat there |
| `LEYLINE_MOD_FILES` | on | `0` sends no files of mods to players. Otherwise those with wrathblood [can fetch](MODDING.md#files-for-the-client) what is in the mods' `client` folders |
| `LEYLINE_MOD_FILES_SPEED` | `10` | Megabytes a second that all of them together get |
| `LEYLINE_SENDERS` | `1` | Threads that send to players, up to 64. On a Mac more than one made no difference; on Linux nobody has measured it yet |

## Realm

| Setting | Default | What it does |
|---|---|---|
| `LEYLINE_NAME` | `Leyline` | Realm name |
| `LEYLINE_MOTD` | `Welcome to Leyline.` | Message shown at login |
| `LEYLINE_NOTICES` | none | A text file of notices, one a line, that are read out in everyone's chat in turn. Lines that begin with `#` are left out |
| `LEYLINE_NOTICE_MINUTES` | `10` | Minutes between two notices |
| `LEYLINE_PVP` | off | `1` makes it a PvP realm |
| `LEYLINE_SPEED_CHECK` | on | Players who get on faster than they can are put back where they were, and the log says who. A slow line is no reason: what comes up to four seconds late still counts. `0` believes whatever players' games say |
| `LEYLINE_COMMANDS` | off | `1` lets **everyone** use admin commands, but for those on accounts, bans and the server itself. Type `.help` in chat for the list |
| `LEYLINE_OWNERS` | nobody | Accounts that see mod errors in chat, separated by commas |
| `LEYLINE_SEASONS` | on | `0` turns off holidays and other calendar events |
| `LEYLINE_SIGNATURES` | `9` | Signatures needed to found a guild |
| `LEYLINE_BOTH_SIDES` | off | `1` lets Alliance and Horde group up, trade, whisper, find each other with `/who` and share a guild |
| `LEYLINE_AUTO_ACCEPT` | on | Most quests of the starting areas are accepted as soon as somebody opens them, as in the original game. With `0` they wait for the Accept button, like all others |
| `LEYLINE_START_LEVEL` | `1` | Level of new characters. Death knights never start below 55 |
| `LEYLINE_START_MONEY` | `0` | Copper that new characters start with |
| `LEYLINE_CHARACTERS` | `10` | Characters an account may have, at most 10 |
| `LEYLINE_KNIGHT_FROM` | `0` | Level that one of an account's characters needs before it can make a death knight, and then only one. `0` asks for nothing; AzerothCore asks for `55` |
| `LEYLINE_MAIL_DELAY` | `3600` | Seconds that letters with items or an auction's money take |

### Rates

These multiply AzerothCore's default values. `2` means twice as much, `0.5` half.

| Setting | Default | What it does |
|---|---|---|
| `LEYLINE_RATE_XP_KILL` | `1` | Experience from kills |
| `LEYLINE_RATE_XP_QUEST` | `1` | Experience from quests |
| `LEYLINE_RATE_XP_EXPLORE` | `1` | Experience from finding new places |
| `LEYLINE_RATE_LOOT` | `1` | Chance of each item that creatures and chests can drop |
| `LEYLINE_RATE_MONEY` | `1` | Money that creatures drop |
| `LEYLINE_RATE_REPUTATION` | `1` | Reputation gained |
| `LEYLINE_RATE_HONOR` | `1` | Honor gained |
| `LEYLINE_RATE_SKILL` | `1` | Points a skill rises at a time |
| `LEYLINE_MAX_LEVEL` | `80` | Highest level players can reach |

### Sight

How far players see each other and creatures, in yards, from 50 to 533. The defaults are AzerothCore's. A server with a number that is out of range says so and doesn't start.

| Setting | Default | What it does |
|---|---|---|
| `LEYLINE_SIGHT` | `100` | In the open world. Wintergrasp always has 175 or more, and the death knights' first lands 125 or more |
| `LEYLINE_SIGHT_DUNGEON` | `170` | In dungeons and raids. Some always have more, as in AzerothCore, such as 200 in Ulduar and Icecrown Citadel and 300 in the Temple of Ahn'Qiraj |
| `LEYLINE_SIGHT_FIELD` | `250` | On battlegrounds and in arenas. Until an arena's gates open it is 30 |

With 1,000 players spread over one zone, `LEYLINE_SIGHT=533` takes three and a half times as much CPU as `100` and sends over twenty times as much; `250` takes half as much CPU again and sends nearly six times as much.

Creatures attack from as near as ever. Doors, flags, buildings and large things are seen from further off than this, up to 533 yards and more.

### Game masters

Each account has a level. It decides which commands it may use, and nobody can touch an account above their own.

| Level | Who | What it adds |
|---|---|---|
| 0 | Everyone (default) | `.help`, `.server info`, `.account`, `.dismount`, `.save` |
| 1 | Moderators | `.gm`, `.appear`, `.go`, `.tele`, and `.lookup`, `.list`, `.gps`, `.npc info` and others that only look |
| 2 | Game masters | `.ticket`, `.mute`, `.kick`, `.announce`, `.summon`, `.modify`, `.additem`, `.learn`, `.quest`, `.send`, `.event`, `.instance unbind` and others for players |
| 3 | Operators | `.ban`, `.account set`, `.server restart`, `.npc add` and `.gobject add` for good, `.reset`, `.reload` and the test commands |

Give someone a level with `tools/play rights NAME 3`, which counts from their next login, or up to one below your own with `.account set gmlevel NAME 2` in the game. The names and words are AzerothCore's, and each word can be shortened: `.mod mon 5g`. Commands of accounts above level 0 are written to the server's log.

### Remote console

Commands can also come over telnet or SOAP, as in AzerothCore. Both are off until they have a port. AzerothCore's own ports are 3443 and 7878.

| Setting | Default | What it does |
|---|---|---|
| `LEYLINE_TELNET_PORT` | off | Port for telnet |
| `LEYLINE_TELNET_LISTEN` | `127.0.0.1` | Address that telnet listens on |
| `LEYLINE_SOAP_PORT` | off | Port for SOAP |
| `LEYLINE_SOAP_LISTEN` | `127.0.0.1` | Address that SOAP listens on |
| `LEYLINE_CONSOLE_LEVEL` | `3` | Level an account needs to log in there, from 1 to 3. Only its own level counts: `LEYLINE_COMMANDS=1` lets nobody in |

**Neither is encrypted.** Passwords and commands can be read by anyone on the way. Leave them on `127.0.0.1` and run the website on the same machine, or reach them through SSH or a VPN. Don't open these ports to the internet.

After five wrong passwords in a row, an address can't log in for five minutes, not even with the right one. At most 32 connections may be open that haven't logged in. Telnet closes after a minute without a login, and a SOAP request has 10 seconds to arrive.

An account with level 3 may do anything there, also give others level 3, which can't be done in the game. Lower ones may do what they may in the game. Every command is written to the server's log, without passwords.

Nobody is chosen at a console, so commands about a player need a name: `character level Anna 20`. Those that need you to be in the world, such as `.gm` or `.npc add`, aren't there. `commands` lists the rest, and the dot before a command can be left out.

With telnet, log in with an account's name and password, and leave with `quit`:

```
$ telnet 127.0.0.1 3443
Authentication Required
Username: admin
Password: secret
Welcome to Leyline.
AC>server info
```

With SOAP, a command that failed comes back as a fault with the reason. In PHP:

```php
$console = new SoapClient(null, [
    'location' => 'http://127.0.0.1:7878/', 'uri' => 'urn:AC', 'style' => SOAP_RPC,
    'login' => 'admin', 'password' => 'secret',
]);
try {
    echo $console->executeCommand(new SoapParam('account create anna apple', 'command'));
} catch (SoapFault $e) {
    echo 'That failed: ', $e->getMessage();
}
```

What commands say isn't worded as in AzerothCore. A program that looks for AzerothCore's own sentences in the answers has to be changed; one that only looks for a fault doesn't.

## Battlegrounds, arenas and dungeons

| Setting | Default | What it does |
|---|---|---|
| `LEYLINE_FIELD_MIN` | the game's own | Players needed on each side to start. Use `1` on a small server |
| `LEYLINE_FIELD_READY` | the game's own | Seconds before the gates open |
| `LEYLINE_FINDER_MIN` | `5` | Players the dungeon finder needs for a group. Use `2` on a small server |
| `LEYLINE_FINDER_AGAIN` | `0` | Minutes for which the dungeon finder passes over a dungeon that one of the group has just done |
| `LEYLINE_WINTERGRASP` | on | `0` turns off the battle for Wintergrasp |
| `LEYLINE_ARENA_DAYS` | `7` | Days between handing out arena points to teams that played ten games. `0` leaves it to `.flusharenapoints` |
| `LEYLINE_OUTDOOR_PVP` | on | `0` turns off fighting over towers and the like in the open world |
| `LEYLINE_ARENAS` | all | Only use these arena maps, by number, such as `4,8` |

## Agent API

The API is off until both the port and the secret are set. See [AGENT-API.md](AGENT-API.md).

| Setting | Default | What it does |
|---|---|---|
| `LEYLINE_MODULE_PORT` | off | Port for the API |
| `LEYLINE_MODULE_SECRET` | none | Secret that programs must send, at least 32 characters |
| `LEYLINE_MODULE_ACCOUNTS` | all | Accounts that may be played, separated by commas |
| `LEYLINE_MODULE_RATE` | no limit | Actions per second for one agent |
| `LEYLINE_MODULE_BURST` | `40` | How many actions an agent may send at once before the rate limit applies |
| `LEYLINE_MODULE_LINES` | `4096` | Most connections in total |
| `LEYLINE_MODULE_LINES_PER_LEASE` | no limit | Most connections for one agent |

## Repeatable runs

| Setting | Default | What it does |
|---|---|---|
| `LEYLINE_SEED` | random | Use the same random numbers every run |
| `LEYLINE_CLOCK` | normal time | `held` stops time until a program moves it on |
| `LEYLINE_EPOCH` | now | Date the world starts at, in seconds since 1970 |
