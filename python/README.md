# Leyline gym

Small worlds for training language models by reinforcement: the model reads text and answers with tool calls, and the game decides what comes of them. The worlds are Leyline's own, a server for WoW 3.3.5a, played without a network or a screen and thousands of times faster than life. Nothing here needs a GPU, and the package needs nothing but Python 3.11.

| Task | What it is about | Limits | Score, 0 to 1 |
|---|---|---|---|
| `Duel` | One character with a handful of spells against one creature about its match. The seed chooses class, level, foe, place and distance. | 60 calls, 3 minutes of game time | A win is worth 0.6 and up to 0.4 more for the health left; a loss up to 0.3 for what the foe has lost. |
| `Boss` | One of a party of five against one of the first bosses of the Deadmines; the other four play themselves. The seed chooses the boss, the part one has and the level. | 80 calls, 5 minutes | A win is worth 0.6 and 0.1 more for each of the others who live; a loss up to 0.3 for what the boss has lost. Nothing for whoever never struck or cast. |
| `Levels` | A new human in Northshire, by quests and kills to level 5, or to level 3 with `level=3`. The seed chooses the class. | 400 calls, 45 minutes | The share of the experience that takes. |

A seed and the calls decide everything: the same ones give the same text and score, whatever else the process plays.

## Installing

You need Docker to build the program, and AzerothCore's extracted data (`dbc`, `maps`, `mmaps`, `vmaps`) and source tree for the world; name them in `.env` as `LEYLINE_DATA` and `LEYLINE_AC` (see the [README of Leyline](../README.md)). None of the game's data comes with this. Then, in the checkout:

```sh
tools/content                                   # once: exports the world's tables to out/content
tools/dev blood build gym.main -o out/gym       # the program that plays
pip install -e python                           # or set PYTHONPATH=python
```

The package starts the program by itself. `LEYLINE_GYM` and `LEYLINE_CONTENT` name another program or other tables.

## An example

```python
from leyline_gym import Duel

env = Duel()
text = env.reset(seed=7)                        # what the model is told first
while not env.done:
    name, arguments = my_model(text)            # such as ("cast", {"spell": "Fireball"})
    text = getattr(env, name)(**arguments)      # what came of it
print(env.score, env.parts)                     # for the trainer, never for the model
```

There are nine tools, the same in every task: `look`, `go`, `attack`, `cast`, `wait`, `stop`, `talk`, `use` and `loot`. `tool_schemas()` gives them as the JSON that chat templates take. A call that makes no sense is answered with what would; it counts as a call. An answer looks like this:

```
Your Fireball hits Old Wolf #1 for 41.
Old Wolf #1 hits you for 12.
You: 187/210 health, 244/310 mana.
Old Wolf #1: 62% health, 4 yards away, fighting you.
8.5 of 180 s, call 4 of 60.
```

For many episodes at once, over several processes, there is `Batch`:

```python
from leyline_gym import Batch

with Batch("levels", 64) as worlds:
    steps = worlds.reset(range(64), level=3)
    while not all(step.done for step in steps):
        steps = worlds.act([None if step.done else my_model(step.text) for step in steps])
```

With TRL's `GRPOTrainer`, give the class as `environment_factory=Duel` and a dataset with the columns `prompt` and `seed` (and `level`, for `Levels`): each row is reset with its columns, the methods become the tools, and `get_reward` pays the score. `tests/test_trl.py` does that with TRL 1.20 and a scripted player in place of a model.

Seeds from 1,000,000,000 on are for measuring only: an environment refuses them unless it was made with `held_out(Duel)` or `Batch(..., held_out=True)`, which in turn take no others.

`players.py` has a random player and a scripted one, which read the same text a model does. In 2,000 duels the scripted one wins a little more than half.

## Speed

```sh
python3 -m leyline_gym.bench keep               # measures, and keeps the result in out/bench
python3 -m leyline_gym.bench                    # measures, and says what changed since
```

It plays each task on fixed seeds with the scripted player, and then gives the same calls to the program alone. It takes about two minutes and tells:

- **the digest**, over every call, text and score. While it stays the same, the same was played, and any difference is one of speed. If it changes, something else was played: keep a new result before comparing speed again. The command ends with 1 then.
- **instructions** for a reset, a call and an episode. They hardly depend on what else the machine does, so compare these first. They need `perf`.
- **episodes and calls a second**, and how much faster than life, with one process, four, and one for each core (`--processes 1,8` for others). Only worth comparing on a quiet machine.
- **the time of a reset, and memory** with 1, 100 and 1,000 worlds in one process, each played for 20 calls.

On a Ryzen desktop with 16 threads, busy with other work:

| Task | Reset | Instructions a call | an episode | Episodes a second with 1 process | with 16 | Faster than life with 16 | Memory of 1, 100 and 1,000 worlds |
|---|---:|---:|---:|---:|---:|---:|---|
| duel | 0.5 ms | 0.4 M | 12 M | 385 | 3,200 | 104,000 times | 250, 320, 505 MB |
| boss | 0.3 ms | 1.0 M | 53 M | 69 | 510 | 38,000 times | 250, 270, 545 MB |
| levels | 9 ms | 4.1 M | 1,670 M | 1.7 | 16 | 17,000 times | 250, 315, 1,120 MB |

A process does one thing at a time: run one for each core. The first worlds of a process cost more than later ones, because characters are put together once and then copied.

## Adding a task

The program is in `gym/`, in Blood; the package only speaks to it.

1. Write `gym/<task>.blood`: a function that draws from the seed, one that makes what can be kept and copied (see `Host.duelist`), `Episode.begin_<task>` that places everybody and calls `Episode.start` with the time limit, and the goal, the end and the score. `duel.blood` is the shortest example.
2. Name it in `Task` and `Episode.judge` in `gym/episode.blood`, and in `Host.begin` and `Episode.score` in `gym/gym.blood`.
3. Add a class for it in `leyline_gym/env.py`, to `TASKS` there, and to `EPISODES` in `leyline_gym/bench.py`.
4. Show that nothing but seed and calls decides an episode: `out/gym out/content "$LEYLINE_DATA" prove <task> 100` plays each alone, taking turns with others, and packed and unpacked in between. All chance has to come from the seed, never from the order of a set or map.
5. Try to be paid without doing it: play it with `IdlePlayer` and `RandomPlayer`.

What the model is told has to come from what a client would show. New tools go into `gym/tools.blood` and as methods into `Env`.

## Tests

```sh
PYTHONPATH=python python3 -m unittest discover -s python/tests
```

GPL-3.0-or-later, as all of Leyline.
