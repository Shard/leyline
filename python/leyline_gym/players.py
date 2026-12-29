"""Two players that aren't models, for a floor and a yardstick. They see what a model sees: the text."""

import random
import re

Call = tuple[str, dict]


class RandomPlayer:
    """Any tool with any sensible argument."""

    def __init__(self, seed: int, first: str) -> None:
        self.dice = random.Random(seed)
        self.spells = [m[1] for m in re.finditer(r"^- ([^:\n]+): ", first, re.M)]
        self.names = [m[1] for m in re.finditer(r"^- (.+? #\d+), ", first, re.M)]
        self.here = tuple(int(v) for v in re.search(r" at \((-?\d+), (-?\d+)\)", first).groups())

    def choose(self, text: str) -> Call:
        dice = self.dice
        tool = dice.choice(["look", "go", "attack", "cast", "cast", "cast", "wait", "stop"])
        if tool == "go":
            point = f"{self.here[0] + dice.randint(-40, 40)}, {self.here[1] + dice.randint(-40, 40)}"
            return tool, {"to": dice.choice([*self.names, point])}
        if tool == "attack":
            return tool, {"target": dice.choice(self.names)}
        if tool == "cast":
            return tool, {"spell": dice.choice(self.spells)}
        if tool == "wait":
            return tool, {"seconds": dice.randint(1, 10)}
        return tool, {}


class SimplePlayer:
    """What anybody would do who has read the list of spells: first what helps, then whatever harms and is
    ready, healing below half, and the weapon when there is nothing else."""

    def __init__(self, first: str) -> None:
        self.spells = dict(m.groups() for m in re.finditer(r"^- ([^:\n]+(?:: Pain)?(?:: Shield)?): (.+)$", first, re.M))
        self.tried: set[str] = set()
        self.last = ""
        self.queued = False
        self.role = m[1] if (m := re.search(r"You are (?:its|there to do) (tank|healer|damage)", first)) else ""
        self.target = ""
        self.looked = False
        self.patience = 0
        self.renewed: dict[str, float] = {}

    def _lingers(self, name: str) -> bool:
        """Whether a spell does most of its harm over time, so that it is no use twice at once."""
        later = re.search(r"(\d+) damage over", self.spells[name])
        at_once = re.search(r"(?:to )?(\d+) damage(?! over)", self.spells[name])
        return later is not None and "roots" not in self.spells[name] and (at_once is None or int(later[1]) > int(at_once[1]))

    def choose(self, text: str) -> Call:
        mine, _, rest = text.partition("\nYou: ") if "\nYou: " in text else ("", "", text)
        state = rest.splitlines()
        me, foe = state[0], state[1] if len(state) > 1 else ""
        health, most = (int(v) for v in re.match(r"(\d+)/(\d+) health", me).groups())
        power = int(re.search(r"health, (\d+)/", me)[1])
        combo = int(m[1]) if (m := re.search(r"(\d) combo", me)) else 0
        away = int(m[1]) if (m := re.search(r"(\d+) yards? away", foe)) else 0
        # What was refused is left alone for one turn.
        refused = self.last if self.last and "You cast" not in mine and "next blow" not in mine and "You begin" not in mine else ""

        def ready(name: str) -> bool:
            cost = int(m[1]) if (m := re.search(r"(\d+) (?:mana|rage|energy)", self.spells[name])) else 0
            return name != refused and cost <= power and name not in me.partition("not ready:")[2]

        def use(name: str) -> Call:
            self.last = name
            return "cast", {"spell": name}

        if ", stunned" in me or ", out of control" in me:
            return "wait", {"seconds": 2}
        if self.role and (call := self._party(text, foe, ready, use)):
            return call
        helps = [n for n, does in self.spells.items() if re.search(r"\bhelps\b|\bheals\b|\babsorbs\b|hurts attackers", does)]
        if health * 2 < most:
            for name in helps:
                if re.search("heals|absorbs", self.spells[name]) and ready(name) and f"{name} " not in me.partition("on you:")[2]:
                    return use(name)
        for name in helps:
            if not re.search("heals|absorbs|uses up", self.spells[name]) and name not in self.tried and ready(name):
                self.tried.add(name)
                return use(name)
        far = [n for n, does in self.spells.items() if n not in helps and "yards" in does]
        near = [n for n in self.spells if n not in helps and n not in far]
        casts = any(re.search(r"s to cast|repeats", self.spells[n]) for n in far)
        if casts and away > 28:
            self.last = ""
            return "go", {"to": foe.partition(":")[0], "within": 26}
        # What goes on by itself comes first, then what is over at once.
        far.sort(key=lambda n: 0 if "repeats" in self.spells[n] else 1 if self._lingers(n) else 2)
        for name in far + (near if away <= 5 else []):
            does = self.spells[name]
            reach = int(m[1]) if (m := re.search(r"(?:up to|\d+ to) (\d+) yards", does)) else 5
            least = int(m[1]) if (m := re.search(r"(\d+) to \d+ yards", does)) else 0
            lasts = self._lingers(name) or "frightens" in does or "roots" in does or "slows" in does and "damage" not in does
            # What waits for the next blow, or only came to nothing, isn't asked for twice in a row.
            if "next blow" in does and self.queued:
                continue
            if lasts and name in foe or "uses up combo" in does and combo < 3 or "repeats" in does and name in self.tried:
                continue
            # Calling them back is for when they are after somebody else.
            if "makes it attack you" in does and ("fighting you" in foe or "fighting" not in foe):
                continue
            if least <= away <= reach and ready(name):
                self.tried.add(name)
                self.queued = self.queued or "next blow" in does
                return use(name)
        self.last, self.queued = "", False
        if "attack" not in self.tried and (not casts or away <= 5):
            self.tried.add("attack")
            return "attack", {}
        return "wait", {"seconds": 1.5}

    def _party(self, text: str, foe: str, ready, use) -> Call | None:
        """What belonging to a party adds: a healer heals, damage waits for the tank, and everybody looks for the next foe."""
        if self.looked:
            self.looked = False
            names = re.findall(r"^- (.+? #\d+), .*hostile(?!.*dead)", text, re.M)
            if names:
                self.tried.discard("attack")
                self.target = names[0]
                return "attack", {"target": names[0]}
        if self.role == "healer":
            now = float(re.search(r"^([\d.]+) of \d+ s", text, re.M)[1])
            party = re.search(r"^Party: (.*)\.$", text, re.M)[1]
            hurt = sorted((int(share), name) for name, share in re.findall(r"(\w+) (\d+)%", party))
            for name in ("Heal", "Lesser Heal"):
                if hurt and hurt[0][0] < 65 and name in self.spells and ready(name):
                    return "cast", {"spell": name, "target": hurt[0][1]}
            if hurt and hurt[0][0] < 90 and now - self.renewed.get(hurt[0][1], -99) > 14 and ready("Renew"):
                self.renewed[hurt[0][1]] = now
                return "cast", {"spell": "Renew", "target": hurt[0][1]}
            return "wait", {"seconds": 1.5}
        if ": dead" in foe or not foe.count("%") or foe.startswith("Party"):
            self.looked = True
            return "look", {}
        if self.role == "damage":
            # The tank gets a head start, and gets them back when they come over.
            if "fighting" not in foe or "fighting you" in foe:
                self.patience = 2
                return "wait", {"seconds": 2}
            if self.patience > 0:
                self.patience -= 1
                return "wait", {"seconds": 3}
        return None


class IdlePlayer:
    """Does nothing at all: what the task gives away for being there."""

    def choose(self, text: str) -> Call:
        return "wait", {"seconds": 30}
