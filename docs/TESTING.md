# Testing

`tools/check` runs everything that has to pass before a commit. These are the larger tests you can also run by themselves. Each script explains its options at the top of the file.

| Command | What it does |
|---|---|
| `tools/monkey` | Plays random worlds with 40 players who send anything a client can. When something breaks, it finds the shortest way to repeat it |
| `tools/rubbish` | Sends garbage to the server's network ports |
| `tools/crash` | Kills the server while it saves, and checks that no data is damaged |
| `tools/soak HOURS` | Keeps a server running with players coming and going. Watch `out/soak/rounds.tsv` for growing memory |
| `tools/try` | Starts a server and a WrathPlus client without a window, to test with a real client |
| `tools/wrathbench/run` | Runs WrathBench's own live tests against Leyline |
| `tools/versus.ts` | Measures CPU and memory against AzerothCore: see [BENCHMARKS.md](BENCHMARKS.md) |
| `tools/trial` | Speed tests, below |
| `tools/sweep` | Quest tests, below |

They run on Linux and on a Mac, except `tools/wrathbench/run`, which is for Linux. On a Mac, `tools/versus.ts` can't measure a server that runs in Docker.

## Speed tests

Use `tools/trial` when you make something faster. It plays the scenarios in `tests/trial/scenarios` without a network and reports the cost of each, plus a checksum of everything that happened.

```sh
tools/trial keep     # save the current results
                     # ...change something...
tools/trial          # compare
```

The cost should go down and the checksum should stay the same. If the checksum changes, you changed the game, not just its speed. On a Mac the cost goes up and down by up to about three percent by itself.

| Scenario | What it is |
|---|---|
| `raid` | The most realistic raid: ten classes with talents, pets and several spells each |
| `one` | One paladin killing mobs |
| `forty` | Forty players killing mobs, each alone |
| `deadmines` | A party in the Deadmines |
| `lucifron`, `moltencore` | Simple raids with one or two spells each and no talents. Over ten times cheaper than `raid`, so don't use them to judge raid cost |

## Quest tests

`tools/sweep` tries to complete every quest in the game and writes the results to `out/sweep/table.tsv`. It takes about four minutes.

```sh
tools/dev blood build sweep.main -o out/sweep.bin   # build it first
tools/sweep                          # all quests
tools/sweep --levels 1-20            # or --zone NAME, or --ids 33,783
tools/sweep --against old-table.tsv  # what changed
```

| Result | Meaning |
|---|---|
| `ok` | The quest can be completed |
| `ok` with a mark | It can be completed, but the test had to help, for example by handing over a rare drop (`given:luck`) or a crafted item (`given:craft`) |
| `fail` | No way through was found, with the reason. `script NAME` means it needs an AzerothCore script that hasn't been ported |
| `ac` | It can't be done on AzerothCore either |

The test teleports, heals the character and kills with an admin command. So `ok` means the quest works, not that the walk or the fight is reasonable.

`tools/sweep --honest 20` tests that part: it plays 20 quests by really walking and fighting. The scripted player isn't very good, so treat a failure as a hint about where to look.
