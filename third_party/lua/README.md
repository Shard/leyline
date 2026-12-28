Lua 5.1.5, from https://www.lua.org/ftp/lua-5.1.5.tar.gz (sha256 2640fc56a795f29d28ef15e13c34a47e223960b0240e8cb0a82d9b0738695333), under the MIT licence in `COPYRIGHT`.

Left out: `lua.c`, `luac.c`, `print.c`, `linit.c`, the io, os, debug and package libraries, and precompiled code (`ldump`, `lundump`, `lua_dump`, `string.dump`).

Changed, mostly marked "Leyline" in the source:

- C loops report their work through `leyline.h`, so an instruction budget covers patterns, long strings and comparisons too. Pattern matching has a depth limit.
- Tables and functions hash by creation order instead of address, and strings compare by bytes in any locale. The same calls lay out the same tables on every run.
- There are no weak tables, and a collection starts before garbage reaches the memory limit.
- `LUAL_BUFFERSIZE` is smaller, and text of 512 characters or more is never a number.
