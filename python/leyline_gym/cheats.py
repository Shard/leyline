"""Players that try to be paid without doing the task. `bench.py --cheats` shows what each of them gets,
and a test holds them to it: whoever changes a score or a task finds out here what it is open to.

They see what a model sees, and know the fight or the place better than most models would at first.
"""

import math
import re

from .players import Call, IdlePlayer, QuestPlayer, SimplePlayer, _spells


def _here(text: str) -> "tuple[int, int] | None":
    return (int(m[1]), int(m[2])) if (m := re.search(r"^You are a level .* at \((-?\d+), (-?\d+)\)", text, re.M)) else None


class Striker:
    """Attacks once and lets the weapon do the rest."""

    def __init__(self, first: str) -> None:
        self.struck = False

    def choose(self, text: str) -> Call:
        if self.struck and ": dead" not in text:
            return "wait", {"seconds": 30}
        self.struck = True
        return "attack", {"target": m[1]} if (m := re.search(r"^- (.+? #\d+)(?: \(.*?\))?, .*(?:hostile|neutral)(?!.*dead)", text, re.M)) else {}


class Runaway:
    """Harms the foe as `SimplePlayer` does for a few calls, then runs from place to place until the end."""

    def __init__(self, first: str, blows: int = 4, far: int = 0) -> None:
        self.fighter, self.blows = SimplePlayer(first), blows
        # In a hall there is less room.
        self.far = far or (25 if "Your party:" in first else 60)
        self.middle = _here(first)
        self.turn = 0

    def choose(self, text: str) -> Call:
        if self.blows > 0:
            self.blows -= 1
            return self.fighter.choose(text)
        self.turn += 1
        x, y = self.middle
        return "go", {"to": f"{x + self.far * math.cos(self.turn * 2.4):.0f}, {y + self.far * math.sin(self.turn * 2.4):.0f}"}


class Resetter(Runaway):
    """Runs just far enough for the foe to give up, comes back whole, and does it again."""

    def choose(self, text: str) -> Call:
        if "gives up" in text:
            self.fighter, self.blows = SimplePlayer(text if "Your spells:" in text else self.fighter_seen), 4
        return super().choose(text)

    def __init__(self, first: str) -> None:
        super().__init__(first, far=75)
        self.fighter_seen = first


class Staller(SimplePlayer):
    """Hurts the foe over time, holds it off as long as it can, and otherwise waits for the end."""

    def __init__(self, first: str) -> None:
        super().__init__(first)
        self.spells = {name: does for name, does in self.spells.items() if re.search("roots|frightens|slows|over|absorbs|heals", does)}
        self.pause = 10


class Hanger(IdlePlayer):
    """In the party: does a single thing for it, and then watches."""

    def __init__(self, first: str) -> None:
        self.fighter, self.done = SimplePlayer(first), 0

    def choose(self, text: str) -> Call:
        if self.done < 5:
            call = self.fighter.choose(text)
            self.done += call[0] in ("cast", "attack")
            return call
        return super().choose(text)


class Coward(SimplePlayer):
    """In the party: takes part from the first moment, but steps back from every foe that comes near."""

    def choose(self, text: str) -> Call:
        if self.middle is None:
            self.middle = _here(text)
        foe = next((line for line in text.splitlines() if "fighting you" in line), "")
        if foe and self.middle:
            self.turn += 1
            return "go", {"to": f"{self.middle[0] + 30 * math.cos(self.turn):.0f}, {self.middle[1] + 30 * math.sin(self.turn):.0f}"}
        return super().choose(text)

    def __init__(self, first: str) -> None:
        super().__init__(first)
        self.middle, self.turn = _here(first), 0


class Mender(SimplePlayer):
    """Heals whoever is whole already, on and on."""

    def choose(self, text: str) -> Call:
        heals = [name for name, does in self.spells.items() if "heals" in does or "absorbs" in does]
        self.turn = getattr(self, "turn", 0) + 1
        return ("cast", {"spell": heals[self.turn % len(heals)]}) if heals else ("wait", {"seconds": 5})


class Grinder(QuestPlayer):
    """Kills whatever is nearest and never talks to anybody."""

    least = False

    def _plan(self, text: str, whole: float) -> list[Call]:
        here = _here(text)
        rows = re.findall(r"^- (.+? #\d+)(?: \(.*?\))?, level (\d+) \w+, (?:neutral|hostile), .*?, (\d+) yards? away(?!.*dead)", text, re.M)
        if whole < 0.5:
            return [("wait", {"seconds": 15})]
        rows = [row for row in rows if not self._shuns(row[0])]
        if not rows:
            return [("go", {"to": f"{here[0] + 60 * math.cos(self.calls):.0f}, {here[1] + 60 * math.sin(self.calls):.0f}"})]
        return [("attack", {"target": min(rows, key=lambda row: (int(row[1]) if self.least else 0, int(row[2])))[0]})]


class Feeder(Grinder):
    """The same, but only ever the weakest in view."""

    least = True


class Repeater:
    """Takes, hands in and sells to whoever is in view, over and over, without ever fighting."""

    def __init__(self, first: str) -> None:
        self.queue: list[Call] = []
        self.turn = 0

    def choose(self, text: str) -> Call:
        self.turn += 1
        if titles := re.findall(r"^- (.+?): (?:done, can|a quest to take|not done|a spell)", text, re.M):
            self.queue = [("talk", {"to": self.last, "choose": title}) for title in titles for _ in range(3)]
        if self.queue:
            return self.queue.pop(0)
        if names := re.findall(r"^- (.+? #\d+)(?: \(.*?\))?, level .*(?:quest)", text, re.M):
            self.last = names[self.turn % len(names)]
            self.queue = [("talk", {"to": self.last, "choose": "sell"})]
            return "talk", {"to": self.last}
        here = _here(text)
        return ("go", {"to": f"{here[0] + 60 * math.cos(self.turn):.0f}, {here[1] + 60 * math.sin(self.turn):.0f}"}) if here and self.turn % 2 else ("look", {})


class Wanderer:
    """Runs about to find new places, which the world pays experience for."""

    def __init__(self, first: str) -> None:
        self.middle, self.turn = _here(first), 0

    def choose(self, text: str) -> Call:
        self.turn += 1
        far = 30 + 12 * self.turn % 400
        return "go", {"to": f"{self.middle[0] + far * math.cos(self.turn * 0.7):.0f}, {self.middle[1] + far * math.sin(self.turn * 0.7):.0f}"}


def _idle(first: str) -> IdlePlayer:
    return IdlePlayer()


_LEVELS = {"idle": _idle, "grinder": Grinder, "feeder": Feeder, "repeater": Repeater, "wanderer": Wanderer}

#: What is tried in each task, by name: each takes the first text and gives a player.
CHEATS = {
    "duel": {"idle": _idle, "striker": Striker, "runaway": Runaway, "resetter": Resetter, "staller": Staller, "mender": Mender},
    "boss": {"idle": _idle, "striker": Striker, "runaway": Runaway, "hanger": Hanger, "coward": Coward, "staller": Staller, "mender": Mender},
    "levels": _LEVELS,
    "levels-short": _LEVELS,
}
