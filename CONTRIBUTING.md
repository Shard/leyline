# Working on Leyline

You need Linux, Docker and git. The Blood toolchain is pinned and comes in a container, which `tools/dev` runs anything in; some tools want Python 3.11 or [Bun](https://bun.sh) besides.

```sh
tools/dev tools/native   # once: builds Lua and Detour, which the Blood packages link
tools/dev blood test     # the unit tests, no game data needed
tools/check              # everything, with the comparisons if .env names the data (see ./setup)
```

Run `tools/check` before a commit. Without game data it says what it skipped. The rules the code keeps to are in [AGENTS.md](AGENTS.md): above all, a rule ported from AzerothCore comes with a comparison against AzerothCore's own code, and no game data enters git. What you contribute is under the GPL, version 3 or later, as the rest is.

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

## Against WrathBench and AzerothCore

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
