# Mysterious Journey II: plan

## Goal

The English North American release (Detalion, The Adventure Company,
2003, three CDs; sold in Europe as Schizm II: Chameleon), imported once
from its install folder or from its CDs without running its installer, and
played in Reluva's window with no CD: the logos, the menus, the opening,
all 27 worlds with their puzzles, films and conversations, saving and
loading, the ending and the credits.

### What the files show

From a first look at the three CDs' images and an installed folder. Each
fact moves to its own page, with its source, in phase 1.

- **The game runs on LithTech Jupiter,** Monolith's engine, whose logo it
  shows. `Lithtech.exe` (1,892,352 bytes, linked 30 October 2003) is the
  engine: client, server and renderer in one. `MJ2.exe` only starts it,
  with the list of archives to read.
- **The game itself is compiled code.** `CSHELL.DLL` (1.5 MB) is its
  screens and controls, and `OBJECT.LTO` (3 MB) its worlds' objects, with
  about 510 classes, 23 of them puzzles (`Puzzle_P01` to `Puzzle_P33`).
  Both are in `Game.rez`. There is no script to interpret.
- **Nothing is in the way of running it.** No program is packed or
  encrypted, and no copy protection or check for the CD was seen. The only
  MMX, SSE and 3DNow! code is chosen by CPUID, but for a few MMX
  instructions.
- **It uses public interfaces only:** Direct3D 8, DirectInput 8,
  DirectSound 8, the C and C++ runtimes and Ogg Vorbis's own libraries. It
  can play Bink movies, but none are there: its films are drawn by the
  engine.
- **The archives (`.rez`) are simple:** a text header, a tree of folders,
  and files stored as they are. A prototype reads all six. They hold
  1,873 textures (`.dtx`), 275 models and render styles (`.ltb`), 27
  worlds (`.dat`, version 85), 425 voices with 348 lip-sync files, 17 Ogg
  Vorbis tracks and 253 sounds (PCM, one of them IMA ADPCM).
- **The CDs hold one cabinet set,** Microsoft's format with LZX
  compression, each byte XORed with 0x8D: `Data.gip`, `Data.001` and
  `Data.002`. Decoded, its files are the installed ones, but for 121 bytes
  of `Game.rez` and 100 of `Worlds.rez`. Every one of those follows an
  `E8` byte 10 bytes before the end of a 32 KB block, where LZX's rule for
  x86 calls applies: the installed copy has the right ones. All three
  images' sectors match their checksums.

### What a trial showed

A throwaway program, not kept, ran the shipped `Lithtech.exe` in Reluva's
x86 emulator with the stand-ins there are and about 40 small ones added.

- **It plays its logos, its menu and its opening,** and each of the 27
  worlds starts and draws, with no crash in 45 seconds each. Reluva's
  Direct3D 8 had not been used by a game before.
- **The emulator is fast enough.** It ran 400 to 500 million instructions
  a second on a 2.3 GHz Xeon. Most worlds took 0.5 to 10 million a frame
  where they start: 40 frames a second or more, if drawing cost nothing
  *(inferred)*. The heaviest, Galeas Wrecks, took 15 million: 26 to 33.
- **Drawing on the processor isn't.** Ansala Village ran at 13 frames a
  second at 1024 by 768 on four cores, with 76% of the time spent filling
  triangles. Drawn on the GPU path, by Mesa's software Vulkan, a frame of
  it was the same to the pixel over 98% of the picture, with 74 pixels
  more than 8 levels of 255 apart. How fast a real GPU draws it hasn't
  been measured.
- **What was missing:** wide text, file searches and files by number in
  the C runtime, Visual C++'s old streams (the game's own `msvcirt.dll`
  ran in their place), glyphs from the game's own font
  (`GetGlyphOutline`), and more room for native functions than the usual
  4,096.
- **What was wrong:** characters are drawn without the blending of bones
  their vertices ask for, which the stand-in doesn't do; and the keyboard
  doesn't reach the game in a world (it asks DirectInput for a data format
  with no objects, and is refused). The mouse works in the menu. The sound
  wasn't listened to, and no puzzle or change of world was tried.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): the template (`cmake/NewEngine.cmake`,
   engine `lithtech`, "LithTech"), in the family layout with this game as
   `mj2`; the standard pages; the rows in the READMEs' tables; the facts
   above on their own pages; the build recognised by its files.
