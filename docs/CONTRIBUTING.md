# Contributing

You need git, and Linux with Docker, [Linux with clang](#on-linux-without-docker) or [a Mac](#on-a-mac). The Blood compiler runs through `tools/dev`, so you don't install it. A few tools also need Python 3.11 or [Bun](https://bun.sh).

```sh
tools/dev tools/native   # once: builds the C and C++ parts
tools/dev blood test     # unit tests, no game data needed
tools/check              # everything; run this before you commit
```

`tools/check` compares Leyline with AzerothCore if you have run `./setup` and have AzerothCore's full source (`LEYLINE_AC` in `.env`). Otherwise it skips those parts and says so.

Read [AGENTS.md](../AGENTS.md) for the code rules. The two that matter most:

- Rules ported from AzerothCore need a test that compares them with AzerothCore's own code.
- Never commit game data.

Contributions are licensed under GPL-3.0-or-later, like the rest.

## The world tables

`tools/content` makes the tables in `out/content` from AzerothCore's SQL. `./setup` runs it once. Run it again when you change `LEYLINE_AC`, or need another table: add its name to the list in that script.

It doesn't use a database. `src/tables` reads the SQL itself, but only the parts of MySQL that AzerothCore's files use. If a new file has something it doesn't know, it stops and names the file and the line. Then teach it that part, and check the result against a real MySQL 8.4: the files must be the same, byte for byte, as what `mysql --batch -e 'select * from TABLE'` prints.

## On Linux without Docker

`tools/dev` uses Docker if it is installed. If it isn't, or with `LEYLINE_NATIVE=1` in `.env`, it runs commands directly: with your own rights, and with your network. It downloads the pinned Blood once, checks it, and keeps it in `~/.cache/leyline-dev`. The rest comes from your system: clang 16 or later with its C++ library, and lld for `tools/check`.

The container always has clang 18, so use that if a build fails with yours.

## On a Mac

You need Apple silicon, macOS 15 or later and Apple's command line tools (`xcode-select --install`).

`tools/dev` never uses a container here: it works as on Linux without Docker. Everything but Blood comes from Apple, so scripts have to work with bash 3.2 and with Apple's `awk`, `sed` and `clang`, and can't use `/proc`. Scripts that run through `tools/dev` find the game data at `${LEYLINE_DATA:-/data}` and AzerothCore at `${LEYLINE_AC:-/ac}`, which is right in both places.

The `python3` that comes with a Mac is too old for the Python gym. Without 3.11 or later in your `PATH`, `tools/check` skips the gym's Python tests and says so.

These only work on Linux:

- `tools/wrathbench/run`
- `tools/trial profile` and the instruction counts of `leyline_gym.bench`, which need `perf`
- `SERVER_CONTAINERS` in `tools/versus.ts`. On a Mac, use `SERVER_PID`

## Folders

| | |
|---|---|
| `src/` | The server |
| `tests/` | Larger tests. Unit tests are next to the code, in `*_tests.blood` |
| `training/` | Reinforcement learning environments |
| `addon/` | Client addon that lets mods run code in the game client |
| `examples/` | Example mods |
| `tools/` | Scripts for running, building and testing |
| `docs/` | Documentation |
| `third_party/` | Code from other projects |

`out/`, `state/` and `mods.d/` are created on your machine and ignored by git.

### `src/`

| | |
|---|---|
| `server` | Main program: network, files and clock. The world has one thread. Writing to players (`carrier.blood`), saving (`books.blood`) and handing out mods' files (`porter.blood`) have one each |
| `game` | The game rules. No network, files or clock in here, so the same input always gives the same result |
| `content` | Loads the game's tables into memory |
| `tables` | Makes those tables from AzerothCore's SQL. Not part of the server |
| `wire`, `auth` | Network packets, encryption and login |
| `door` | The [agent API](AGENT-API.md) |
| `store` | Saves characters to SQLite |
| `mods`, `script` | The mod API and the Lua runtime |
| `modtest` | Runs mods' own tests |
| `ground`, `terrain`, `nav`, `sight`, `loader` | Maps: ground height, pathfinding and line of sight |
| `hands` | Scripted players, used by tests and training |
| `keep` | Turns data into bytes and back |
| `engine` | Vectors and random numbers |

`src/game` is grouped by topic: `classes`, `spells`, `creatures`, `quests`, `items`, `dungeons`, `pvp`, `social`, `player` and `places`. `compare` prints results for the comparisons with AzerothCore. Start with `src/game/world.blood`.

### `tests/`

| | |
|---|---|
| `oracle`, `lab` | Compare Leyline with AzerothCore: `oracle` builds AzerothCore's code, `lab` is Leyline's side |
| `monkey` | Players that send random messages, to find crashes |
| `wild` | Random mods, to find crashes |
| `sweep` | Plays every quest |
| `trial` | Repeatable speed tests |
| `feats` | Casts every spell and talent of a class |
| `crowd` | Measures the cost of many players |

More about these in [TESTING.md](TESTING.md).
