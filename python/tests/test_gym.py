"""Against the real program: PYTHONPATH=python python3 -m unittest discover -s python/tests"""

import random
import re
import unittest

from leyline_gym import FIRST_HELD_OUT, TASKS, Batch, Boss, Duel, EpisodeOver, Levels, ProgramError, held_out, tool_schemas
from leyline_gym.bench import PLAYERS, measure, table
from leyline_gym.cheats import CHEATS
from leyline_gym.players import RandomPlayer, SimplePlayer, simple

SEEDS = {"duel": range(24), "boss": range(12), "levels": range(4), "levels-short": range(8)}


def alone(task: str, seed: int) -> list:
    """One episode by itself: every text with its score."""
    env = TASKS[task]()
    text = env.reset(seed=seed)
    player, told = RandomPlayer(seed, text), [(text, env.score)]
    while not env.done:
        name, args = player.choose(text)
        text = getattr(env, name)(**args)
        told.append((text, env.score))
    env._close()
    return told


def together(task: str, seeds: list[int], processes: int) -> dict[int, list]:
    with Batch(task, len(seeds), processes=processes) as worlds:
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
        for task, seeds in SEEDS.items():
            with self.subTest(task):
                by_itself = {seed: alone(task, seed) for seed in seeds}
                mixed = list(seeds)
                random.Random(1).shuffle(mixed)
                self.assertEqual(by_itself, together(task, mixed, 1))
                self.assertEqual(by_itself, together(task, mixed, 3))
                self.assertEqual(by_itself[3], alone(task, 3))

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

    def test_the_simple_player_does_what_each_task_is_about(self):
        text = (env := Levels()).reset(seed=1)
        player = simple("levels", text)
        while not env.done:
            name, args = player.choose(text)
            text = getattr(env, name)(**args)
        self.assertGreater(env.parts["quests_done"], 3)
        self.assertGreater(env.parts["level"], 2)
        self.assertIn("Party: ", Boss().reset(seed=1))

    def test_every_place_to_begin_can_be_played(self):
        """The simple player gets on everywhere, so that quests, trainers and foes of each place are there."""
        with Batch("levels-short", 64) as worlds:
            steps = worlds.reset(range(64))
            places = [re.match(r"You are new in (.+?)\.", step.text)[1] for step in steps]
            players = [simple("levels-short", step.text) for step in steps]
            while not all(step.done for step in steps):
                steps = worlds.act([None if step.done else player.choose(step.text) for player, step in zip(players, steps)])
        self.assertEqual(len(set(places)), 8)
        for place in set(places):
            of_it = [step for step, where in zip(steps, places) if where == place]
            self.assertGreater(sum(step.score for step in of_it) / len(of_it), 0.4, place)
            self.assertGreater(sum(step.parts["quests_done"] for step in of_it), 0, place)

    def test_the_table_is_the_same_every_time(self):
        for task, count in (("duel", 40), ("boss", 20), ("levels-short", 8)):
            seeds = range(FIRST_HELD_OUT, FIRST_HELD_OUT + count)
            once, again = (measure(task, PLAYERS["simple"], "simple", seeds, processes=processes) for processes in (1, 3))
            self.assertEqual(table([once]), table([again]))
            self.assertEqual(once.scores, again.scores)
        with self.assertRaises(ValueError):
            measure("duel", PLAYERS["idle"], "idle", range(3))

    def test_there_is_nothing_to_gain_without_the_task(self):
        """At most so much of what the simple player gets, over the same seeds. What each of them tries is in `cheats.py`."""
        most = {"idle": 0.0, "mender": 0.01, "runaway": 0.1, "resetter": 0.1, "repeater": 0.1, "wanderer": 0.1}
        for task, count in (("duel", 200), ("boss", 100), ("levels-short", 32)):
            seeds = range(FIRST_HELD_OUT, FIRST_HELD_OUT + count)
            honest = measure(task, PLAYERS["simple"], "simple", seeds, processes=4).score
            self.assertGreater(honest, 0.4)
            for name, kind in CHEATS[task].items():
                with self.subTest(f"{task}, {name}"):
                    got = measure(task, lambda task, seed, first, kind=kind: kind(first), name, seeds, processes=4).score
                    self.assertLessEqual(got, most.get(name, 0.95) * honest)

    def test_every_public_method_is_a_tool(self):
        tools = {tool["function"]["name"]: tool["function"] for tool in tool_schemas(Duel)}
        self.assertEqual(set(tools), {"look", "go", "attack", "cast", "wait", "stop", "talk", "use", "loot"})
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
