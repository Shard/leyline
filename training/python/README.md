# Leyline gym

Small game environments for training language models with reinforcement learning. The model reads text, answers with tool calls, and the game decides what happens. It runs on Leyline, a server for WoW 3.3.5a, without a network or a screen, thousands of times faster than real time.

It needs no GPU, and nothing in Python beyond Python 3.11.

| Task | What the model does | Limits | Score, 0 to 1 |
|---|---|---|---|
| `Duel` | Fights one creature of about its own strength | 60 calls, 3 minutes of game time | Win: 0.6, plus up to 0.4 for health left. Loss: up to 0.3 for damage done |
| `Boss` | Plays one of a party of five against an early Deadmines boss. The other four play themselves | 80 calls, 5 minutes | Win: 0.6, plus 0.1 for each other member alive. Loss: up to 0.3 for damage done. Nothing if it never attacked |
| `Levels` | Starts as a new human and levels to 5 through quests and kills (or to 3, with `level=3`) | 400 calls, 45 minutes | Share of the needed experience it earned |

The seed picks the details, such as class, level and enemy. The same seed and the same calls always give the same text and score.

## Install

Set up Leyline first with `./setup`, as in the [main README](../../README.md#getting-started). Then, in the top folder:

```sh
tools/dev blood build gym.main -o out/gym
pip install -e training/python
```

The package starts the game program by itself. Set `LEYLINE_GYM` or `LEYLINE_CONTENT` to use a different program or different tables.

## Example

```python
from leyline_gym import Duel

env = Duel()
text = env.reset(seed=7)                        # what the model is told first
while not env.done:
    name, arguments = my_model(text)            # such as ("cast", {"spell": "Fireball"})
    text = getattr(env, name)(**arguments)      # what came of it
print(env.score, env.parts)                     # for the trainer, never for the model
```

The nine tools are the same in every task: `look`, `go`, `attack`, `cast`, `wait`, `stop`, `talk`, `use` and `loot`. `tool_schemas()` returns them as JSON for chat templates. A call that makes no sense gets an explanation back, and still counts as a call.

A typical answer:

```
Your Fireball hits Old Wolf #1 for 41.
Old Wolf #1 hits you for 12.
You: 187/210 health, 244/310 mana.
Old Wolf #1: 62% health, 4 yards away, fighting you.
8.5 of 180 s, call 4 of 60.
```

To run many episodes at once over several processes, use `Batch`:

```python
from leyline_gym import Batch

with Batch("levels", 64) as worlds:
    steps = worlds.reset(range(64), level=3)
    while not all(step.done for step in steps):
        steps = worlds.act([None if step.done else my_model(step.text) for step in steps])
```

### With TRL

Pass the class to `GRPOTrainer` as `environment_factory=Duel`, with a dataset that has the columns `prompt` and `seed` (and `level`, for `Levels`). The methods become tools and `get_reward` returns the score. `tests/test_trl.py` is a working example with TRL 1.20.

### Seeds for evaluation

Seeds from 1,000,000,000 up are reserved for evaluation, so you can't train on them by accident. Use `held_out(Duel)` or `Batch(..., held_out=True)` to play them.

### Baselines

`players.py` has a random player and a scripted one that read the same text as a model. The scripted one wins a little over half of its duels.

## Speed

Measured on a Ryzen desktop with 16 threads that was also doing other work:

| Task | Reset | Instructions per call | Instructions per episode | Episodes/s, 1 process | Episodes/s, 16 processes | Faster than real time, 16 processes | Memory with 1, 100 and 1,000 worlds |
|---|---:|---:|---:|---:|---:|---:|---|
| duel | 0.4 ms | 0.4 M | 13 M | 610 | 3,700 | 119,000x | 265, 355, 650 MB |
| boss | 0.3 ms | 1.2 M | 62 M | 104 | 720 | 50,000x | 260, 300, 685 MB |
| levels | 4 ms | 4.3 M | 1,770 M | 4.8 | 33 | 36,000x | 260, 345, 1,315 MB |

Each process uses one core, so run one per core.

To measure it yourself, which takes about two minutes:

```sh
python3 -m leyline_gym.bench keep   # save the current result
python3 -m leyline_gym.bench        # compare with it
```

It plays fixed seeds with the scripted player. First look at the checksum: if it changed, the game played out differently and the speeds can't be compared. Then compare the instruction counts, which hardly depend on what else your machine is doing (they need `perf`, so Linux). Episodes per second are only reliable on a quiet machine.

## Add a task

The game side is in `training/gym/`, written in Blood.

1. Write `training/gym/<task>.blood`. `duel.blood` is the shortest example. It needs:
   - a function that picks the details from the seed
   - `Episode.begin_<task>`, which places everyone and calls `Episode.start` with the time limit
   - the goal, the end condition and the score
2. Add it to `Task` and `Episode.judge` in `training/gym/episode.blood`, and to `Host.begin` and `Episode.score` in `training/gym/gym.blood`.
3. Add a class in `leyline_gym/env.py` and to `TASKS` there, and to `EPISODES` in `leyline_gym/bench.py`.
4. Check that it is repeatable: `out/gym out/content "$LEYLINE_DATA" prove <task> 100`.
5. Check that it can't be cheated: `IdlePlayer` and `RandomPlayer` should score badly.

Only tell the model what a real game client would show. New tools go into `training/gym/tools.blood`, and as methods into `Env`.

## Tests

```sh
PYTHONPATH=training/python python3 -m unittest discover -s training/python/tests
```
