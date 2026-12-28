# A WrathBench run on a held clock

A trial, not an integration: how fast an eval goes when the game stands still while the model thinks.

The server runs with `LEYLINE_CLOCK=held`: no game time passes until someone posts `/advance`.
`held-clock.patch` is for a checkout of WrathBench at 327f06a0 (its `wrath-mcp` at the commit it
pins). With it, and `WRATHBENCH_HELD_CLOCK=1` in the runner's environment:

- In the sandbox that runs the model's code, `Date`, timers, `fetch` and the event stream follow the
  game's clock (`wrath-mcp/mcp/src/sandbox/held.ts`). When all of the code waits, the clock jumps to
  the next timer, or to the next thing that happens in the game if that is sooner.
- A model that sleeps (`yield`) lets the clock run for as long as it asked, or until something wakes it.
- The runner's own clock is the game's, so ninety minutes are ninety minutes of the game.
- While the model thinks nothing moves. On a real server its program would play on meanwhile.

WrathBench's own files are MIT; the patch carries lines of them.
