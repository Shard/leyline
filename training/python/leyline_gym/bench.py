"""How fast the gym is, and what it costs.

    python3 -m leyline_gym.bench            measures, and compares with what was kept
    python3 -m leyline_gym.bench keep       measures, and keeps the result as what to compare with

First the scripted player plays each task on fixed seeds, and its calls are written down. Then the
program alone gets the same calls again, all episodes taking turns, so that no time of a player is in the
numbers. The digest is over every call, text and score: a change made for speed leaves it as it was, and
one that changes what is played doesn't. Instructions hardly depend on what else the machine does; times
do, and are only worth comparing on a quiet one. Results are in out/bench.
"""

import argparse
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import threading
import time
from collections.abc import Callable
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from .batch import Batch
from .players import simple
from .program import ROOT, command

#: How many episodes of each task, on the training seeds from 0 on.
EPISODES = {"duel": 400, "boss": 160, "levels": 10}
#: Memory is measured with so many worlds, each played for so many calls.
WORLDS, CALLS_EACH = (1, 100, 1000), 20
#: Resets are so cheap that it takes many to see them beside the loading of the tables.
ROUNDS = 8
PLACE = ROOT / "out" / "bench"


def play(task: str, count: int) -> tuple[list[list], dict]:
    """The calls of the scripted player by episode, and what came of them."""
    with Batch(task, count, processes=min(4, os.cpu_count() or 1)) as worlds:
        steps = worlds.reset(range(count))
        players = [simple(task, step.text) for step in steps]
        calls: list[list] = [[] for _ in steps]
        prints = [hashlib.sha256(step.text.encode()) for step in steps]
        while not all(step.done for step in steps):
            now = [None if step.done else player.choose(step.text) for player, step in zip(players, steps)]
            steps = worlds.act(now)
            for n, call in enumerate(now):
                if call:
                    calls[n].append(call)
                    prints[n].update(json.dumps([call, steps[n].text, steps[n].score], sort_keys=True).encode())
    return calls, {
        "episodes": count,
        "calls": sum(map(len, calls)),
        "game_seconds": round(sum(step.parts["seconds"] for step in steps), 1),
        "score": round(sum(step.score for step in steps) / count, 4),
        "digest": hashlib.sha256(b"".join(one.digest() for one in prints)).hexdigest()[:16],
    }


def _new(task: str, count: int, different: int) -> bytes:
    """So many new episodes. There are only so many `different` seeds; more of the same take as much room."""
    return _lines([{"op": "new", "task": task, "seed": n % different} for n in range(count)])


def _close(first: int, count: int) -> bytes:
    return _lines([{"op": "close", "id": first + n} for n in range(count)])


def _turns(first: int, calls: list[list], most: int | None = None) -> bytes:
    """The calls of the episodes from the id `first` on, one of each at a time."""
    longest = min(max(map(len, calls)), most or 1 << 30)
    return _lines([{"op": "call", "id": first + n, "tool": one[turn][0], "args": one[turn][1]} for turn in range(longest) for n, one in enumerate(calls) if turn < len(one)])


def _lines(requests: list[dict]) -> bytes:
    return b"".join(json.dumps(request).encode() + b"\n" for request in requests)


