# Lua 5.4.9

The Lua language by R. Ierusalimschy, L. H. de Figueiredo and W. Celes,
<https://www.lua.org>, under the MIT licence (see `LICENSE`, from the end
of `lua.h`). From `lua-5.4.9.tar.gz` on <https://www.lua.org/ftp/>
(SHA-256 `2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6`,
as that page lists it): the core and the libraries Reluva lets mod
scripts use. Left out are the `lua` and `luac` programs and the
libraries a script must never have: `io`, `os`, `package` (`loadlib.c`)
and `debug`, and `linit.c`, which opens them all.

Two changes, both marked "Reluva":

- `luaconf.h`, at its end: a fixed hash seed, so a script walks a table
  in the same order on every run, and `luai_matchstep`, which calls the
  host's step function through the state's extra space.
- `lstrlib.c`: `match` calls `luai_matchstep` at each step. Pattern
  matching runs no Lua instructions, so the instruction limit would
  never see a pattern that backtracks for hours.

Reluva uses it through `src/common/content_script.cpp` (mod scripts, P6.8
in `docs/common/content-system.md`).
