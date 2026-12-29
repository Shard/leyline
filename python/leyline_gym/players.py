"""Two players that aren't models, for a floor and a yardstick. They see what a model sees: the text."""

import random
import re

Call = tuple[str, dict]


def _spells(first: str) -> str:
    """The part of a look that lists the spells."""
    return re.split(r"^(?:In view|Your party|Nobody else)", first.partition("Your spells:")[2], flags=re.M)[0]


class RandomPlayer:
    """Any tool with any argument that makes some sense, from the names it was told last."""

    def __init__(self, seed: int, first: str) -> None:
        self.dice = random.Random(seed)
        self.long = "by quests" in first
        self.spells: list[str] = []
        self.names: list[str] = []
        self.offers: list[str] = []
        self.here = (0, 0)
        self._read(first)

    def _read(self, text: str) -> None:
        if spells := re.findall(r"^- ((?:\w+ Word: )?[^:\n]+): ", _spells(text), re.M):
            self.spells = spells
        if names := re.findall(r"^- (.+? #\d+)(?: \(.*?\))?, level", text, re.M):
            self.names = names
        if here := re.search(r"^You are a level .* at \((-?\d+), (-?\d+)\)", text, re.M):
            self.here = (int(here[1]), int(here[2]))
        self.offers = re.findall(r"^- (.+?): (?:done, can|a quest to take|a spell to learn)", text, re.M)

    def choose(self, text: str) -> Call:
        self._read(text)
        dice = self.dice
        tool = dice.choice(["look", "go", "attack", "cast", "cast", "cast", "wait", "stop"] + ["talk", "talk", "loot"] * self.long)
        if tool == "go":
            point = f"{self.here[0] + dice.randint(-40, 40)}, {self.here[1] + dice.randint(-40, 40)}"
            return tool, {"to": dice.choice([*self.names, point])}
        if tool in ("attack", "talk") and self.names:
            who = dice.choice(self.names)
            return tool, {"target": who} if tool == "attack" else {"to": who, "choose": dice.choice(self.offers or [""])}
        if tool == "cast" and self.spells:
            return tool, {"spell": dice.choice(self.spells)}
        if tool == "wait":
            return tool, {"seconds": dice.randint(1, 10)}
        return tool if tool in ("look", "stop", "loot") else "look", {}


class SimplePlayer:
    """What anybody would do who has read the list of spells: first what helps, then whatever harms and is
    ready, healing below half, and the weapon when there is nothing else."""

    def __init__(self, first: str) -> None:
        self.spells = dict(m.groups() for m in re.finditer(r"^- ((?:\w+ Word: )?[^:\n]+): (.+)$", _spells(first), re.M))
        self.tried: set[str] = set()
        self.last = ""
        self.queued = False
        self.started = 6
        self.pause = 1.5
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
        helps = [n for n, does in self.spells.items() if re.search(r"on yourself|on you or a friend|on your whole party", does)]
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
        return "wait", {"seconds": self.pause}

    def _party(self, text: str, foe: str, ready, use) -> Call | None:
        """What belonging to a party adds: a healer heals, damage waits for the tank, and everybody looks for the next foe."""
        if self.looked:
            self.looked = False
            names = re.findall(r"^- (.+? #\d+)(?: \(.*?\))?, .*hostile(?!.*dead)", text, re.M)
            if names:
                self.tried.discard("attack")
                self.target = names[0]
                return "attack", {"target": names[0]}
            return "wait", {"seconds": 1}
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


