# Leyline

A world server for WoW 3.3.5a written in [Blood](https://blood-lang.org), built to use very little CPU and memory.

**This is an alpha.** The basics should work, but a lot is missing: see [What's missing](#whats-missing).

## Performance

| | AzerothCore | AzerothCore, ships off | Leyline |
|---|---:|---:|---:|
| CPU, empty server | 86% | 7% | 0% |
| CPU, 120 players standing around | 95% | 47% | 3% |
| CPU, 120 players walking | 124% | 98% | 12% |
| CPU, 120 players killing mobs | 118% | 105% | 10% |
| CPU, 120 players hitting a raid dummy | 116% | 86% | 10% |
| Memory | 2.1 GB | 1.0 GB | 0.3 GB |

100% is one full CPU core. "Ships" are the boats and zeppelins: AzerothCore keeps the map loaded along their routes even when nobody is there. Leyline's ships are on.

These are the default settings. If you turn AzerothCore's ships off and also slow it down to Leyline's 20 updates a second, the gap in the busy tests shrinks to 5 to 7 times.

Test setup and caveats: [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

## Getting started

You need:

- Linux with Docker and git, and a CPU from 2013 or later. Or [a Mac](#on-a-mac), without Docker
- AzerothCore's extracted game data: a folder containing `dbc`, `maps`, `vmaps` and `mmaps`. [AzerothCore's guide](https://www.azerothcore.org/wiki/server-setup) explains how to make it from a 3.3.5a client.

Set it up once:

```sh
./setup /path/to/data
```

This builds the server and downloads AzerothCore's world database. Then create an account and start the server:

```sh
tools/play account yourname    # asks for a password
tools/play server              # Ctrl-C saves and stops
```

To connect, put `set realmlist "127.0.0.1:3725"` in your client's `realmlist.wtf`.

To use WrathPlus instead, add these to `.env` and run `tools/play`:

```sh
LEYLINE_CLIENT=/path/to/wrathplus
LEYLINE_CLIENT_DATA="/path/to/WoW 3.3.5a/Data"
```

By default the server only accepts connections from your own machine. That and everything else you can change is in [docs/SETTINGS.md](docs/SETTINGS.md).

### On a Mac

Leyline also runs natively on a Mac with Apple silicon and macOS 15 or later. You need Apple's command line tools and MySQL 8.4:

```sh
xcode-select --install
brew install mysql@8.4
```

MySQL is only used to read AzerothCore's tables, once, so you don't have to start it. If you don't use Homebrew, unpack the macOS archive from [MySQL's website](https://dev.mysql.com/downloads/mysql/8.4.html) anywhere and put `LEYLINE_MYSQLD=/path/to/it/bin/mysqld` in `.env`.

The rest is the same as above, starting with `./setup`. The numbers under [Performance](#performance) are from Linux.

## Features

- **Playing:** all ten classes to level 80, quests, dungeons, professions, guilds, mail, the auction house, talents, glyphs, pets, arenas and three battlegrounds.
- **Mods:** write them in Lua, JSON or Blood. Save a file and the running server picks it up, without a restart. See [docs/MODDING.md](docs/MODDING.md).
- **AI agents:** programs can play over HTTP and WebSocket, using the same API as [wrath-mcp](https://github.com/Shard/wrath-mcp). See [docs/AGENT-API.md](docs/AGENT-API.md).
- **Training:** small, fast environments for reinforcement learning, with a Python package. See [training/python](training/python/README.md).

## What's missing

Not there at all:

- The dungeon finder
- Pet stables
- Phasing, which about 115 quests need, mostly in Northrend
- Alterac Valley, Strand of the Ancients, Isle of Conquest and Wintergrasp

Only basic boss fights, without their scripted abilities:

- All raids except Molten Core, Onyxia's Lair and Zul'Gurub
- Old Hillsbrad and the Black Morass
- All Northrend dungeons except Utgarde Keep, Utgarde Pinnacle, the Nexus and the Oculus

Good to know:

- **Quests:** about 90% of open-world quests can be completed: 99% up to level 20, 95% from 21 to 40, and 78% from 71 up. An automated test checks this. It proves a quest can be finished, not that it plays well.
- **Clients:** it has only been tested with WrathPlus so far, not with Blizzard's own client.
- **Memory:** map areas stay loaded once visited. The whole world takes about 3 GB.
- **Mind control:** creatures and players can't mind-control a player.
- **Dual spec:** talent spell ranks learned from a trainer count for both specs.
- **Small things:** no drunkenness, no Scourge invasion, no fishing contest winner, no looting players in battlegrounds, and no Sentry Totem view.

## Contributing

See [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md).

## Licence

GPL-3.0 ([LICENSE](LICENSE)), because much of it is ported from AzerothCore, which is GPL-2.0-or-later but for some files under the AGPL that Leyline doesn't use. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Leyline is unaffiliated with Blizzard Entertainment. World of Warcraft and other Blizzard IP is owned by Blizzard Entertainment.
