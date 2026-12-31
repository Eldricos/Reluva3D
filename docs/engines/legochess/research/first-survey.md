# LEGO Chess: the first survey (working note)

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

A working note from December 2026: the first look at the CD, an install
and the program, and a trial of the program in Reluva's x86 emulator,
before any of the engine was written. Facts move to `formats/` and
`systems/` pages as they're worked out there. Marks: **seen**, **code**,
**guess**, **published**.

## The copy studied

An image of the English CD and an install made from it. The install's
three `.res` files are byte for byte the CD's. The hash of the start is
detection's (MD5 of the first 5000 bytes):

| File | MD5 of the start | MD5 of the whole | Size |
|---|---|---|---|
| `Lego Chess.exe` | `a7fa86af344e1ede0cc0d4b8c997f5a0` | `23b4e384dbee9d4d94770d475cb0184b` | 542,208 |
| `KLIB_Software_PlugIn.dll` | `9621fabec70fc21adb5e08c9ba401ae1` | `9490ebaafd0d342fa099637a4418a426` | 96,256 |
| `KLIB_Glide_PlugIn.dll` | `9c441876152410b0ac46a1cdbf5f4496` | `3f15afb4aba9c4697c1d2e69313ba0e2` | 73,728 |
| `KLIB_DirectX_PlugIn.dll` | `47f534f1b77a1e29c792169e87aefad8` | `ce3b8a0e1f48488ef226dc9654c37531` | 69,632 |
| `western.res` | `9bb618e7122b1ac7c5884172c80e02e4` | `703f2d961d465ba5304ba06a3cae78ec` | 69,566,827 |
| `pirates.res` | `f2600a7539d890dc46b99f16e08925fc` | `51460f9d289fcde90eaf29ccc21c70af` | 59,352,329 |
| `tutorial.res` | `30044b510d40977f07ea7b220f6b4b6f` | `71f33eb526d4a7e45b2515492cf39139` | 41,677,288 |
| `RCBOOK.BOK` | `9e868aa09f033477978d726331b22e7a` | `64290c79806e9c3fcc5d4ca7ef2fc7f7` | 294,810 |

