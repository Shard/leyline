"""Which seeds are for training and which for measuring.

A seed decides everything about an episode. Those below `FIRST_HELD_OUT` are for training; those from
there on are held out, and an environment refuses them unless it was made for them. This is the only
place where the line is drawn.
"""

FIRST_HELD_OUT = 1_000_000_000


def is_held_out(seed: int) -> bool:
    return seed >= FIRST_HELD_OUT


def check(seed: int, held_out: bool) -> int:
    seed = int(seed)
    if seed < 0:
        raise ValueError("a seed is a whole number from 0")
    if is_held_out(seed) and not held_out:
        raise ValueError(f"seed {seed} is held out: training seeds are below {FIRST_HELD_OUT}")
    if held_out and not is_held_out(seed):
        raise ValueError(f"seed {seed} is a training seed: held-out ones begin at {FIRST_HELD_OUT}")
    return seed
