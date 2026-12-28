# Leyline

A world server for WoW 3.3.5a written in [Blood](https://blood-lang.org), built to use very little CPU and memory. It aims to stand in for AzerothCore one proven piece at a time: for evals and training, for WrathPlus and mods, and later for servers that link together.

It is at the start. Today it has:

- `engine/`: a deterministic world with a virtual clock, snapshots, forks and replays. Units walk routes; nothing else lives in it yet.
- `terrain/`: heights, areas, liquid levels and holes from AzerothCore's extracted `.map` tiles.
- `nav/`: pathfinding over AzerothCore's navmesh, through Detour itself.
- `oracle/`: AzerothCore's own code, compiled here to compare against.
- `lab/`: a command-line workbench for comparisons and demos.

## Working on it

Docker is the only requirement; `tools/dev` runs anything in the pinned toolchain.

```sh
tools/dev blood test     # the unit tests, no game data needed
tools/check              # everything, with the comparisons if .env names the data
```

`.env` (ignored by git) names two read-only folders: `LEYLINE_DATA`, an AzerothCore data directory, and `LEYLINE_AC`, its source tree.

## Licence

GPL-3.0-or-later (`LICENSE`), because parts are ported from AzerothCore. `third_party/detour` is AzerothCore's copy of Detour, under its zlib licence. No game data, or anything made from it, belongs in this repository.
