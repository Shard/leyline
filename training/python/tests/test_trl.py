"""One round through TRL's own trainer, for whoever has it: it makes the environments, shows their tools
to the model, runs the calls and collects the rewards. A scripted player writes the model's answers, so
nothing is trained and nothing downloaded; the model is a stub of a few thousand random numbers.

    pip install trl && PYTHONPATH=training/python python3 -m unittest training/python/tests/test_trl.py
"""

import importlib.util
import json
import os
import re
import tempfile
import unittest

from leyline_gym import Boss, Duel
from leyline_gym.players import SimplePlayer


@unittest.skipUnless(importlib.util.find_spec("trl"), "TRL is not installed")
class Trl(unittest.TestCase):
    def test_a_round_of_episodes_through_the_trainer(self):
        os.environ["TRL_EXPERIMENTAL_SILENCE"] = "1"
        from pathlib import Path

        import trl
        from datasets import Dataset
        from tokenizers import Tokenizer, decoders, models, pre_tokenizers
        from transformers import PreTrainedTokenizerFast, Qwen3Config, Qwen3ForCausalLM

        # One token for each byte: enough to write anything.
        letters = {letter: n for n, letter in enumerate(sorted(pre_tokenizers.ByteLevel.alphabet()))}
        bytes_only = Tokenizer(models.BPE(vocab=letters, merges=[]))
        bytes_only.pre_tokenizer = pre_tokenizers.ByteLevel(add_prefix_space=False)
        bytes_only.decoder = decoders.ByteLevel()
        tokenizer = PreTrainedTokenizerFast(tokenizer_object=bytes_only, eos_token="<|im_end|>", pad_token="<|endoftext|>")
        tokenizer.add_tokens(["<|im_start|>"], special_tokens=True)
        tokenizer.chat_template = (Path(trl.__file__).parent / "chat_templates" / "qwen3.jinja").read_text()
        stub = Qwen3ForCausalLM(Qwen3Config(vocab_size=len(tokenizer), hidden_size=8, intermediate_size=8, num_hidden_layers=1, num_attention_heads=1, num_key_value_heads=1, head_dim=8, max_position_embeddings=1_000_000))

        class Scripted(trl.GRPOTrainer):
            """Lets the simple player write what the model would."""

            players: dict = {}

            def _generate_single_turn(self, prompt_ids, *rest, **more):
                answers = []
                for ids in prompt_ids:
                    text = tokenizer.decode(ids)
                    # The place in the batch isn't told, but no two episodes begin alike.
                    first = re.search(r"<\|im_start\|>user\n(.*?)<\|im_end\|>", text, re.S)[1]
                    told = re.findall(r"<tool_response>\n(.*?)\n</tool_response>", text, re.S)
                    player = self.players.setdefault(first, SimplePlayer(first))
                    if told and "The episode is over" in told[-1]:
                        words = "That was it."
                    else:
                        name, arguments = player.choose(told[-1] if told else first)
                        words = f"<tool_call>\n{json.dumps({'name': name, 'arguments': arguments})}\n</tool_call>"
                    answers.append(tokenizer(words + "<|im_end|>")["input_ids"])
                return answers, None, None

        with tempfile.TemporaryDirectory() as place:
            rows = Dataset.from_list([{"prompt": [{"role": "user", "content": ""}], "environment": name, "seed": seed} for name in ("duel", "boss") for seed in range(4)])
            settings = trl.GRPOConfig(output_dir=place, per_device_train_batch_size=8, num_generations=2, max_completion_length=200_000, max_tool_calling_iterations=100, report_to=[], use_cpu=True, bf16=False)
            trainer = Scripted(model=stub, args=settings, train_dataset=rows, processing_class=tokenizer, environment_factory={"duel": Duel, "boss": Boss})
            trainer._generate_and_score_completions(list(rows))

        self.assertEqual({tool.__name__ for tool in trainer.tools}, {"look", "go", "attack", "cast", "wait", "stop", "talk", "use", "loot"})
        self.assertEqual([type(env) for env in trainer.environments], [Duel] * 4 + [Boss] * 4)
        for env, row in zip(trainer.environments, rows):
            alone = type(env)()
            text = alone.reset(**row)
            player = SimplePlayer(text)
            while not alone.done:
                name, arguments = player.choose(text)
                text = getattr(alone, name)(**arguments)
            self.assertTrue(env.done)
            self.assertEqual((env.score, env.parts), (alone.score, alone.parts))
        # What it would log says the same: a reward for each of the two environments, and that no call failed.
        logged = trainer._metrics["train"]
        self.assertEqual(logged["tools/failure_frequency"][0], 0.0)
        for kind in (Duel, Boss):
            scores = [env.score for env in trainer.environments if type(env) is kind]
            self.assertAlmostEqual(logged[f"rewards/{kind.__name__}/mean"][0], sum(scores) / len(scores), places=5)


if __name__ == "__main__":
    unittest.main()
