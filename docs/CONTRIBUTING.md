# Contributing

You need Linux, Docker and git. The Blood compiler runs in a container through `tools/dev`, so you don't install it. A few tools also need Python 3.11 or [Bun](https://bun.sh).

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
| `server` | Main program: network, files and clock, all on one thread |
| `game` | The game rules. No network, files or clock in here, so the same input always gives the same result |
| `content` | Loads the game's tables into memory |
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