The game is Krisalis Software's, published by LEGO Media in November 1998
([Wikipedia](https://en.wikipedia.org/wiki/Lego_Chess)) **published**.

## The CD

One data track, labelled `LEGOCHESS`, mastered 18 October 1998; no CD
audio **seen**.

- **The setup:** InstallShield 3 (`SETUP.EXE`, `SETUP.INS`). `main.z`
  (21.8 MB) is an early `.Z` archive of 871 files, all the same as the
  install's. `_setup.lib` is another, and holds `Text.txt`, the game's text
  on screen. The shared reader opens both.
- **In the root:** the three `.res` archives and `readme.txt`. With the two
  archives above, that's every file of the install but the uninstaller's
  log.
- **`intro/`** (165 MB): 22 movies in Indeo 5 at 15 frames a second
  (`lmi`, `krisalis`, `intro`, `outro`, and in `Pirates/Movies` and
  `Western/Movies` `L1intro`, `L1win`, `L1lose` to `L3lose`), and two
  still pictures, `Chess Bumper01.bmp` and `02`. The installer copies none
  of them.
- **`directx/`, `glide/`, `iv5play.exe`:** DirectX's, 3dfx's and Indeo's own
  installers; not the game's.

`SETUP.INS` names the game in seven languages, each with a registry key
of its own: LEGO Chess, LEGO Skak, Echecs LEGO, LEGO Schach, LEGO
Scacchi, LEGO Sjakk, Ajedrez LEGO. Only the English one has been seen.

## The program

- `Lego Chess.exe`: linked 18 October 1998, linker 5 (Visual C++ 5). Image
  base 0x400000. `.text` 0x72370 bytes (467 KB), about 920 functions called
  directly. Not packed or protected.
- 189 imports: KERNEL32 77, USER32 44, AVIFIL32 16, GDI32 15, WINMM 14,
  MSVFW32 5, MSACM32 5, ADVAPI32 5, ole32 3, DPLAYX 2 (by ordinal: 2 and
  4), and one each of DINPUT, DSOUND and WINSPOOL.
- **Renderers:** drawing goes through a plug-in, chosen from a table of
  names (0x47d198): DirectX, Glide, Software, and an OpenGL one that isn't
  on the CD. Each has one export, `KLIB_*_HookDll`, given a structure of 60
  bytes, and fills in the program's table of functions **code**.
- **The archives** are looked for in the install, then on the CD (from
  0x4072c5) **code**.
- **The CD** (0x404cd0): a drive of type CD-ROM, file system `CDFS`, label
  `LEGOCHESS`. The program masks the drive letters with 1 each time and
  never shifts them, so it only looks if the PC has a drive A: **code**.
  That's why players on today's PCs are told to give a drive the letter A
  ([Rock Raiders United](https://www.rockraidersunited.com/topic/8582-lego-chess-crash-fix/))
  **published**. What the program does without its CD is in
  [game-files.md](../systems/game-files.md#without-the-cd).
- **One copy at a time:** the mutex `ChessGameMutex` (0x4071f9).
- **Settings:** binary values in the user's registry, `Video Drivers`,
  `Video Devices`, `Video Settings`, `Video Mode` (0x448ac0).
- **Saves:** `profiles\prof%d.lcp`, a player (4,544 bytes), and
  `profiles\%dsave.lcs`, their games (190,920 bytes) **seen**.
- **The chess player** is in the program, with `RCBOOK.BOK` its opening
  book, read when it first has to move **seen**.
- **Sound:** DirectSound, `.wav` files unpacked by ACM, and four `.mid`
  files played as MIDI streams.
- **Films:** by AVIFile and DrawDib. The two advisors beside the board are
  Video 1 films of 128x128.
- **The network** is DirectPlay's; the certificates print by GDI.

## The files

**The `.res` archives.** A 32-bit offset to the directory; the files' data
end to end from offset 4; then the directory. An entry is five 32-bit
numbers (first child, next sibling, whether it's a folder, size, offset
of the data), then its name, ended by a zero. The first two count from
the directory's start; 0xffffffff is none. Files with the same data share
it. Checked on all three: 4,400, 3,640 and 850 files, the data without a
gap or an overlap, every byte of the directory read **seen**.

| Kind | What | How far |
|---|---|---|
| `.bmp`, `.tga`, `.wav`, `.mid`, `.avi` | ordinary files | read |
| `.cam` | a camera's path: a 32-bit count, then 32 bytes each (a float, a 32-bit number, two points) | sizes agree |
| `.msh` | a mesh: a header of offsets, points as floats, parts in a tree | its start |
| `.fmp` | the mesh's faces and texture coordinates | its start |
| `.ani` | an animation's keys, of about 24 bytes | its start |
| `.mod` | texture changes over time | its start |
| `.loc`, `.txt` | where each texture is in its sheet; lists, as text | read |
| `.obj`, `.spb`, `.sfx`, `.pal` | a scene's objects, their order, its sounds and palette | their start |
| `.prj` | the makers' own build lists, as text: they say which files make a scene | read |
| `.lcd`, `.cdf` | the tutorials (it starts `LCE1.4`) and the puzzles | their start |
| `.bok`, `.lcp`, `.lcs` | the opening book and the saves | their start |

Pirates and Western have 60 capture animations between them, a folder for
each piece that can take another, and `rev` for the other colour. The
tutorial has 850 lines of speech.

The layout of `.res` is said to be an earlier form of LEGOLAND's, another
of Krisalis's games (The Cutting Room Floor, in a search engine's
summary; the page itself couldn't be read) **published**, not checked. A
QuickBMS script for it exists
([Rock Raiders United](https://www.rockraidersunited.com/topic/6808-lego-chess/));
it wasn't read.

## The trial in the emulator

A small program outside the repository ran the unmodified
`Lego Chess.exe` on Reluva's x86 emulator and its stand-ins for Windows and
DirectX, on Linux with four processors. The twelve functions the stand-ins
lack were filled in with the least that would do.

**What ran** **seen**:

- The three logos and movies the program starts with, with two gaps
  worked around (they're in the next part).
- A new player made, kept in `profiles`, and listed the next time.
- The throne room and its King, the quick game's set-up, the tutorial's
  room of books.
- A quick game on the Western board: the knight picked up, the squares it
  may go to outlined, the move played with the camera following it, the
  opening book read, the computer's pawn move, and the turn given back.
- The Software renderer: 40 to 50 frames a second at 640x480 on the board,
  at 640 to 900 million instructions a second. The Glide renderer draws
  the same first screen, more slowly in this trial.
- Sound effects through DirectSound: heard as numbers, not by ear.

**What was missing:**

- *Films with a 64-byte stream header.* All but two of the 28 films have
  it, with their frame as four 32-bit numbers; `lmi.avi` and one
  `L1lose.AVI` have 56 bytes and four 16-bit ones.
  `src/emulation/x86/avi_streams.cpp` reads the short form for both and
  gets a size of nothing. So `krisalis.avi` and `intro.avi` stay black, and `AVIStreamGetFrameOpen` fails for the
  advisors' films, whose null result the program uses: it stops at
  0x4012e9. With the size put where the short form has it, all of them
  play.
- *`DrawDibDraw` with no picture data given:* the program means the data
  after the header, as in a packed bitmap.
  `src/emulation/x86/video_compression.cpp` draws nothing. Given the
  address, `lmi.avi` plays.
- *Twelve functions:* USER32 `GetClipCursor`, `GetNextDlgGroupItem`; GDI32
  `CreateFontIndirectA`, `CreateDIBitmap`, `CreateDCA`, `StartDocA`,
  `StartPage`, `EndPage`, `EndDoc`; WINSPOOL `EnumPrintersA`; WINMM
  `timeGetSystemTime`; DPLAYX's ordinal 2 (`DirectPlayEnumerateA`). The
  plug-ins lack none.

**Decoders.** Reluva's own Indeo 5 and Video 1 decoders read all 22 movies
(8,414 frames) and the six advisors' films (912 frames) with no damaged
frame.

**Not reached:** a capture, a story, a tutorial, a game loaded, MIDI
music, the DirectX renderer, printing, a network game.
