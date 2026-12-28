# Working on Leyline

- **Prove it against AzerothCore.** A ported rule lands with a comparison against AzerothCore's own code or a running server. Show that the comparison can fail: break the port on purpose once and see it notice.
- **Say what isn't covered.** Name the parts of a file that weren't ported, and the cases the data never reaches.
- **`engine/` stays independent.** It holds no code ported from AzerothCore and no game rules, and depends on no other package here. Ported code goes in its own package, with the source file named at the top.
- **Leave AzerothCore's AGPL files alone.** Check the header before porting: files marked AGPL are written from observed behaviour, or not yet.
- **Worlds are deterministic.** No wall clock, I/O, threads or globals in a world. Anything from outside is an `Input` with a game time. Never iterate an unordered container into world state.
- **Nothing a client sends may stop the server.** Blood ends the process when a sum overflows or an index is out of range. Widen or clamp numbers from a client before counting with them; `game/world_tests.blood` throws junk at every message.
- **The world never waits and never opens a file.** It lists what it lacks and the server fetches it between steps. Mods hear of things after they happened.
- **No game data in git,** nor anything made from it: tiles, tables, text, captures.
- **Blood is pre-alpha.** Its version is pinned in `workspace.blood`, `tools/Dockerfile` and `tools/dev`; change them together. Isolate a suspected compiler bug to a small program and record it here.
- **See it in a client.** After a change to what players see, try it with `tools/try`: a server and a windowless WrathPlus in five seconds, away from anyone's own game. Tests can't tell that a window stayed shut. `LEYLINE_TRY=3` picks another set of ports, so that several can run at once. In a fight WrathPlus's own agent strikes back by itself (`Combat.defend`), plays on once `Goals.on` was set, and its `Upkeep` sells, trains and shuts vendors' windows; `enter` turns all three off. An account holds ten characters: when a new one "was not made", empty `out/try-N/state`.
- Run `tools/check` before a commit.

## Blood 0.0.25, as learnt here

- A call that can fail in more than one way: `let x: Option<T> = try f()`. A bare `.None` or `.Some(x)` needs a type to go by: annotate the `let`.
- `w.players[i]` in a `let` is a view that borrows `w`. Copy plain numbers out before changing the world, or take the view again after. A binding from `is .Some(c)` is a copy: change it and put it back.
- A closure in the head of an `if` or `match` needs parentheses: `if v.any({ x => ... }) {`. One that captures can't be kept in a `let`.
- `priv` hides per file, but names must differ across a whole package, tests included. That is so for `priv fn T.f`; a plain `priv fn` or `priv const` can be used from the package's other files.
- A field's default may be a number, a list or a map, not a tuple. Give such a struct a function that makes an empty one.
- Building a long text by `"$text$more"` copies it each time. Write it out in pieces.
