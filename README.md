# Leyline

A world server for WoW 3.3.5a written in [Blood](https://blood-lang.org), built to use very little CPU and memory.

**This is an alpha.** The basics should work, but a lot is missing: see [What's missing](#whats-missing).

## Performance

| | AzerothCore | AzerothCore, ships off | Leyline |
|---|---:|---:|---:|
| CPU, empty server | 68% | 5% | 0% |
| CPU, 120 players standing around | 85% | 31% | 1% |
| CPU, 120 players walking | 123% | 89% | 4% |
| CPU, 120 players killing mobs | 113% | 72% | 3% |
| CPU, 120 players hitting a raid dummy | 112% | 68% | 3% |
| Memory | 2.0 GB | 1.0 GB | 0.3 GB |

100% is one full CPU core. "Ships" are the boats and zeppelins: AzerothCore keeps the map loaded along their routes even when nobody is there. Leyline's ships are on.

These are the default settings. If you turn AzerothCore's ships off and also slow it down to Leyline's 20 updates a second, Leyline still uses 11 to 15 times less CPU in the busy tests.

Test setup and caveats: [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

## Getting started

You need:

- Linux with git, and either Docker or clang 16 or later. The CPU has to be x86-64, from 2013 or later. Or use [a Mac](#on-a-mac)
- AzerothCore's extracted game data: a folder containing `dbc`, `maps`, `vmaps` and `mmaps`. [AzerothCore's guide](https://www.azerothcore.org/wiki/server-setup) explains how to make it from a 3.3.5a client.

Set it up once:

```sh
./setup /path/to/data
```

This builds the server, downloads AzerothCore's source and makes the world tables from it. You don't need a database server. If something is missing, `./setup` says what and how to get it. Then create an account and start the server:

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

### Moving from AzerothCore

You can bring your accounts and characters with you. Dump AzerothCore's two databases, then import them with the server stopped:

```sh
mysqldump --hex-blob acore_auth > auth.sql
mysqldump --hex-blob acore_characters > characters.sql
tools/play import auth.sql characters.sql
```

Everyone keeps their password, level, items, bank, spells, talents, quests, reputation, achievements, pets, mail and friends. Guilds with their banks, arena teams, saved raids and calendar events come too, buffs and cooldowns run on, and auctions are mailed back to their owners. It only imports into a server that has no characters yet.

### On Linux without Docker

If you have Docker, the build runs in a container and you need nothing else. Without Docker, install clang:

```sh
sudo apt install clang curl      # Debian, Ubuntu
sudo dnf install clang curl      # Fedora
sudo pacman -S clang curl        # Arch
```

If you have Docker but don't want to use it, put `LEYLINE_NATIVE=1` in `.env`.

### On a Mac

Leyline also runs natively on a Mac with Apple silicon and macOS 15 or later. You only need Apple's command line tools:

```sh
xcode-select --install
```

The rest is the same as above, starting with `./setup`. The numbers under [Performance](#performance) are from Linux.

## Features

- **Playing:** all ten classes to level 80, quests, dungeons, professions, guilds, mail, the auction house, talents, glyphs, pets, arenas, all six battlegrounds, Wintergrasp, PvP objectives in the open world, the dungeon finder and the raid browser.
- **Events:** holidays start and stop by date, with their quests, vendors and bosses. There is weather, a fishing contest and fireworks. Operators can start the Scourge invasion and set how far the Isle of Quel'Danas has been won back.
- **Running a realm:** game master commands with AzerothCore's names and four levels of rights, bans, mutes, tickets, repeating notices, and [settings](docs/SETTINGS.md) for rates, levels and more.
- **Remote console:** telnet and SOAP as AzerothCore has them, so websites and scripts made for it can register accounts, send items or restart the server. Both are [off until you set a port](docs/SETTINGS.md#remote-console).
- **Mods:** write them in Lua, JSON or Blood. Save a file and the running server picks it up, without a restart. See [docs/MODDING.md](docs/MODDING.md).
- **AI agents:** programs can play over HTTP and WebSocket, using the same API as [wrath-mcp](https://github.com/Shard/wrath-mcp). See [docs/AGENT-API.md](docs/AGENT-API.md).
- **Training:** small, fast environments for reinforcement learning, with a Python package. See [training/python](training/python/README.md).

## What's missing

Not there at all:

- Warden, the check for cheating clients
- Watching arenas as a spectator

Good to know:

- **Quests:** about 96% of open-world quests can be completed: 99% up to level 20, and 95 to 96% from there to level 80. An automated test checks this. It proves a quest can be finished, not that it plays well.
- **Clients:** it has only been tested with WrathPlus so far, not with Blizzard's own client.
- **Memory:** ground that nobody has been near for 15 minutes is unloaded, but buildings stay loaded once visited.
- **Agents:** programs that play through the agent API can walk, swim, fly on their own mount, take flight paths and ride boats, zeppelins, lifts and the tram. Knockbacks throw them, but not while they fly or ride.
- **Argent Tournament:** jousting works, but pennants, duels in the saddle and summoning your own tournament mount don't.
- **Raids:** every raid is in, and scripted fights test them. No real raid group has played them, so expect bugs, and expect some damage and timing to be off.
- **Holidays:** a few small things are left out. The comment at the top of each file in `src/game/feasts` says which.

## Contributing

See [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md).

## Licence

GPL-3.0 ([LICENSE](LICENSE)), because much of it is ported from AzerothCore, which is GPL-2.0-or-later but for some files under the AGPL that Leyline doesn't use. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Leyline is unaffiliated with Blizzard Entertainment. World of Warcraft and other Blizzard IP is owned by Blizzard Entertainment.
