# Leyline

A world server for WoW 3.3.5a written in [Blood](https://blood-lang.org), built to use very little CPU and memory. It aims to stand in for AzerothCore one proven piece at a time: for evals and training, for WrathPlus and mods, and later for servers that link together.

You can log in with a 3.3.5a client or WrathPlus, meet other players, talk, fight, die and come back, loot, trade, take and hand in quests, learn professions, send mail, use the auction house, fly and sail, group up, enter dungeons, found guilds with a charter and share a bank, choose talents, fight beside a pet or a totem, and change the rules with Lua while it runs. Much is still missing: see [what it can't do yet](#what-it-cant-do-yet).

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

Any 3.3.5a client can log in: `set realmlist "127.0.0.1:3725"` in its `realmlist.wtf`. To have `tools/play` open WrathPlus by itself, name it in `.env`: `LEYLINE_CLIENT=/path/to/wrathplus` and `LEYLINE_CLIENT_DATA="/path/to/WoW 3.3.5a/Data"`.

Characters, guilds and auctions are kept in `state/world.db`, a SQLite file that any SQLite tool can read; `LEYLINE_SAVE=none` keeps nothing, for runs that start afresh. `LEYLINE_SEED` gives a run the same dice every time, `LEYLINE_SEASONS=0` turns holidays off, and `LEYLINE_SIGNATURES` says how many must sign a guild charter (9 if unset). The server listens on this machine only; `LEYLINE_LISTEN` and `LEYLINE_ADDRESS` change that. On a small server `LEYLINE_FIELD_MIN=1` lets battlegrounds and arenas begin with so few a side; `LEYLINE_FIELD_READY` is the seconds to get ready, and `LEYLINE_ARENAS=4,8` plays only those arenas. With `LEYLINE_COMMANDS=1`, everyone may use the owner's chat commands (`.help`), which is meant for testing.

## Agents

A program can play too, over the protocol of WrathBench's module (HTTP for what it does, a WebSocket for what it sees), so wrath-mcp's SDK and MCP server work on Leyline as they are. `LEYLINE_MODULE_PORT` opens the door and `LEYLINE_MODULE_SECRET`, 32 characters or more, is what they must show. `LEYLINE_MODULE_ACCOUNTS` lists the accounts that may be played, by commas (any, if it isn't set); `LEYLINE_MODULE_RATE` and `LEYLINE_MODULE_BURST` limit what one of them may do in a second, and `LEYLINE_MODULE_LINES` and `LEYLINE_MODULE_LINES_PER_LEASE` how many connections there may be. An agent is a player like any other: it sends the game what a client would, and hears what a client would.

With `LEYLINE_CLOCK=held` the world stands still until `POST /advance` moves it, so a program that thinks for a minute misses nothing, and one that thinks fast plays hundreds of times faster than life. `LEYLINE_EPOCH` sets the date such a world begins at. `tools/door-try.ts` tries all of it.

The holder of the secret may keep a moment of such a world (`POST /moment {name}`) and take it back there (`POST /moment/back {name}`), which takes less than a millisecond: a boss fight again from its start, as often as needed. Whoever then opens a session on an account that was there goes on as its character. Moments are gone when the server stops.

`POST /place {account, character, place}` puts a character who isn't in the world into a prepared state, for the holder of the secret: level, place, spells, talents, quests half done, things worn and carried. `place` is a scenario as WrathBench writes them (`game/placing.blood` lists what it may say), and the answer names what couldn't be given.

`tools/wrathbench/run` plays WrathBench's own live test scripts against a Leyline it starts for that, from a clean copy, and says which pass. `tools/versus.ts` puts the same players on Leyline and on AzerothCore and measures what each server spends on them.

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

Every folder in `mods.d/` with `.lua` or `.json` files in it is a mod. Saving a file puts the new code into the running world within a second; if it has a mistake, the old code runs on and the server says why. `examples/mods` has some to copy, `script/README.md` explains the language's limits, and `mods/api.blood` lists what mods may ask and do.

Mods make creatures and rule them: `world.spawn` one, have it walk, talk, fight and cast, change its health, size and side, open a window at it with lines to pick from, and hear when its fight starts and ends. `examples/mods/champion` is one who fights whoever asks him to. What a mod made goes when its code changes, and its `start` makes it anew.

A mod brings its own content in `.json` files (any name but `mod.json`): creatures, items, spells, quests, and changes to the game's own, with only the fields that differ. `examples/mods/old-tom` has a man who sells a tonic and wants kobolds gone.

```
{
  "creatures": {
    "tom": { "like": 250, "name": "Old Tom", "level": 20, "sells": ["tonic"], "spawns": [{ "map": 0, "x": -8902.6, "y": -162.6, "z": 81.9 }] },
    "6": { "HealthModifier": 1.5 },
  },
  "items": { "tonic": { "like": 118, "name": "Tom's Tonic" } },
}
```

- A name makes something new, which begins as what it is `like`; a number changes one of the game's own. Fields are the columns of AzerothCore's tables, or the easier words that `content/made.blood` lists. `//` begins a remark.
- Other files and Lua (`world.spawn("tom", place)`) use the same names; `other-mod:name` is another mod's. Mods are read in the order of their folders' names, so a mod can use what those before it made, and the last to change a field has it.
- The numbers behind names come from the names alone. They stay the same over an edit, a restart or another server, and change when a folder or a thing gets another name: then it is another thing.
- Saving puts it into the running world. The world stands still for that long, a second or so. A file with a mistake changes nothing: the server names the file, the line and the field.
- A number must lie within what the game's own things have in that column.
- When a mod is gone, so are its creatures and auras. What characters have of it (items, quests, spells) sleeps and is back when the mod is.
- Clients know spells only from their own files. A mod's spell does what it likes, but looks, sounds and reads like the one that is its `look` (what it is `like`, if it doesn't say). Its number holds the look, so another look makes it another spell. Someone who knows two spells of one look casts the game's own.

A mod may also reach into the game client. Put a `client.lua` beside its other files, and install the addon in `client/AddOns/Leyline` (`tools/play` does that for you). The server sends that file to everyone who has the addon, and again whenever it changes, so an edit shows in every client within seconds. The two halves talk with `world.send(player, text)` and `server.send(text)`. `examples/mods/kill-race` shows a window with everyone's kills. The addon runs whatever Lua the server sends, with the powers of any other addon: install it for servers you trust.

A mod may decide things too, not only hear of them. Two ways:

- **From Lua**, by rules the world keeps by itself: `world.spare(player, seconds)` lets nothing hurt someone, `world.push(player, "left", speed, up)` sends them flying, `world.set_rate` changes what kills and quests give. `examples/mods/dodge-roll` is a dodge roll in thirty lines, client and server.
- **In Blood**, as a plugin: put `.blood` files in the mod's folder, of the namespace `game`, and give what you want to be asked before it happens (damage, a cast, a player's death, every step) as `pub fn <folder>() -> Plugin`. All of `game/` is there to use. `examples/mods/second-wind` is one, with its tests.

Plugins are compiled into the server. `tools/live mods.d <binary> <pidfile>` builds one with them each time you save, tries it, and puts it into the running server: the world, everyone's connections and what plugins noted in `w.notes` carry over, with a pause of about a second. Code that doesn't compile or doesn't start never gets there. On its own, `kill -HUP` makes a running server become whatever build now lies in its place.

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
| `engine/` | Vectors and dice for worlds, and a small world with snapshots, forks and replays that `game/` doesn't use yet. |
| `hands/` | What a client sends, and fighters that play themselves: shared by `trial/`, `sweep/` and `gym/`. |
| `wild/` | Makes mods at random and lets a world live with them, to find what a number can break. |
| `trial/` | Plays a scenario and measures it. |
| `sweep/` | Plays every quest and says which can be done. |
| `gym/`, `python/` | Tasks for training language models (a duel, a boss, the first levels): a program that plays many small worlds over JSON lines, and the Python package for it, with a benchmark of its speed: see [python/README.md](python/README.md). |
| `crowd/` | Fills a world with hunting players and measures what that costs. |
| `oracle/`, `lab/` | AzerothCore's own code compiled to compare against, and our side of the comparison. |

## What it can't do yet

All ten classes have their spells and talents to level 80, tested against made-up spells rather than fights; what gear and auras make of a character, of a swing and of a spell's cast time, power, reach, critical strikes and damage comes out as AzerothCore's own functions have it, on the same dice, and so does what sets off which aura, what the scripts of items and sets do then, what an immunity keeps off and takes off, whom a creature turns to and what a fall does. Glyphs, talents of pets, a second set of talents, the stable, the dungeon finder, Alterac Valley, Strand of the Ancients, Isle of Conquest and Wintergrasp are missing. Dungeons from Deadmines to Outland, Molten Core, Onyxia's Lair and Zul'Gurub run their bosses' scripts; Northrend's and the other raids follow only what AzerothCore's tables say. Of the C++ scripts that quests hang on, most of levels 1 to 20 are here and few of the rest; `tools/sweep` says which quests wait for one. Ground that was loaded stays loaded, about 3 GB for the whole world. Each ported file says at its top what was left out.

`spike/` is a trial, not an integration: WrathBench runs on a clock that stands still while the model thinks.

## Working on it

`tools/dev` runs anything in the pinned toolchain.

```sh
tools/dev blood test     # the unit tests, no game data needed
tools/check              # everything, with the comparisons if .env names the data
```

## Licence

GPL-3.0-or-later (`LICENSE`), because parts are ported from AzerothCore. `third_party/` holds Detour (zlib licence), Lua (MIT) and two packages of Blood's own (MIT). No game data, or anything made from it, belongs in this repository.
