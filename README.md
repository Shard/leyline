# Leyline

A world server for WoW 3.3.5a written in [Blood](https://blood-lang.org), built to use very little CPU and memory. It aims to stand in for AzerothCore one proven piece at a time: for evals and training, for WrathPlus and mods, and later for servers that link together.

**This is an alpha.** Much is missing, and nobody has run a public server on it: see [what it can't do yet](#what-it-cant-do-yet).

You can log in with a 3.3.5a client or WrathPlus, meet other players, talk, fight, die and come back, loot, trade, take and hand in quests, learn professions, send mail, use the auction house, fly and sail, group up, enter dungeons, found guilds with a charter and share a bank, choose talents, a second set of them too, put in glyphs, fight beside a pet or a totem, and change the rules with Lua while it runs.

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

Characters, guilds and auctions are kept in `state/world.db`, a SQLite file that any SQLite tool can read; `LEYLINE_SAVE=none` keeps nothing, for runs that start afresh. `LEYLINE_SEED` gives a run the same dice every time, `LEYLINE_SEASONS=0` turns holidays off, and `LEYLINE_SIGNATURES` says how many must sign a guild charter (9 if unset). The server listens on this machine only; `LEYLINE_LISTEN` and `LEYLINE_ADDRESS` change that. `LEYLINE_LOGIN_PORT` (3725) and `LEYLINE_WORLD_PORT` (8086) are its ports, `LEYLINE_NAME` and `LEYLINE_MOTD` the realm's name and greeting, and `LEYLINE_PVP=1` makes it a realm where the two sides fight. `LEYLINE_STATE` and `LEYLINE_MODS` name other folders than `state` and `mods.d`. On a small server `LEYLINE_FIELD_MIN=1` lets battlegrounds and arenas begin with so few a side; `LEYLINE_FIELD_READY` is the seconds to get ready, and `LEYLINE_ARENAS=4,8` plays only those arenas. With `LEYLINE_COMMANDS=1`, everyone may use the owner's chat commands (`.help`), which is meant for testing.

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

## Mods

A mod is a folder in `mods.d/`: Lua that hears what happens and acts on it, `.json` files with creatures, items, spells and quests, plugins in Blood that decide rules as they are applied, and code for the players' own clients. Save a file, and the running game has the change a second or two later. **[MODDING.md](MODDING.md)** begins with a first mod and lists all there is; `examples/mods` has four to copy, and `tools/play test` runs their tests without a client.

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

Each ported file says at its top what was left out.

## Working on it

[CONTRIBUTING.md](CONTRIBUTING.md) says how to build and check it, what lies where, and which tools measure and compare it. [AGENTS.md](AGENTS.md) has the rules the code keeps to, for people and for AI agents.

## Licence

GPL-3.0-or-later ([LICENSE](LICENSE)), because much of it is ported from AzerothCore, which is GPL-2.0-or-later but for some files under the AGPL that Leyline doesn't use. [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) says what comes from whom.

Leyline has nothing to do with Blizzard Entertainment and isn't endorsed by them. World of Warcraft is their trademark. No game data, or anything made from it, is in this repository: you bring your own.