2. **Hosting:** `Lithtech.exe` run as shipped, by a command of
   `reluva-tool`, with the missing stand-ins written properly in
   `src/emulation/x86/`, tested and documented there. The keyboard and the
   bones' blending are mended here. Gate: a new game goes from the menu
   through the opening into the first world; the player walks, opens
   something, saves, quits and loads; and every world still starts.
3. **Drawing on the GPU:** what this game draws that the GPU path sends
   back to the processor: pixel shaders (one or two, in 23 of the worlds),
   cube textures (in 17) and blended vertices. Gate, measured at 1024 by
   768 on an ordinary computer with a GPU: 30 frames a second where each of
   the 27 worlds starts, and 60 in most.
4. **Playing in the launcher:** the window, mouse and keyboard, sound and
   music checked by ear, pausing, the options, and saves in the player's
   folder. Gate: an hour's play by a person from a new game.
5. **Import:** the installed folder, or the three CDs as discs, folders or
   images. The CDs need a reader of Microsoft cabinets with LZX and MSZIP,
   shared in `src/common/` with a page in `docs/common/`, and the `E8` rule
   above, whose exact limit is still to be found. Gate: the CDs alone give
   the installed files, byte for byte. *Verify Game Files* follows.
6. **Readers and the data viewer:** archives, textures, models, worlds,
   sounds, voices with their lip-sync, and text, with commands of
   `reluva-tool` that list, extract and check them all.
   Gate: every file of the six archives is read or listed as unknown.
7. **The whole game:** each world's puzzles, films and conversations, by a
   scripted route where one can be made. Anything the emulator does
   differently goes in `KNOWN_DIFFERENCES.md`.
8. **The launcher checklist and a playthrough:** every item of the
   [launcher checklist](../../../../launcher-integration.md#checklist); the
   basic engine test on made-up files; the game-files test (`RELUVA_MJ2`);
   a whole playthrough by a person, compared with the original.

The shared work (the stand-ins of phase 2, the drawing of phase 3 and the
cabinet reader of phase 5) can go in branches of its own (`common/...`)
first, if wanted. Phases 5 and 6 don't wait for 3 and 4.

### Risks

- **Speed on slow computers.** Without a GPU the game is too slow at its
  usual size, and slowness feeds itself: at 1.4 frames a second the
  Airfield's steam cost 380 million instructions a frame, against 9
  million at a steady 30. If a frame takes too long, the game's clock may
  have to be held back. The heaviest worlds may also need the engine's
  busiest functions replaced by native ones.
- **Pixel shaders and cube textures on the GPU** are new work in shared
  code that other games use. The processor's drawing stays as the
  reference to check them by.
- **The original has to be seen running,** on Windows, to know what is
  right: the water and glow effects, bump mapping, sound in space and the
  characters' lips above all. What can't be compared stays in
  `UNCONFIRMED.md`.
- **Other releases haven't been seen:** the European ones, and the digital
  one sold today, may have other programs and archives.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Host the shipped program, rather than reimplement the engine and the game | Its rules and puzzles are 4.5 MB of compiled code, not data. The trial reached every world with small additions. The game behaves as the original does, and the work goes into Direct3D 8, which other games can use |
| December 2026 | Keep the whole program hosted, rather than a native engine with only the game's two libraries emulated | That way would need the renderer, physics, animation and effects written anew behind LithTech's interfaces. It stays the fallback if phase 3's gate can't be met |
| December 2026 | One engine, `lithtech`, in the family layout, with this game as `mj2` | The engine is a general one, with other games on it. Schizm II would get its own id if its files differ. No other LithTech game has been checked yet |
| December 2026 | No LithTech or No One Lives Forever source code is read, nor anything written from it | Copies of it are public, but no owner's free licence for them was found, and No One Lives Forever's came under a restrictive one. [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) allows neither. Names come from the game's own files; formats from its bytes and its programs |
| December 2026 | Pages and tools by fans are used for facts only where they weren't made from that source code; where that isn't known, they aren't used | The same. Each page says which it used |
| December 2026 | The CDs' decoder follows Microsoft's published cabinet and LZX documents; cabextract and 7-Zip are used only as programs, to check output | Their code isn't needed, and both give the same wrong bytes at the ends of blocks |