class QuestPlayer:
    """For the long task: hands in and takes whatever is marked, goes where the map says, and kills what
    the quests ask for, one at a time. Fights as `SimplePlayer` does."""

    def __init__(self, first: str) -> None:
        self.seen = first
        self.queue: list[Call] = []
        self.fighter: SimplePlayer | None = None
        self.shunned: dict[str, int] = {}
        self.calls = 0
        self.last: Call = ("look", {})
        self.full = False
        self.merchant: tuple[str, str] | None = None
        self.used: dict[str, int] = {}

    def choose(self, text: str) -> Call:
        self.calls += 1
        self.last = self._choose(text)
        return self.last

    def _choose(self, text: str) -> Call:
        state = text.partition("\nYou: ")[2] or text.partition("You: ")[2]
        foe = next((line for line in state.splitlines()[1:2] if "#" in line), "")
        health, most = (int(v) for v in re.match(r"(\d+)/(\d+) health", state).groups())
        if "comes for you" in text and (m := re.search(r"^(.+? #\d+) comes for you", text, re.M)) and "fighting you" not in foe:
            self.queue = []
            self.fighter = SimplePlayer(self.seen)
            return "attack", {"target": m[1]}
        if self.fighter:
            if "fighting you" in foe or self.fighter.started > 0 and "outside the area" not in text and "no way" not in text and ": dead" not in foe and "going back" not in foe and "You died" not in text:
                self.fighter.started -= 1
                return self.fighter.choose(text)
            self.fighter = None
            self.queue = [("loot", {})] if ": dead" in foe else []
        if self.last[0] == "look":
            # What the spells do is only told when there are new ones.
            if "Your spells:" in text:
                self.seen = text
            self.queue = self._plan(text, health / most)
        elif self.last[0] == "talk" and "choose one by its name" in text:
            who = self.last[1]["to"]
            chosen = [m[1] for m in re.finditer(r"^- (.+?): (?:done, can|a quest to take|a spell to learn)", text, re.M)]
            self.queue = [("talk", {"to": who, "choose": title}) for title in chosen] + self.queue
        elif self.last[0] == "talk" and (m := re.search(r'Choose "(.+?)", or another', text)):
            self.queue.insert(0, ("talk", {"to": self.last[1]["to"], "choose": m[1]}))
        elif self.last[0] in ("go", "talk") and "still on your way" in text:
            self.queue.insert(0, self.last)
        elif "no way" in text or "outside the area" in text or "can't get nearer" in text or "can't attack" in text:
            self.shunned[str(self.last[1].get("target", self.last[1].get("to")))] = self.calls
        if "bags are full" in text:
            self.full = True
        if not self.queue:
            return "look", {}
        call = self.queue.pop(0)
        if call[0] == "attack":
            self.fighter = SimplePlayer(self.seen)
            self.fighter.started = 6
            self.fighter.pause = 10
            self.fighter.tried.add("attack")
        return call

    def _plan(self, text: str, whole: float) -> list[Call]:
        here = tuple(int(v) for v in re.search(r" at \((-?\d+), (-?\d+)\)", text).groups())
        level = int(re.search(r"You are a level (\d+)", text)[1])
        rows = re.findall(r"^- (.+? #\d+)(?: \(.*?\))?, level (\d+) \w+(.*?), at \((-?\d+), (-?\d+)\), (\d+) yards? away(.*)$", text, re.M)
        if merchant := re.search(r"([^,:]+? #\d+) \([^)]*merchant\)", text):
            self.merchant = merchant[1].strip(), f"{here[0]}, {here[1]}"
        if self.full and self.merchant:
            if merchant:
                self.full = False
                return [("talk", {"to": self.merchant[0], "choose": "sell"})]
            return [("go", {"to": self.merchant[1]})]
        if whole < 0.6:
            return [("wait", {"seconds": 15})]
        for name, _, _, _, _, _, rest in rows:
            if "quest" in rest and not self._shuns(name):
                self.shunned[name] = self.calls
                return [("talk", {"to": name})]
        for name, point in re.findall(r"^- (.+?), a thing you can use.*? at (\(.+?\))", text, re.M):
            # Some can be used again and again, to no end.
            if (self.used.get(name + point, 0)) < 2:
                self.used[name + point] = self.used.get(name + point, 0) + 1
                return [("use", {"what": name})]
        quests = re.findall(r"^- (.+?): (.+?)(?:, marked on your map around| at) \((-?\d+), (-?\d+)\)(?!, outside)", text.partition("Your quests:")[2], re.M)
        wanted = " ".join(what for _, what, _, _ in quests if "done" not in what)
        foes = [(int(far), name) for name, foe_level, mood, _, _, far, rest in rows if ("neutral" in mood or "hostile" in mood) and "dead" not in rest and int(foe_level) <= level + 2 and not self._shuns(name)]
        asked = [foe for foe in foes if re.sub(r" #\d+", "", foe[1]) in wanted]
        if asked and min(asked)[0] < 60:
            return [("attack", {"target": min(asked)[1]})]
        places = sorted((abs(int(x) - here[0]) + abs(int(y) - here[1]), "done" not in what, f"{x}, {y}") for _, what, x, y in quests if not self._shuns(f"{x}, {y}"))
        places.sort(key=lambda p: p[1])
        for far, open_still, point in places:
            # Whatever a quest wants from there, somebody there has it.
            if far <= 60 and open_still and foes:
                return [("attack", {"target": min(foes)[1]})]
            if far > 25:
                return [("go", {"to": point, "within": 15})]
            self.shunned[point] = self.calls
        if foes:
            return [("attack", {"target": min(foes)[1]})]
        return [("go", {"to": f"{here[0] + random.Random(self.calls).randint(-60, 60)}, {here[1] + random.Random(-self.calls).randint(-60, 60)}"})]

    def _shuns(self, name: str) -> bool:
        return self.calls - self.shunned.get(name, -99) < 12


def simple(task: str, first: str):
    """The simple player for a task."""
    return QuestPlayer(first) if task.startswith("levels") else SimplePlayer(first)


class IdlePlayer:
    """Does nothing at all: what the task gives away for being there."""

    def choose(self, text: str) -> Call:
        return "wait", {"seconds": 30}
