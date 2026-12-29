"""Against the real program: PYTHONPATH=training/python python3 -m unittest discover -s training/python/tests"""

import contextlib
import io
import random
import unittest

from leyline_gym import FIRST_HELD_OUT, TASKS, Batch, Boss, Duel, EpisodeOver, Levels, ProgramError, bench, held_out, tool_schemas
from leyline_gym.players import IdlePlayer, RandomPlayer, SimplePlayer, simple

SEEDS = {"duel": range(24), "boss": range(12), "levels": range(4)}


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

    def test_the_way_to_level_3_is_shorter(self):
        ends = {}
        for level in (3, 5):
            text = (env := Levels()).reset(seed=2, level=level)
            self.assertIn(f"until you are level {level}.", text)
            player = simple("levels", text)
            while not env.done:
                name, args = player.choose(text)
                text = getattr(env, name)(**args)
            ends[level] = env
        self.assertEqual((ends[3].get_reward(), ends[3].parts["level"]), (1.0, 3))
        self.assertLess(ends[3].parts["calls"], ends[5].parts["calls"])
        with self.assertRaises(ProgramError):
            Levels().reset(seed=2, level=4)

    def test_who_does_nothing_in_the_party_gets_nothing(self):
        with Batch("boss", 60, processes=4) as worlds:
            steps = worlds.reset(range(60))
            while not all(step.done for step in steps):
                steps = worlds.act([None if step.done else IdlePlayer().choose(step.text) for step in steps])
        self.assertEqual({step.score for step in steps}, {0.0})

    def test_the_benchmark_tells_a_change_in_what_is_played(self):
        calls, once = bench.play("duel", 8)
        self.assertEqual((calls, once), bench.play("duel", 8))
        self.assertEqual(once["calls"], sum(map(len, calls)))
        now = {"duel": {**once, "reset_ms": 1, "speed": {}, "memory_mb": dict.fromkeys(map(str, bench.WORLDS), 1)}}
        with contextlib.redirect_stdout(io.StringIO()) as said:
            self.assertTrue(bench.tell(now, now))
            self.assertFalse(bench.tell(now, {"duel": {**now["duel"], "digest": "another"}}))
        self.assertIn("NOT what was kept", said.getvalue())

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
