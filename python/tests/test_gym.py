"""Against the real program: PYTHONPATH=python python3 -m unittest discover -s python/tests"""

import random
import unittest

from leyline_gym import FIRST_HELD_OUT, Batch, Duel, EpisodeOver, ProgramError, held_out, tool_schemas
from leyline_gym.players import RandomPlayer, SimplePlayer

SEEDS = range(24)


def alone(seed: int) -> list:
    """One episode by itself: every text with its score."""
    env = Duel()
    text = env.reset(seed=seed)
    player, told = RandomPlayer(seed, text), [(text, env.score)]
    while not env.done:
        name, args = player.choose(text)
        text = getattr(env, name)(**args)
        told.append((text, env.score))
    env._close()
    return told


def together(seeds: list[int], processes: int) -> dict[int, list]:
    with Batch("duel", len(seeds), processes=processes) as worlds:
        steps = worlds.reset(seeds)
        players = [RandomPlayer(seed, step.text) for seed, step in zip(seeds, steps)]
        told = [[(step.text, step.score)] for step in steps]
        while not all(step.done for step in steps):
            was = steps
            steps = worlds.act([None if step.done else player.choose(step.text) for player, step in zip(players, steps)])
            for lines, before, step in zip(told, was, steps):
                if not before.done:
                    lines.append((step.text, step.score))
        return dict(zip(seeds, told))


class Gym(unittest.TestCase):
    def test_the_same_seed_and_calls_give_the_same_text_and_score(self):
        by_itself = {seed: alone(seed) for seed in SEEDS}
        mixed = list(SEEDS)
        random.Random(1).shuffle(mixed)
        self.assertEqual(by_itself, together(mixed, 1))
        self.assertEqual(by_itself, together(mixed, 3))
        self.assertEqual(by_itself[5], alone(5))

    def test_training_and_held_out_seeds_stay_apart(self):
        with self.assertRaises(ValueError):
            Duel().reset(seed=FIRST_HELD_OUT)
        with self.assertRaises(ValueError):
            held_out(Duel)().reset(seed=1)
        self.assertIn("Kill ", held_out(Duel)().reset(seed=FIRST_HELD_OUT))

    def test_the_end_of_an_episode_is_an_error_a_trainer_can_pass_on(self):
        env = Duel()
        with self.assertRaises(EpisodeOver):
            env.look()
        text = env.reset(seed=3, prompt="columns of the dataset are no concern of ours")
        player = SimplePlayer(text)
        while not env.done:
            name, args = player.choose(text)
            text = getattr(env, name)(**args)
        self.assertTrue(0.0 <= env.score <= 1.0)
        with self.assertRaises(EpisodeOver):
            env.look()
        env.reset(seed=4)
        self.assertFalse(env.done)

    def test_every_public_method_is_a_tool(self):
        tools = {tool["function"]["name"]: tool["function"] for tool in tool_schemas(Duel)}
        self.assertEqual(set(tools), {"look", "go", "attack", "cast", "wait", "stop"})
        self.assertEqual(tools["cast"]["parameters"]["required"], ["spell"])
        self.assertEqual(tools["wait"]["parameters"]["properties"]["seconds"]["type"], "number")

    def test_a_senseless_request_leaves_the_program_running(self):
        from leyline_gym.program import Program

        one = Program()
        with self.assertRaises(ProgramError):
            one.ask({"op": "new", "task": "chess", "seed": 1})
        self.assertIn("Kill ", one.ask({"op": "new", "task": "duel", "seed": 1})["text"])
        one.close()


if __name__ == "__main__":
    unittest.main()
