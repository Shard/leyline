"""Many episodes at once, over several processes."""

import os
from dataclasses import dataclass, field

from . import seeds
from .program import Program


@dataclass
class Step:
    """What an episode answered. `text` is for the model; `score` and `parts` aren't."""

    text: str
    done: bool
    score: float
    parts: dict[str, float] = field(default_factory=dict)


class Batch:
    """At most `size` episodes side by side. Processes work at the same time, so take about one for each core.

    with Batch("duel", 64) as worlds:
        steps = worlds.reset(range(64))
        while not all(step.done for step in steps):
            steps = worlds.act([None if step.done else choose(step.text) for step in steps])
    """

    def __init__(self, task: str, size: int, processes: int | None = None, held_out: bool = False) -> None:
        self.task, self.size, self.held_out = task, size, held_out
        self._programs = [Program() for _ in range(max(1, min(size, processes or os.cpu_count() or 1)))]
        self._ids: list[int] = []
        self.steps: list[Step] = []

    def reset(self, of: "list[int] | range", **more) -> list[Step]:
        """New episodes, one for each seed, in place of the ones before. `more` goes along with each request, such as `level=3`."""
        of = [seeds.check(seed, self.held_out) for seed in of]
        if len(of) > self.size:
            raise ValueError(f"there is room for {self.size} episodes, not {len(of)}")
        self._ask([{"op": "close", "id": number} for number in self._ids])
        answers = self._ask([{"op": "new", "task": self.task, "seed": seed, **more} for seed in of])
        self._ids = [answer["id"] for answer in answers]
        self.steps = [self._step(answer) for answer in answers]
        return self.steps

    def act(self, calls: "list[tuple[str, dict] | None]") -> list[Step]:
        """One tool call in each episode, as (name, arguments); None leaves an episode as it is."""
        if len(calls) != len(self.steps):
            raise ValueError(f"{len(self.steps)} episodes need as many calls, not {len(calls)}")
        answers = self._ask([None if call is None else {"op": "call", "id": number, "tool": call[0], "args": call[1]} for number, call in zip(self._ids, calls)])
        self.steps = [step if answer is None else self._step(answer) for step, answer in zip(self.steps, answers)]
        return self.steps

    def _step(self, answer: dict) -> Step:
        return Step(answer["text"], answer["done"], answer["score"], answer["parts"])

    def _ask(self, requests: "list[dict | None]") -> "list[dict | None]":
        """Episode n lives in process n % processes: all are asked before any is waited for."""
        answers: list[dict | None] = [None] * len(requests)
        shares = [[n for n in range(k, len(requests), len(self._programs)) if requests[n] is not None] for k in range(len(self._programs))]
        for one, share in zip(self._programs, shares):
            if share:
                one.send({"op": "many", "all": [requests[n] for n in share]})
        for one, share in zip(self._programs, shares):
            if share:
                for n, answer in zip(share, one.receive()["all"]):
                    if "error" in answer:
                        raise ValueError(answer["error"])
                    answers[n] = answer
        return answers

    def close(self) -> None:
        for one in self._programs:
            one.close()

    def __enter__(self) -> "Batch":
        return self

    def __exit__(self, *_) -> None:
        self.close()
