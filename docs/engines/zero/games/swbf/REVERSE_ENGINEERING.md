# Star Wars Battlefront: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **The program is read only as it lies in its file.** It isn't unpacked,
  patched or run past its copy protection, and no copy with the
  protection removed is used.
- **The code of the modding community's tools and libraries isn't read,**
  whatever its licence.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the English 1.0 release's three CD images, and a
  folder installed from them ([files.md](formats/files.md)).
- **`Battlefront.exe`**, below.
- **Published:** the engine's name, from the modding community's pages,
  and the properties' names, from
  [the documentation of Battlefront II's mod tools](https://sites.google.com/site/swbf2modtoolsdocumentation),
  which Pandemic released with them and the community has added to.

### The program

`Battlefront.exe` (5,128,192 bytes, linked 29 August 2004 by Visual C++
.NET 2003's linker, 7.10; image base 0x400000) is wrapped by SecuROM
*(inferred)*:

| Section | Address | What |
|---|---|---|
| `.text` | 0x401000 | The game's code: 2.6 MB, readable |
| `.rdata`, `.data` | 0x685000, 0x6d3000 | Its data, readable |
| `.kmxjwk` | 0x1f25000 | The protection's, with the program's entry point (0x1fe3782); its first 384 KB is random-looking bytes |
| `.ipff` | 0x1fef000 | The protection's |

- **`.text` isn't encrypted.** Its entropy is ordinary code's, 6.1 to 6.7
  bits a byte in nearly every 64 KB, and it disassembles from its first
  function.
- **SecuROM** is told by the two sections with random names, and by its
  `CmdLineExt` shell library inside.
- **Some calls go through the protection:** about 250 through a table in
  `.ipff` (0x1ff8c08 on), and about 100 straight into the two sections.
  The counts are of a scan for call and jump bytes, which may take a few
  other bytes for them.
- **It imports** Direct3D 9, DirectSound, DirectInput 8, Winsock and Bink,
  and holds texts of Lua 4.0.1, zlib 1.1.4, the Independent JPEG Group's
  library and GameSpy's.

## Methods

- **The files** were read with throwaway Python: every `.lvl` and `.bnk`
  walked chunk by chunk, and the chunks inside those that hold others.
- **The hashed tags** were found by hashing likely words and comparing.
  FNV-1a was tried as a common 32-bit hash; `global` and `name` matched
  first, then the sound files' tags.
- **The properties' names** were found by hashing every word of the
  documentation, and parts of them. What was left was tried against
  combinations of the words in the names found. FNV-1a can be undone from
  the end: with a known ending taken off, several unknown names came to
  the same hash, so shared their beginning (`PCMax`, `AimFactorPosture`,
  `--`). `RoundsPerClip` was guessed from its values.
- **Models, animations and terrain** were worked out by making a guess
  and testing it over every file by numbers: boxes against vertices,
  neighbours' edges, turns of length 1, holes against what fills them. The
  data viewer's pictures then showed what was still wrong. Each page says
  which test settled what.
- **Drawing** was worked out from the program as it lies in its file. The
  settings' hashes, found in its code, lead to the parsers that read them,
  and where those keep the numbers leads to what draws with them. The
  shaders were read as Direct3D's documented bytecode, with throwaway
  Python, and the numbers they work with followed back to the program.
- **Effects, cameras and animations** were found the same way, from the
  hashes of their settings and the names in the program's data.
- **The menus** were worked out from the scripts, with a throwaway
  disassembler of Lua 4's bytecode, and from the functions they call: the
  program has a table of their names and code (0x6d4aa0). A missing or
  wrong one shows as an error in a script, so the menus were then walked
  by chance until none was left but the scripts' own.
- **The CDs' cabinets** were compared with the install by the names and
  sizes in `data1.hdr`, then by importing the game from them and comparing
  every file. The two groups setup installs were told from its own by
  their names and files.

## The tools

`reluva-tool help zero` lists the engine's commands
(`src/engines/zero/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool zero files <folder>` | lists every file, with its size |
| `reluva-tool zero verify <folder>` | checks the files as the launcher's Verify Game Files does |
| `reluva-tool zero chunks <file> [depth]` | lists a file's chunks, and those in them |
| `reluva-tool zero check <file or folder>` | reads every chunk, and counts them by kind |
| `reluva-tool zero properties <file or folder> [unnamed]` | lists the classes' properties, with their names, or those without one |
| `reluva-tool zero open <folder>` | opens every texture, font, text, model, animation, sky, effect and map, and lists what they name that isn't there |
| `reluva-tool zero battle <game folder> [mission] [team to help] [seed]` | fights a mission out between the computer's soldiers |
| `reluva-tool zero fight <install> [map] [class]` | puts each class of soldier on a map, moves it about, and uses its weapons on an enemy |
| `reluva-tool zero sounds <install>` | decodes every sample and stream, and looks up what the settings and maps name |
| `reluva-tool zero packs <file>` | lists a file's banks of sounds, streams and films |
| `reluva-tool zero extract <file> <pack> <item> <out>` | writes one of them out as WAV or Bink |
| `reluva-tool zero scripts <folder>` | reads every compiled script |
| `reluva-tool zero menus <folder> <save folder> [step ...]` | walks the menus without a window: clicks, keys, waits, or many by chance to find errors (its usage lists the steps) |
| `reluva-tool zero play <game folder> <save folder> [mission] [side] [team to help] [seed]` | plays a mission through the game's own screens without a window |
| `reluva-tool zero hash <name...>` | prints names' hashes |

## Working files not included

- The survey's scripts: what they did is above, and each page says what
  was counted.
