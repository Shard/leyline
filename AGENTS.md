# Rules for working on Leyline

For people and AI agents. How to build and where things are: [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md).

- Run `tools/check` before you commit.
- **Compare with AzerothCore.** When you port a rule, add a test that compares it with AzerothCore's own code or a running server. Break your port on purpose once to see the test fail.
- **Say what you left out.** At the top of a ported file, name the AzerothCore source files and anything you didn't port.
- **Don't port AGPL files.** Check the header of an AzerothCore file first. If it says AGPL, don't use the code: work from observed behaviour, or skip it.
- **Never commit game data,** or anything made from it: maps, tables, game text, network captures.
- **Worlds must be deterministic.** No clock, files, network, threads or global variables in `src/game`. Anything from outside comes in as an `Input` with a game time. Never let the order of an unordered map or set affect the world.
- **Never block the world.** It doesn't open files: it lists what it needs, and the server loads that between steps. Mods hear about events after they happened.
- **A client must never be able to crash the server.** Blood exits on integer overflow and out-of-range indexes, so check or clamp every number that comes from a client. `src/game/world_tests.blood` sends junk to every message handler.
- **`src/engine` stays independent.** No AzerothCore code, no game rules, and no dependencies except `keep`.
- **Test visible changes in a real client.** `tools/try` starts a server and a WrathPlus client without a window. `LEYLINE_TRY=3` uses other ports, so several can run at once. Two things to know:
  - WrathPlus's own agent fights back, sells and trains by itself. `tools/try as` turns that off.
  - An account holds ten characters. If a new one "was not made", empty `out/try-N/state`.

## Blood 0.0.28

Blood is pre-alpha and its version is pinned in `workspace.blood`, `tools/Dockerfile` and `tools/dev`. Change all three together. `tools/dev` has it twice: for the container, and with checksums for building without one. If you suspect a compiler bug, reduce it to a small program and note it here.

- If a call can fail in more than one way, write the type: `let x: Option<T> = try f()`. A bare `.None` or `.Some(x)` also needs one.
- `let p = w.players[i]` borrows `w`. Copy the values you need before you change the world, or read it again afterwards. In `is .Some(c)`, `c` is a copy: change it and write it back.
- A closure in the condition of an `if` or `match` needs parentheses: `if v.any({ x => ... }) {`. A closure that captures variables can't be stored in a `let`.
- Names must be unique in a whole package, including its tests, even for `priv fn T.f`. A plain `priv fn` or `priv const` can be used from other files of the package.
- A field's default can be a number, list or map, but not a tuple. For those structs, write a function that returns an empty one.
- `"$text$more"` copies the whole string each time. Build long text in pieces.
