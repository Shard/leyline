"""The benchmark: every task on the same held-out seeds, and what players that aren't models get.

    python3 -m leyline_gym.bench                       idle, random and simple player in every task
    python3 -m leyline_gym.bench --cheats              what players get that don't do the task
    python3 -m leyline_gym.bench --player my.code:Me   one of your own: Me(first_text) with choose(text)

The table says the same every time, on any machine and with any number of processes; the last column is
a print of every text, call and score that went into it. How fast it went is told apart from it.
"""

import argparse
import hashlib
import importlib
import json
import math
import sys
import time
from collections.abc import Callable
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass

from .batch import Batch
from .cheats import CHEATS
from .env import TASKS
from .players import IdlePlayer, RandomPlayer, simple
from .seeds import FIRST_HELD_OUT

#: How many seeds of each task are played, from the first held-out one on.
EPISODES = {"duel": 1000, "boss": 500, "levels-short": 200, "levels": 100}
#: So many worlds at once, for the sake of memory.
AT_ONCE = 250
#: About how much of this text goes into a token. It is a rule of thumb: take your own tokenizer to be exact.
CHARACTERS_A_TOKEN = 4

#: Gives a player for an episode, from the task, the seed and the first text.
Make = Callable[[str, int, str], object]

PLAYERS: dict[str, Make] = {
    "idle": lambda task, seed, first: IdlePlayer(),
    "random": lambda task, seed, first: RandomPlayer(seed, first),
    "simple": lambda task, seed, first: simple(task, first),
}


@dataclass
class Result:
    """How one player did in one task, on average over the episodes."""

    task: str
    player: str
    episodes: int
    score: float
    #: Of the average score, from how much the episodes differ.
    error: float
    calls: float
    seconds: float
    tokens: float
    parts: dict[str, float]
    print: str
    #: The scores by episode, in the order of the seeds.
    scores: list[float]
    #: On the clock, which nothing else here depends on.
    took: float


def measure(task: str, make: Make, name: str = "", seeds: "list[int] | range | None" = None, processes: int | None = None, threads: int = 1) -> Result:
    """Plays a task on held-out seeds, by default those of the benchmark. `threads` lets that many players
    think at once, for those who ask a server."""
    seeds = seeds if seeds is not None else range(FIRST_HELD_OUT, FIRST_HELD_OUT + EPISODES[task])
    began, ends, prints, characters = time.time(), [], [], 0
    with ThreadPoolExecutor(threads) as thinkers, Batch(task, min(AT_ONCE, len(seeds)), processes=processes, held_out=True) as worlds:
        think = thinkers.map if threads > 1 else map
        for start in range(0, len(seeds), AT_ONCE):
            some = seeds[start : start + AT_ONCE]
            steps = worlds.reset(some)
            players = [make(task, seed, step.text) for seed, step in zip(some, steps)]
            own = [hashlib.sha256(step.text.encode()) for step in steps]
            characters += sum(len(step.text) for step in steps)
            while not all(step.done for step in steps):
                calls = list(think(lambda pair: None if pair[1].done else pair[0].choose(pair[1].text), zip(players, steps)))
                steps = worlds.act(calls)
                for call, step, so_far in zip(calls, steps, own):
                    if call:
                        so_far.update(json.dumps([call, step.text, step.score], sort_keys=True).encode())
                        characters += len(step.text)
            ends += steps
            prints += [so_far.digest() for so_far in own]
    count = len(ends)
    mean = lambda values: math.fsum(values) / count
    score = mean(end.score for end in ends)
    spread = math.sqrt(math.fsum((end.score - score) ** 2 for end in ends) / max(count - 1, 1))
    parts = {key: mean(end.parts[key] for end in ends) for key in ends[0].parts if key not in ("calls", "seconds")}
    return Result(task, name, count, score, spread / math.sqrt(count), mean(end.parts["calls"] for end in ends), mean(end.parts["seconds"] for end in ends), characters / count / CHARACTERS_A_TOKEN, parts, hashlib.sha256(b"".join(prints)).hexdigest()[:12], [end.score for end in ends], time.time() - began)


def table(results: list[Result]) -> str:
    """As Markdown: one line for each player in each task."""
    lines = ["| task | player | episodes | score | won or level | calls | game time | tokens | print |", "|---|---|---:|---:|---:|---:|---:|---:|---|"]
    for r in results:
        far = f"{r.parts['won']:.0%}" if "won" in r.parts else f"level {r.parts['level']:.1f}"
        lines.append(f"| {r.task} | {r.player} | {r.episodes} | {r.score:.3f} ± {r.error:.3f} | {far} | {r.calls:.0f} | {r.seconds:.0f} s | {round(r.tokens, -2):.0f} | {r.print} |")
    return "\n".join(lines)


def _own(where: str) -> Make:
    module, _, name = where.partition(":")
    sys.path.insert(0, "")
    kind = getattr(importlib.import_module(module), name)
    return lambda task, seed, first: kind(first)


def main() -> None:
    ask = argparse.ArgumentParser(prog="python3 -m leyline_gym.bench", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("--task", action="append", choices=list(TASKS), help="only this task; may be given again")
    ask.add_argument("--player", action="append", metavar="MODULE:NAME", help="a player of your own instead of the three; may be given again")
    ask.add_argument("--cheats", action="store_true", help="players that don't do the task")
    ask.add_argument("--episodes", type=int, help="so many in each task, instead of the benchmark's own numbers")
    ask.add_argument("--processes", type=int, help="as many as there are cores, unless told otherwise")
    ask.add_argument("--threads", type=int, default=1, help="so many players may think at once")
    given = ask.parse_args()
    results = []
    for task in given.task or EPISODES:
        if given.cheats:
            players = {name: (lambda task, seed, first, kind=kind: kind(first)) for name, kind in CHEATS[task].items()}
        else:
            players = {where: _own(where) for where in given.player} if given.player else PLAYERS
        seeds = range(FIRST_HELD_OUT, FIRST_HELD_OUT + (given.episodes or EPISODES[task]))
        for name, make in players.items():
            results.append(measure(task, make, name, seeds, given.processes, given.threads))
            print(f"{task}, {name}: {results[-1].episodes / results[-1].took:.0f} episodes a second", file=sys.stderr)
    print(table(results))


if __name__ == "__main__":
    main()
