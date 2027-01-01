# Benchmarks

Leyline against AzerothCore, measured on 1 January 2027, with 120 players:

- **Against AzerothCore's default settings with ships off:** 22 to 23 times less CPU when players are walking or fighting, and 4 times less memory.
- **Against AzerothCore tuned to use the least CPU** (ships off, and slowed to Leyline's update rate): 11 to 15 times less CPU when players are walking or fighting, and 3 to 4 times less when they stand still.

In every table, 100% CPU is one full core.

## Default settings

| | AzerothCore | AzerothCore, ships off | Leyline |
|---|---:|---:|---:|
| Empty server | 68% | 5% | 0% |
| 120 players standing around | 85% | 31% | 1% |
| 120 players walking | 123% | 89% | 4% |
| 120 players killing mobs | 113% | 72% | 3% |
| 120 players hitting a raid dummy | 112% | 68% | 3% |
| Memory | 2.0 GB | 1.0 GB | 0.3 GB |

**Why ships matter:** AzerothCore's 20 boats and zeppelins load the map along their whole route, and the creatures there keep running with no players around. That is most of what an empty server costs. "Ships off" is `IsContinentTransport.Enabled = 0` in its config, which removes them from the game.

Leyline's ships are on in every test. It works out where a ship is from the time, so it doesn't load anything along the route. A ship's crew is only in the world while a player is near.

## Same update rate

By default AzerothCore runs its main loop up to 1,000 times a second. Leyline updates 20 times a second. This test slows AzerothCore to the same rate, with `MinWorldUpdateTime` and `MapUpdateInterval` at 50 ms.

| | AzerothCore, ships off | Leyline |
|---|---:|---:|
| Empty server | 1% | 0% |
| 120 players standing around | 5% | 2% |
| 120 players walking | 56% | 4% |
| 120 players killing mobs | 36% | 3% |
| 120 players hitting a raid dummy | 40% | 3% |
| Memory | 1.0 GB | 0.3 GB |

## How it was tested

- Both servers ran on the same machine at the same time: a Ryzen 7 5800X with 8 cores.
- The same script played both, sending the same kinds of requests at the same rate. Each test ran for 45 seconds, three times. The tables show the averages.
- Both servers did about the same amount of work. In the first raid dummy test with ships off, players landed 12,659 hits on AzerothCore and 12,584 on Leyline.
- The "ships on" and "ships off" tests were separate runs. Leyline's numbers are from the "ships off" run.

## Caveats

- **These are scripted players, not real game clients.** They connect to AzerothCore through [wrath-mcp](https://github.com/Shard/wrath-mcp)'s module, and to Leyline through its built-in version of the same API. The module also writes a log of everything it does, which adds to AzerothCore's CPU use.
- **AzerothCore's database is not counted.** Its CPU and memory would come on top. Leyline's saving is included.
- **Nothing above 120 players has been compared.** Leyline alone has run 2,000 players, all in the starting areas, on two thirds of a core of an M-series Mac Studio.
- **The machine was also doing other work**, so expect the numbers to vary a little.
- **Leyline does less.** Some features are [still missing](../README.md#whats-missing).
- **Leyline's memory grows** as players explore, up to about 3 GB if they visit the whole world.

## Run it yourself

You need [Bun](https://bun.sh), a checkout of wrath-mcp, and for the AzerothCore side a server with wrath-mcp's module built in. Point the script at one server at a time:

```sh
export WRATH_MCP=/path/to/wrath-mcp
export MODULE_URL=http://127.0.0.1:PORT MODULE_SECRET=...
export SERVER_PID=...            # or SERVER_CONTAINERS=name, if it runs in Docker (on Linux only)

bun tools/versus.ts load walk 120 45      # test, players, seconds
```

The tests are `idle`, `stand`, `walk`, `hunt` and `raid`. Before `raid`, run `bun tools/versus.ts raiders 120` once to create the level 80 characters. On AzerothCore that prints some SQL to run as well. The script plays on accounts named `VERSUS1`, `VERSUS2` and so on, which the module's settings must allow.

## Training

For the speed of the training environments, see [training/python/README.md](../training/python/README.md#speed).
