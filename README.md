# Leyline

A world server for WoW 3.3.5a written in [Blood](https://blood-lang.org), built to use very little CPU and memory. It aims to stand in for AzerothCore one proven piece at a time: for evals and training, for WrathPlus and mods, and later for servers that link together.

You can log in with a 3.3.5a client or WrathPlus, meet other players, talk, fight, die and come back, loot, trade, take and hand in quests, learn professions, send mail, use the auction house, fly and sail, group up, enter dungeons, found guilds with a charter and share a bank, choose talents, a second set of them too, put in glyphs, fight beside a pet or a totem, and change the rules with Lua while it runs. Much is still missing: see [what it can't do yet](#what-it-cant-do-yet).

## Playing

You need Linux with Docker and git, a processor from 2013 or later, and AzerothCore's extracted game data: a folder with `dbc`, `maps`, `vmaps` and `mmaps` in it, which [AzerothCore's own guide](https://www.azerothcore.org/wiki/server-setup) says how to make from a 3.3.5a client. Then, once:

```sh
./setup /path/to/data
```

It builds the server in a container and prepares the world's tables, from AzerothCore's source at the commit Leyline is checked against (or from a tree of yours: `./setup DATA AZEROTHCORE`). What it finds it writes to `.env`, which git ignores. After that:

```sh
tools/play account mark        # asks for a password
tools/play server              # leave it running; Ctrl-C saves everyone and stops
tools/play                     # in another terminal: opens the game
tools/play agent claude 17990  # an account without a window, for an agent to play through that port
```

A 3.3.5a client logs in with `set realmlist "127.0.0.1:3725"` in its `realmlist.wtf`. To have `tools/play` open WrathPlus by itself, name it in `.env`: `LEYLINE_CLIENT=/path/to/wrathplus` and `LEYLINE_CLIENT_DATA="/path/to/WoW 3.3.5a/Data"`.

Characters, guilds and auctions are kept in `state/world.db`, a SQLite file that any SQLite tool can read; `LEYLINE_SAVE=none` keeps nothing, for runs that start afresh. `LEYLINE_SEED` gives a run the same dice every time, `LEYLINE_SEASONS=0` turns holidays off, and `LEYLINE_SIGNATURES` says how many must sign a guild charter (9 if unset). The server listens on this machine only; `LEYLINE_LISTEN` and `LEYLINE_ADDRESS` change that. On a small server `LEYLINE_FIELD_MIN=1` lets battlegrounds and arenas begin with so few a side; `LEYLINE_FIELD_READY` is the seconds to get ready, and `LEYLINE_ARENAS=4,8` plays only those arenas. With `LEYLINE_COMMANDS=1`, everyone may use the owner's chat commands (`.help`), which is meant for testing.

## How much it takes

The same players did the same things on both servers at the same moment (`tools/versus.ts`), three times 45 seconds each; the figures are the means, in percent of one processor core. AzerothCore stands there twice: as it comes, when it goes round its loop every millisecond and its maps every ten whether anyone plays or not, and slowed to Leyline's pace of 50 ms (`MinWorldUpdateTime` and `MapUpdateInterval` at 50).

| | Leyline | AzerothCore at the same pace | AzerothCore as it comes |
|---|---|---|---|
| nobody there | 0 | 14 | 86 |
| 120 players standing in one place | 2 | 19 | 95 |
| 120 walking about | 9 to 10 | 82 | 124 |
| 120 hunting wolves | 9 | 74 | 118 |
| 120 of level 80 round a raid's training dummy | 9 to 10 | 67 | 116 |
| memory | 0.3 GB | 2.1 GB | 2.1 GB |

So where players do something it takes between a seventh and a tenth of what AzerothCore takes at the same pace. Both fought alike: 12,568 blows against 12,497 in the last load at the same pace. To know before you quote it:

- The players come through WrathBench's module in AzerothCore and through Leyline's own door, not through game clients. The module also writes an audit log of what passes, which is in AzerothCore's figure.
- AzerothCore's database isn't in its figure. Leyline saves into a file by itself, and that is.
- It was one machine (Ryzen 7 5800X) that had other work to do, one kind of raid fight with two classes, and at most 120 players. What a thousand would take, nobody has measured.
- Leyline's memory grows with the ground that was walked on, up to about 3 GB for the whole world.

## Agents

A program can play too, over the protocol of WrathBench's module (HTTP for what it does, a WebSocket for what it sees), so wrath-mcp's SDK and MCP server work on Leyline as they are. `LEYLINE_MODULE_PORT` opens the door and `LEYLINE_MODULE_SECRET`, 32 characters or more, is what they must show. `LEYLINE_MODULE_ACCOUNTS` lists the accounts that may be played, by commas (any, if it isn't set); `LEYLINE_MODULE_RATE` and `LEYLINE_MODULE_BURST` limit what one of them may do in a second, and `LEYLINE_MODULE_LINES` and `LEYLINE_MODULE_LINES_PER_LEASE` how many connections there may be. An agent is a player like any other: it sends the game what a client would, and hears what a client would.

With `LEYLINE_CLOCK=held` the world stands still until `POST /advance` moves it, so a program that thinks for a minute misses nothing, and one that thinks fast plays hundreds of times faster than life. `LEYLINE_EPOCH` sets the date such a world begins at. `tools/door-try.ts` tries all of it.

The holder of the secret may keep a moment of such a world (`POST /moment {name}`) and take it back there (`POST /moment/back {name}`), which takes less than a millisecond: a boss fight again from its start, as often as needed. Whoever then opens a session on an account that was there goes on as its character. Moments are gone when the server stops.

`POST /place {account, character, place}` puts a character who isn't in the world into a prepared state, for the holder of the secret: level, place, spells, talents, quests half done, things worn and carried. `place` is a scenario as WrathBench writes them (`game/placing.blood` lists what it may say), and the answer names what couldn't be given.

`tools/wrathbench/run` plays WrathBench's own live test scripts against a Leyline it starts for that, from a clean copy, and says which pass. `tools/versus.ts` puts the same players on Leyline and on AzerothCore and measures what each server spends on them. `tools/soak HOURS` keeps one server up for days with players who come and go, and ends badly when it stops.

## Scenarios, and making them fast

`trial/scenarios` holds short files that say who is where, with what, and for how long: one player questing, forty in Molten Core. `tools/trial` plays them without a network, much faster than life, and says what each cost and one number for all that came of it. Keep a result (`tools/trial keep`), change something for speed, run it again: the cost should fall and the number stay. The rules are the same ones the server runs, so what is made faster there is faster for everyone.

`raid` is the one to believe about raids: ten classes with their talents, stances, auras, pets and four or five spells each, on a pack of core hounds, which get up again unless all die at once, so the fight never ends. `lucifron` and `moltencore` are forty with a spell or two and no talents; they cost less than a tenth as much. Every scenario says how many casts were refused and names the spells that never went off, so that one that stopped doing its work shows.

## Which quests can be done

`tools/sweep` plays every quest in the world, each by a character who may have it, with the messages a client sends, and writes what came of it to `out/sweep/table.tsv`. It takes four minutes with eight processes; `--levels 1-20`, `--zone NAME`, `--group world` or `--ids 33,783` play a part of it in seconds. `--against TABLE` says what changed since an older table, and `out/sweep.bin out/content DATA tell ID` tells what was tried for one quest. Build it with `tools/dev blood build sweep.main -o out/sweep.bin`.

- `ok` with `-` for marks: somebody offered it, every goal was met by the game's own means, somebody took it back and paid, and the next quest was offered if the same one gives it.
- `ok` with marks: something was given instead. `given:luck` it drops, but not often enough to wait for all of it; `given:rare` it is in a table, but never dropped; `given:craft`, `fish`, `skin`, `dust`, `ore`, `herb`, `pocket` a trade makes or finds it; `given:quest N` it comes from that quest; `given:price` what a vendor asks for; `skill` and `standing` were raised; `again:N` the quest before was handed in once more to set something off.
- `fail`: with how far it came and why. `script NAME` is a C++ script of AzerothCore that isn't here and has to do with it; it may not be the only thing missing.
- `ac`: it can't be done on AzerothCore either: switched off, nobody gives or takes it, its event never comes, or it wants something that no table and no script there mentions.

All rows take some things for granted: the character is put next to whoever it needs, kills with the owner's `.kill`, is healed ten times a second and gets up where it fell, has a level and the quests before this one given, and what it killed or emptied is back at once. So a pass doesn't say that a way there can be walked, that a fight can be won or is worth it, or what a second player near by would see. A failure says that the sweep found no way; it plans from the tables (`sweep/ways.blood`), and there may be one that it doesn't know.

`tools/sweep --honest 20` asks the other question of a few quests, or of all in the levels given with `--honest 0`: can somebody of the quest's level, with what quests before it pay, do it by walking and fighting? From the moment the quest is taken there is no owner's word; they go where the marks on the map say, along the server's own paths, fight with four or five spells of their class, eat, die and run back, three times over with another class and other dice. It gives up after an hour or six deaths and says why. The player in it is a poor one: it opens on whatever is nearest, runs from nothing, takes no boat, lift or flight and doesn't use a quest's item, so its failures point at places to look at and are no verdict; what it does is real.

## Mods

A mod is a folder in `mods.d/`: Lua that hears what happens and acts on it, `.json` files with creatures, items, spells and quests, plugins in Blood that decide rules as they are applied, and code for the players' own clients. Save a file, and the running game has the change a second or two later. **[MODDING.md](MODDING.md)** begins with a first mod and lists all there is; `examples/mods` has four to copy, and `tools/play test` runs their tests without a client.

## The parts

| | |
|---|---|
| `game/` | The rules. A world takes messages and time and gives packets: no files, sockets or clock, so the same input always gives the same world. |
| `content/` | AzerothCore's tables and the client's, in memory. `tools/content` exports them to `out/`. |
| `server/` | The one thread that owns the sockets, the files and the clock. |
| `door/` | The door for agents: requests, events, and the walking that a client does itself. |
| `store/` | What is kept, in a SQLite file: a save writes what changed, all of it or none. `tools/crash` kills it in the middle and checks. |
| `ground/`, `terrain/`, `nav/`, `sight/`, `loader/` | Heights, routes over AzerothCore's navmesh through Detour, line of sight and floors; and the loading of all that. |
| `wire/`, `auth/` | Packets, ciphers and the login server. |
| `script/`, `mods/` | The Lua runtime, and the world as mods see it. |
| `modtest/` | Runs mods' own tests in worlds without a client. |
| `engine/` | Vectors and dice for worlds, and a small world with snapshots, forks and replays that `game/` doesn't use yet. |
| `hands/` | What a client sends, and fighters that play themselves: shared by `trial/`, `sweep/` and `gym/`. |
| `wild/` | Makes mods at random and lets a world live with them, to find what a number can break. |
| `monkey/` | Forty players who send everything a client can, sense and nonsense, and what must hold all the same. `tools/monkey` plays many worlds of it and shortens what went wrong; `tools/rubbish` does the like at a server's sockets. |
| `trial/` | Plays a scenario and measures it. |
| `feats/` | Casts every spell and talent of a class with the real tables and says what came of it, and with each glyph and without it what that changed. |
| `sweep/` | Plays every quest and says which can be done. |
| `gym/`, `python/` | Tasks for training language models (a duel, a boss, the first levels): a program that plays many small worlds over JSON lines, and the Python package for it, with a benchmark of its speed: see [python/README.md](python/README.md). |
| `crowd/` | Fills a world with hunting players and measures what that costs. |
| `oracle/`, `lab/` | AzerothCore's own code compiled to compare against, and our side of the comparison. |

## What it can't do yet

Missing altogether:

- **The dungeon finder** and the hunters' stable.
- **Phasing**: places that change for you alone as a story goes on. About 115 quests wait for it, most of them in Northrend.
- **Battlegrounds**: Alterac Valley, Strand of the Ancients, Isle of Conquest, and Wintergrasp. Warsong Gulch, Arathi Basin, Eye of the Storm and the arenas are here.

There, but only as far as AzerothCore's tables go, without what its scripts add, so bosses there are simpler than they should be:

- **Raids**: all but Molten Core, Onyxia's Lair and Zul'Gurub.
- **Dungeons**: Old Hillsbrad and the Black Morass, and in Northrend all but Utgarde Keep, Utgarde Pinnacle, the Nexus and the Oculus. The rest of the dungeons, up to Magisters' Terrace, have their scripts.

And to know before you rely on it:

- **Quests**: `tools/sweep` finds a way through 90 of 100 in the open world: 99 of 100 up to level 20, 95 from 21 to 40, 78 from 71 on. For one in ten of those it had to be handed something, such as a rare drop. It proves the quest's logic, not that it plays well.
- **Classes**: all ten have their spells and talents to level 80. What gear and auras make of a character, a swing or a spell, what sets off which aura, immunities, threat and falls come out as AzerothCore's own functions have them, on the same dice, and so does how surely a companion strikes and what it resists. All 349 glyphs that things hold go in, and what they change of a spell comes out as AzerothCore has it. AzerothCore's scripts for class spells are ported and tested one by one, not compared, but for those of gear and most of the glyphs that answer to something: known to be missing are creatures and players who take a player under their will, and what Sentry Totem shows its shaman.
- **Talents**: with a second set, the ranks a trainer taught of a talent's spell count for both sets once both have the talent; AzerothCore keeps them apart.
- **Small things**: what fallen players leave in battlegrounds can't be looted, nobody gets drunk, and the scourge invasion and the winner of the fishing contest never come, so what asks for them is never offered.
- **Memory**: ground that was loaded stays loaded, about 3 GB for the whole world.
- **Clients**: all of it was tried with WrathPlus. Blizzard's own 3.3.5a client speaks the same protocol, but nobody has logged in with it yet.
- **Time**: nobody has run it for weeks with many players yet.

Each ported file says at its top what was left out. `spike/` is a trial of WrathBench on a clock that stands still while the model thinks, not an integration.

## Working on it

`tools/dev` runs anything in the pinned toolchain.

```sh
tools/dev blood test     # the unit tests, no game data needed
tools/check              # everything, with the comparisons if .env names the data
```

## Licence

GPL-3.0-or-later (`LICENSE`), because parts are ported from AzerothCore. `third_party/` holds Detour (zlib licence), Lua (MIT) and two packages of Blood's own (MIT). No game data, or anything made from it, belongs in this repository.
