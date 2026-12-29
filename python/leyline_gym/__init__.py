"""Leyline as a place to train language models: text in, tool calls out.

    from leyline_gym import Duel
    env = Duel()
    print(env.reset(seed=7))
    print(env.attack("Tarantula"))
    print(env.done, env.score)

`Duel`, `Boss`, `Levels` and `ShortLevels` have the shape TRL's `environment_factory` asks for: no arguments
to make one, `reset` with the columns of the dataset, `get_reward` for the end, and every other public method a tool. `Batch` plays many episodes at once
over several processes, for a loop of one's own.
"""

from .batch import Batch, Step
from .env import TASKS, Boss, Duel, Env, EpisodeOver, Levels, ShortLevels, held_out, tool_schemas
from .program import Program, ProgramError
from .seeds import FIRST_HELD_OUT, is_held_out

__all__ = ["Batch", "Boss", "Duel", "Env", "EpisodeOver", "FIRST_HELD_OUT", "Levels", "Program", "ProgramError", "ShortLevels", "Step", "TASKS", "held_out", "is_held_out", "tool_schemas"]
