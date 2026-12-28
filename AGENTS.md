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
- **See it in a client.** After a change to what players see, log in with `tools/play agent` and look: tests can't tell that a window stayed shut.
- Run `tools/check` before a commit.
