# Benchmarks

**These numbers are being redone.** AzerothCore had its ships and zeppelins running, which load the map along their routes and use a lot of CPU and memory even on an empty server. A comparison with them turned off will be added here.

Leyline against AzerothCore, measured in December 2026. With 120 active players, Leyline used about 12 times less CPU than AzerothCore on its default settings, and 7 times less memory.

In every table, 100% CPU is one full core.

## Default settings

| | AzerothCore | Leyline | Difference |
|---|---:|---:|---:|
| Empty server | 86% | 0% | |
| 40 players standing around | 89% | 1% | |
| 40 players walking | 97% | 2% | 43x |
| 40 players killing mobs | 96% | 2% | 39x |
| 40 players hitting a raid dummy | 93% | 2% | 49x |
| 120 players standing around | 95% | 2% | 41x |
| 120 players walking | 124% | 10% | 12x |
| 120 players killing mobs | 118% | 9% | 13x |
| 120 players hitting a raid dummy | 116% | 9% | 13x |
| Memory | 2.1 GB | 0.3 GB | 7x |

## AzerothCore tuned to use less CPU

By default AzerothCore runs its main loop as often as it can, up to 1,000 times a second, so it uses most of a core even when nobody is online. Leyline updates 20 times a second.

To compare the two at the same update rate, we set `MinWorldUpdateTime` and `MapUpdateInterval` to 50 ms in AzerothCore's config and ran the test again:

| | AzerothCore, 20 updates a second | Leyline | Difference |
|---|---:|---:|---:|
| Empty server | 14% | 0% | |
| 120 players standing around | 19% | 2% | 10x |
| 120 players walking | 82% | 9% | 9x |
| 120 players killing mobs | 74% | 9% | 8x |
| 120 players hitting a raid dummy | 67% | 10% | 7x |
| Memory | 2.1 GB | 0.3 GB | 7x |

## How it was tested

- Both servers ran on the same machine at the same time: a Ryzen 7 5800X with 8 cores.
- The same script played both, sending the same kinds of requests at the same rate. Each test ran for 45 seconds, three times. The tables show the averages.
- Both servers did about the same amount of work. In the raid dummy test at 20 updates a second, players landed 12,497 hits on AzerothCore and 12,568 on Leyline.

## Caveats

- **These are scripted players, not real game clients.** They connect to AzerothCore through [wrath-mcp](https://github.com/Shard/wrath-mcp)'s module, and to Leyline through its built-in version of the same API. The module also writes a log of everything it does, which adds to AzerothCore's CPU use.
- **AzerothCore's database is not counted.** Its CPU and memory would come on top. Leyline's saving is included.
- **Nothing above 120 players has been tested.**
- **The machine was also doing other work**, so expect the numbers to vary a little.
- **Leyline does less.** Some features are [still missing](../README.md#whats-missing).
- **Leyline's memory grows** as players explore, up to about 3 GB if they visit the whole world.

## Run it yourself

You need [Bun](https://bun.sh), a checkout of wrath-mcp, and for the AzerothCore side a server with wrath-mcp's module built in. Point the script at one server at a time:

```sh
export WRATH_MCP=/path/to/wrath-mcp
export MODULE_URL=http://127.0.0.1:PORT MODULE_SECRET=...
export SERVER_PID=...            # or SERVER_CONTAINERS=name, if it runs in Docker

bun tools/versus.ts load walk 120 45      # test, players, seconds
```

The tests are `idle`, `stand`, `walk`, `hunt` and `raid`. Before `raid`, run `bun tools/versus.ts raiders 120` once to create the level 80 characters. On AzerothCore that prints some SQL to run as well. The script plays on accounts named `VERSUS1`, `VERSUS2` and so on, which the module's settings must allow.

## Training

For the speed of the training environments, see [training/python/README.md](../training/python/README.md#speed).
