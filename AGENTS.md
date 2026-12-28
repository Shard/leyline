# Working on Leyline

- **Prove it against AzerothCore.** A ported rule lands with a comparison against AzerothCore's own code or a running server. Show that the comparison can fail: break the port on purpose once and see it notice.
- **Say what isn't covered.** Name the parts of a file that weren't ported, and the cases the data never reaches.
- **`engine/` stays independent.** It holds no code ported from AzerothCore and no game rules, and depends on no other package here. Ported code goes in its own package, with the source file named at the top.
- **Leave AzerothCore's AGPL files alone.** Check the header before porting: files marked AGPL are written from observed behaviour, or not yet.
- **Worlds are deterministic.** No wall clock, I/O, threads or globals in a world. Anything from outside is an `Input` with a game time. Never iterate an unordered container into world state.
- **No game data in git,** nor anything made from it: tiles, tables, text, captures.
- **Blood is pre-alpha.** Its version is pinned in `workspace.blood`, `tools/Dockerfile` and `tools/dev`; change them together. Isolate a suspected compiler bug to a small program and record it here.
- Run `tools/check` before a commit.
