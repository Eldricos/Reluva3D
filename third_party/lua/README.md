# Lua 4.0.1

The scripting language Lua, version 4.0.1 (2002), by Waldemar Celes,
Roberto Ierusalimschy and Luiz Henrique de Figueiredo at TeCGraf, PUC-Rio,
<https://www.lua.org/ftp/lua-4.0.1.tar.gz> (SHA-256
`df746e149cf6939e90009d2e540eee918d585b4d1bc6d68b19316a050d484d2a`), under
its own licence (see `LICENSE`), which allows its use in a program under the
GPL 3 so long as the notice stays with it and altered files are marked.

Included: its headers (`include/`), the language itself (`src/`, without the
test file `ltests.c`), and from its library (`lib/`) the base, string and
maths functions; not those that open files or look into running scripts.

**Altered**, and marked in the files, so that the compiled scripts games come
with, from 32-bit systems, load on 64-bit ones too: `src/lundump.c` reads the
sizes in one as 4 bytes, and `src/llimits.h` makes an instruction 4 bytes.
The other files are unchanged.

`CMakeLists.txt` is ours. It builds `reluva_lua` with `float` for a script's
numbers (`LUA_NUM_TYPE`, a setting of Lua's own), as the games' compiled
scripts have them, and with a `MAXSTACK` of 150, by which those build a long
list 37 items at a time. Lua 4 is kept rather than a later version because each
version's compiled scripts are its own.

Reluva uses it through `src/engines/zero/script/host.cpp`.
