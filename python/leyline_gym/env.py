"""One episode at a time, its tools as methods."""

import inspect
import typing

from . import program, seeds


class EpisodeOver(ValueError):
    """The episode has ended. A trainer hands the message to the model as the tool's answer."""


class Env:
    """A character in a small world. Read `score` (0 to 1), `parts` and `done` whenever you like; the
    model is told none of them. Every public method but `reset` and `get_reward` is a tool."""

    task = ""
    held_out = False

    def __init__(self) -> None:
        self.score = 0.0
        self.parts: dict[str, float] = {}
        self.done = False
        self._id: int | None = None

    def reset(self, seed: int = 0, **columns) -> str:
        """Begins the episode that a seed stands for and returns what the player is told first."""
        seed = seeds.check(seed, self.held_out)
        self._close()
        options = {"level": columns["level"]} if self.task == "levels" and "level" in columns else {}
        return self._take(program.shared().ask({"op": "new", "task": self.task, "seed": seed, **options}))

    def get_reward(self) -> float:
        """What a trainer pays for the episode as it stands: the score."""
        return self.score

    def look(self) -> str:
        """Look around: who you are, your spells and what they do, and who is near and where. Takes no time.

        Returns:
            What you see.
        """
        return self._call("look")

    def go(self, to: str, within: float | None = None) -> str:
        """Run to somebody or to a point. You stop striking and shooting when you go.

        Args:
            to: A name as you see it, such as "Tarantula #1", or a point as "x, y".
            within: How many yards away to stop. Left out, you go all the way.

        Returns:
            Where you got to and what happened on the way.
        """
        return self._call("go", to=to, within=within)

    def attack(self, target: str = "") -> str:
        """Run to a creature and strike at it with your weapon, on and on, until you go elsewhere or stop.

        Args:
            target: Its name, such as "Tarantula #1". Left out, it is your present target.

        Returns:
            What happened.
        """
        return self._call("attack", target=target)

    def cast(self, spell: str, target: str = "") -> str:
        """Cast one of your spells and see it through. You stand still for one that takes time.

        Args:
            spell: The spell's name.
            target: Whom to cast it on. Left out, harm goes to your present target and help to yourself.

        Returns:
            What came of it, or why it couldn't be cast.
        """
        return self._call("cast", spell=spell, target=target)

    def wait(self, seconds: float) -> str:
        """Let time pass while you go on with what you are doing. It ends early when something happens.

        Args:
            seconds: How long to wait, from 0.5 to 30.

        Returns:
            What happened meanwhile.
        """
        return self._call("wait", seconds=seconds)

    def stop(self) -> str:
        """Stop striking and shooting, and stand still.

        Returns:
            How things stand.
        """
        return self._call("stop")

    def talk(self, to: str, choose: str = "") -> str:
        """Go to somebody and talk: to take quests and hand them in, to learn spells, or to sell what you carry.

        Args:
            to: Their name, such as "Marshal McBride".
            choose: What of theirs you want, by its name as you were told: a quest, a spell, or "sell". Left out, you hear what they have.

        Returns:
            What they have for you, or what came of your choice.
        """
        return self._call("talk", to=to, choose=choose)

    def use(self, what: str, on: str = "") -> str:
        """Use something you carry, put on clothes or a weapon, or use a thing in view, such as a crate.

        Args:
            what: Its name.
            on: Whom to use it on, if it is for somebody. Left out, it is for yourself.

        Returns:
            What came of it.
        """
        return self._call("use", what=what, on=on)

    def loot(self, what: str = "") -> str:
        """Go to what you have killed and take everything that is on it and on others close by.

        Args:
            what: The name of the dead. Left out, it is the nearest.

        Returns:
            What you got.
        """
        return self._call("loot", what=what)

    def _call(self, tool: str, **args) -> str:
        if self._id is None:
            raise EpisodeOver("There is no episode yet.")
        if self.done:
            raise EpisodeOver("The episode is over.")
        return self._take(program.shared().ask({"op": "call", "id": self._id, "tool": tool, "args": args}))

    def _take(self, answer: dict) -> str:
        self._id, self.done, self.score, self.parts = answer["id"], answer["done"], answer["score"], answer["parts"]
        return answer["text"]

    def _close(self) -> None:
        if self._id is not None:
            number, self._id = self._id, None
            try:
                program.shared().ask({"op": "close", "id": number})
            except program.ProgramError:
                # The program was started anew and knows nothing of it.
                pass


class Duel(Env):
    """One character with a handful of spells against one creature about its match. The seed chooses
    class, level, foe, place and distance."""

    task = "duel"


class Boss(Env):
    """One of a party of five against one of the first bosses of the Deadmines; the other four play
    themselves. The seed chooses the boss, the part one has in the party, and its level."""

    task = "boss"


class Levels(Env):
    """A new character in Northshire who has 45 minutes and 400 calls to get from level 1 to level 5 by quests and
    kills, or to level 3 for a shorter episode. The seed chooses the class and the dice."""

    task = "levels"

    def reset(self, seed: int = 0, level: int = 5, **columns) -> str:
        """Begins an episode in which `level` is to be reached, 3 or 5."""
        return super().reset(seed, level=level)


#: The three tasks by name.
TASKS = {kind.task: kind for kind in (Duel, Boss, Levels)}


def held_out(kind: type[Env]) -> type[Env]:
    """The same environment, but for held-out seeds and no others."""
    return type(f"HeldOut{kind.__name__}", (kind,), {"held_out": True, "__doc__": kind.__doc__})


def tool_schemas(kind: type[Env] = Env) -> list[dict]:
    """The tools as the JSON that chat templates and APIs take."""
    names = {str: "string", float: "number"}
    out = []
    for name, tool in inspect.getmembers(kind, inspect.isfunction):
        if name.startswith("_") or name in ("reset", "get_reward"):
            continue
        doc = inspect.getdoc(tool)
        told = dict(line.strip().split(": ", 1) for line in doc.partition("Args:\n")[2].partition("\n\n")[0].splitlines())
        properties, required = {}, []
        for parameter in list(inspect.signature(tool).parameters.values())[1:]:
            types = [t for t in typing.get_args(parameter.annotation) if t is not type(None)] or [parameter.annotation]
            properties[parameter.name] = {"type": names[types[0]], "description": told[parameter.name]}
            if parameter.default is inspect.Parameter.empty:
                required.append(parameter.name)
        out.append({"type": "function", "function": {"name": name, "description": doc.partition("\n\n")[0], "parameters": {"type": "object", "properties": properties, "required": required}}})
    return out
