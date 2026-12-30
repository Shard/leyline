# What comes from others

Leyline as a whole is under the GNU General Public License, version 3 or later (`LICENSE`). These parts of it come from others, under their own terms.

## AzerothCore, GPL-2.0-or-later

Most of the game's rules are ported from [AzerothCore](https://github.com/azerothcore/azerothcore-wotlk) at commit `3cafaf4a588fd1f287678fdb37438fdedd1ed85c`. Each file that holds such rules names at its top the files they come from, and what was left out. They are under "version 2 of the License, or (at your option) any later version"; Leyline takes version 3 or later.

AzerothCore is the work of its contributors, and of those of the projects it grew out of: MaNGOS, ScriptDev2, TrinityCore and SunwellCore. Its [AUTHORS](https://github.com/azerothcore/azerothcore-wotlk/blob/master/AUTHORS) file and git history say who they are.

Some of AzerothCore's files are under the GNU Affero General Public License instead. Nothing here is ported from those. `tools/oracle` compiles pieces of AzerothCore's code from a source tree of your own, to compare against; that code isn't in this repository.

## wrath-mcp, MIT

`src/door/` speaks the protocol of [wrath-mcp](https://github.com/Shard/wrath-mcp)'s AzerothCore module, and parts of it are ported from there, as its files say.

> Copyright (c) 2026 Mark Beukers
>
> Copyright (c) 2026 Mark Beukers
>
> Permission is hereby granted, free of charge, to any person obtaining a copy
> of this software and associated documentation files (the "Software"), to deal
> in the Software without restriction, including without limitation the rights
> to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
> copies of the Software, and to permit persons to whom the Software is
> furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all
> copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
> IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
> FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
> AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
> LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
> OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
> SOFTWARE.

## Arm's optimized-routines, MIT

`src/sight/angle.blood` and `tests/oracle/turns.cpp` are made after `sincosf.h` of Arm's [optimized-routines](https://github.com/ARM-software/optimized-routines), which offers it under this licence or the Apache License 2.0 with the LLVM exception.

> Copyright (c) 1999-2022, Arm Limited.
>
> Permission is hereby granted, free of charge, to any person obtaining a copy
> of this software and associated documentation files (the "Software"), to deal
> in the Software without restriction, including without limitation the rights
> to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
> copies of the Software, and to permit persons to whom the Software is
> furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all
> copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
> IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
> FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
> AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
> LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
> OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
> SOFTWARE.

## In `third_party/`

| | From | Licence |
|---|---|---|
| `detour/` | [Recast Navigation](https://github.com/recastnavigation/recastnavigation)'s Detour, with TrinityCore's changes, exactly as AzerothCore has it | zlib: `detour/License.txt` |
| `lua/` | [Lua](https://www.lua.org) 5.1.5, changed as `lua/README.md` says | MIT: `lua/COPYRIGHT` |
| `bsqlite/`, `uint/` | Two packages of [Blood](https://blood-lang.org)'s own | MIT: the `LICENSE` in each |

## Test values

The expected values in `src/auth/srp_tests.blood` come from the public SRP6 vectors and from OpenSSL, by way of WrathPlus's tests (MIT or Apache-2.0).