class _Runner:
    """A process that has loaded its tables, and is only then given work."""

    def __init__(self) -> None:
        self.process = subprocess.Popen(command(), stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        #: The id of its next episode.
        self.next = 1

    def give(self, lines: bytes) -> None:
        """Returns when all of it is answered. Reads and writes at once, or a full pipe would stop both."""
        writer = threading.Thread(target=lambda: (self.process.stdin.write(lines), self.process.stdin.flush()))
        writer.start()
        left = lines.count(b"\n")
        while left > 0:
            answer = os.read(self.process.stdout.fileno(), 1 << 16)
            if not answer:
                raise RuntimeError("the program ended in the middle")
            left -= answer.count(b"\n")
        writer.join()

    def begin(self, task: str, count: int, different: int) -> int:
        """New episodes; the id of the first."""
        self.give(_new(task, count, different))
        first, self.next = self.next, self.next + count
        return first

    def memory(self) -> float:
        """Megabytes in use, at most, until now; on a Mac just now, as it doesn't tell more."""
        if sys.platform == "darwin":
            return int(subprocess.check_output(["ps", "-o", "rss=", "-p", str(self.process.pid)])) / 1024
        status = Path(f"/proc/{self.process.pid}/status").read_text()
        return int(status.partition("VmHWM:")[2].split()[0]) / 1024

    def close(self) -> None:
        # At once: giving back all that room bit by bit takes a while.
        self.process.kill()
        self.process.stdin.close()
        self.process.stdout.close()
        self.process.wait()


def _all(jobs: "list[Callable[[], object]]") -> list:
    """All of them at the same time."""
    with ThreadPoolExecutor(len(jobs)) as hands:
        return [one.result() for one in [hands.submit(job) for job in jobs]]


def _instructions(lines: bytes) -> int | None:
    """What a whole run takes, from loading to the end, or None without `perf`."""
    with tempfile.NamedTemporaryFile() as count, tempfile.TemporaryFile() as given:
        given.write(lines)
        given.seek(0)
        try:
            done = subprocess.run(["perf", "stat", "-x,", "-e", "instructions:u", "-o", count.name, *command()], stdin=given, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except FileNotFoundError:
            return None
        found = [line for line in Path(count.name).read_text().splitlines() if "instructions" in line]
        return int(found[0].split(",")[0]) if done.returncode == 0 and found and found[0][0].isdigit() else None


def _memory(task: str, calls: list[list]) -> dict[str, int]:
    """By the number of worlds, each played a little."""
    one, used = _Runner(), {}
    for worlds in WORLDS:
        had = one.next - 1
        first = one.begin(task, worlds - had, len(calls))
        one.give(_turns(first, [calls[n % len(calls)] for n in range(worlds - had)], CALLS_EACH))
        used[str(worlds)] = round(one.memory())
    one.close()
    return used


def measure(task: str, processes: list[int], runners: list[_Runner]) -> dict:
    """Leaves the `runners`, as many as the most `processes`, with nothing in them."""
    calls, result = play(task, EPISODES[task])
    count = len(calls)
    # Characters are put together once and then copied, so only the second time tells what a reset takes.
    made = _new(task, count, count) + _close(1, count)
    more = b"".join(_new(task, count, count) + _close(1 + (n + 1) * count, count) for n in range(ROUNDS))
    runs = (made, made + more, made + _new(task, count, count) + _turns(count + 1, calls))
    # Neither of these minds what goes on beside it.
    result["memory_mb"], *counts = _all([lambda: _memory(task, calls), *(lambda lines=lines: _instructions(lines) for lines in runs)])
    if None not in counts:
        reset, episode = (counts[1] - counts[0]) // (count * ROUNDS), (counts[2] - counts[0]) // count
        result["instructions"] = {"reset": reset, "call": (episode - reset) * count // result["calls"], "episode": episode}
    _all([lambda one=one: one.give(_close(one.begin(task, count, count), count)) for one in runners])
    result["speed"] = {}
    for many in processes:
        some = runners[:many]
        began = time.perf_counter()
        firsts = _all([lambda one=one: one.begin(task, count, count) for one in some])
        result.setdefault("reset_ms", round(1000 * (time.perf_counter() - began) / count, 3))
        work = [_turns(first, calls) for first in firsts]
        began = time.perf_counter()
        _all([lambda one=one, lines=lines: one.give(lines) for one, lines in zip(some, work)])
        took = time.perf_counter() - began
        result["speed"][str(many)] = {"episodes": round(many * count / took, 1), "calls": round(many * result["calls"] / took), "times_real": round(many * result["game_seconds"] / took)}
        _all([lambda one=one, first=first: one.give(_close(first, count)) for one, first in zip(some, firsts)])
    return result


def _thousands(number: float) -> str:
    return f"{number / 1e6:,.1f} M" if number >= 1e6 else f"{number / 1e3:,.0f} k"


def _change(now: float, was: float) -> str:
    return f"{100 * (now / was - 1):+.1f}%"


def tell(results: dict[str, dict], kept: dict[str, dict]) -> bool:
    """Prints it all. False if something else was played than in what was kept."""
    same = True
    print("| task | episodes | calls | score | reset | instructions a reset | a call | an episode | " + " | ".join(f"{n:,} world{'s' * (n > 1)}" for n in WORLDS) + " | digest |")
    print("|---|" + "---:|" * (7 + len(WORLDS)) + "---|")
    for task, r in results.items():
        costs = r.get("instructions")
        print(f"| {task} | {r['episodes']} | {r['calls']:,} | {r['score']:.2f} | {r['reset_ms']:.2f} ms | " + " | ".join(_thousands(costs[k]) if costs else "?" for k in ("reset", "call", "episode")) + " | " + " | ".join(f"{r['memory_mb'][str(n)]:,.0f} MB" for n in WORLDS) + f" | {r['digest']} |")
    print("\n| task | processes | episodes a second | calls a second | game time to real time |\n|---|---:|---:|---:|---:|")
    for task, r in results.items():
        for many, s in r["speed"].items():
            print(f"| {task} | {many} | {s['episodes']:,.1f} | {s['calls']:,} | {s['times_real']:,} |")
    for task, r in results.items():
        if not (was := kept.get(task)):
            continue
        if was["digest"] != r["digest"]:
            same = False
            print(f"\n{task}: NOT what was kept: something else was played")
        else:
            print(f"\n{task}: the same as kept")
        if "instructions" in was and "instructions" in r:
            print("  instructions: " + ", ".join(f"{_change(r['instructions'][k], was['instructions'][k])} a{'n' * (k == 'episode')} {k}" for k in ("reset", "call", "episode")))
        print("  calls a second: " + ", ".join(f"{_change(s['calls'], was['speed'][n]['calls'])} with {n}" for n, s in r["speed"].items() if n in was["speed"]) + f"; memory of {WORLDS[-1]:,} worlds: {_change(r['memory_mb'][str(WORLDS[-1])], was['memory_mb'][str(WORLDS[-1])])}")
    return same


def main() -> int:
    ask = argparse.ArgumentParser(prog="python3 -m leyline_gym.bench", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("keep", nargs="?", choices=["keep"], help="keep the result")
    ask.add_argument("--task", action="append", choices=list(EPISODES), help="only this task; may be given again")
    cores = os.cpu_count() or 1
    ask.add_argument("--processes", type=lambda text: [int(n) for n in text.split(",")], default=sorted({1, min(4, cores), cores}), help="how many at the same time, by commas")
    ask.add_argument("--against", type=Path, default=PLACE / "kept.json", help="an earlier result")
    given = ask.parse_args()
    began = time.time()
    # They load at the same time, and serve all tasks.
    runners = [_Runner() for _ in range(max(given.processes))]
    results = {task: measure(task, given.processes, runners) for task in given.task or EPISODES}
    for one in runners:
        one.close()
    if not all("instructions" in r for r in results.values()):
        print("instructions can't be counted here: is `perf` installed?", file=sys.stderr)
    kept = json.loads(given.against.read_text()) if given.against.exists() and not given.keep else {}
    same = tell(results, kept)
    PLACE.mkdir(parents=True, exist_ok=True)
    (PLACE / "now.json").write_text(json.dumps(results, indent=1))
    if given.keep:
        file = PLACE / "kept.json"
        file.write_text(json.dumps({**(json.loads(file.read_text()) if file.exists() else {}), **results}, indent=1))
    print(f"\n{time.time() - began:.0f} s in all", file=sys.stderr)
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
