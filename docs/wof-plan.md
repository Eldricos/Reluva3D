# Wheel of Fortune: plan

A new engine for *Wheel of Fortune* (ShareData, 1987, DOS). Nothing is built
yet. This page becomes `PLAN.md` in the engine's docs folder once phase 1
has made it, and the facts below move to their own pages there.

## Goal

A player adds a folder with their copy of the game and plays it as it was:
one to three people, the computer in the empty seats, three rounds, the
bonus round and the champions list, with its pictures, colours, tunes and
timing. It's "done" when whole games match the original's screens and a
person has played it through in Reluva.

Unless marked, the facts here were read from the code of `MENU.EXE`; those
marked *confirmed* were also seen with the original running (how is under
[How this was worked out](#how-this-was-worked-out)). Addresses are offsets
in the unpacked program's first segment.

### The copy

| File | Bytes | What it is | Written by the game |
|---|---|---|---|
| `MENU.EXE` | 61,172 | The program, 7 May 1987, packed with Microsoft's EXEPACK | No |
| `WHEELS.DAT` | 187,200 | 144 pictures of the wheel: 48 for each round | No |
| `VALUES.DAT` | 27,360 | 72 pictures of the wedge at the pointer: 24 for each round | No |
| `GIRL.DAT` | 14,112 | The hostess: 20 pictures, each with its mask | No |
| `CHAMPS.DAT` | 2,688 | The champions screen's heading | No |
| `ANSWERS.DAT` | 52,616 | 1,008 puzzles, and which have been used | **Yes**, each game |
| `CLIST.DAT` | 162 | The champions list, ten places | **Yes**, made if missing |

- **It has been played.** Three games' puzzles are marked used and two
  champions are saved. Detection can't rely on a hash of `ANSWERS.DAT`,
  whose start changes with every game, nor need `CLIST.DAT`.
- **Two files aren't the game's:** `A` (a listing of the disk) and
  `START.BAT` (runs `MENU.EXE`). They can be ignored.
- **There's no copy protection** in the code. A missing file only brings up
  a request for the game's disk.
- **No import is needed.** The files run from any folder, as they are.

### What the original does

- **A small program:** about 19 KB of the game's own code in 85 functions
  (`0x0010` to `0x4b2d`), then a timer and speaker player, a graphics
  library, and Microsoft's C runtime.
- **Screen:** CGA, 320x200 in four colours: black, light green, light red
  and yellow. The board, scores and boxes are drawn by code;
  only the wheel, the wedge, the hostess and one heading are pictures.
- **Text** is drawn with the PC's own 8x8 letters, from the BIOS ROM
  (`0x843c`). They aren't in the game's files *(confirmed: no letters
  appear without a ROM font)*.
- **Sound** is the PC speaker: tunes and effects as pairs of a pitch and a
  length, played by a 64 Hz timer (`0x4cbb`).
- **Time** is counted in the same 64ths of a second. A turn has 10 seconds
  and solving 30 *(confirmed)*. A spin lasts 7.8 seconds: 72 steps, each
  a little slower than the last.
- **Keys** only: F1 spin, F3 buy a vowel, F5 solve, letters, Return, the
  up and down arrows, Y, N, A, E, Space, and End to leave. Keys typed
  ahead are thrown away *(confirmed)*.
- **Rules:** a vowel costs $250; solving pays at least $200; the bonus
  round gives five consonants and a vowel for one of four prizes
  *(a won bonus round confirmed)*.
- **The computer's players** pick letters in a fixed order from a random
  start. When to spin, buy or solve comes from a few percentages
  (`0x020c`, `0x0514`), and they always solve correctly.

### The files' layouts

- **Pictures** (`WHEELS.DAT`, `VALUES.DAT`, `CHAMPS.DAT`): the width in bits
  and the height, 16 bits each, then rows of 2-bit pixels, the leftmost in
  the high bits. Records are 1,300 bytes for the wheel (72x72 pixels) and
  380 for a wedge (20x75).
- **`GIRL.DAT`:** pictures and masks in turn, with no header. Their sizes are
  in the program (24x63, 24x21 and 40x63 pixels), at `0x456` in its data.
- **`ANSWERS.DAT`:** a 16-bit count, 32 bytes of used flags at offset 2, and
  from offset 200 a 52-byte record for each puzzle: four rows of 13
  letters, each row XORed with a letter of its own. The first byte is the
  category. A game takes four puzzles in a row *(confirmed)*, so there are
  252 games before any repeat.
- **`CLIST.DAT`:** a 16-bit count, then ten places of a 10-byte name, 16-bit
  visits and a 32-bit total *(confirmed)*.
- **In `MENU.EXE`:** the wheel's 24 wedges for each round (`0x4ce` in its
  data), the tunes, and all the game's text.

### Behaviour to settle

| What the original does | Proposed |
|---|---|
| Never seeds its random numbers at start-up, so the first game after each launch starts looking from entry 239 for an unused one *(confirmed)* | Keep: the used flags still move it on |
| Seeds them later from how often its waiting loop ran, which depends on the PC's speed (`0x01b1`) | Count the time waited instead |
| A returning champion who doesn't win loses their place in the list, as it's taken out when chosen (`0x47ad`) and the list is saved without it | Keep, and record it |
| Draws text and pictures as fast as the PC can, visibly slow on a 1987 one | Draw at once; keep every timed wait |

### How this was worked out

- The program was unpacked and disassembled, and its data files compared
  with the code that reads them.
- It was run, unpacked, on a small stand-in for a PC written for this (a
  processor emulator with just enough DOS, BIOS, CGA and timer). A whole
  three-player game was played on it, to a won bonus round and a saved
  champion.
- Text there had another font in place of the ROM's, and the speaker was
  logged, not heard.
- No other source code was used. Published pages about the game only gave
  its publisher and year. They name Softie as developer; the title screen
  credits Timely Publications, Inc., which is what Reluva should show.

## Phases

Each ends with something that runs, with its tests and docs.

1. **The engine's start** (next).
   - Make `wof` from the template (`cmake/NewEngine.cmake`), with its rows
     in the two README tables.
   - Recognise the game by `MENU.EXE` and the four picture files; ask only
     for the right size of `ANSWERS.DAT`.
   - Move this page and its facts to the engine's own pages.
   - Keep a tidied copy of the stand-in PC under `tools/`, in a folder of
     its own, as other games' research tools are.
2. **What Reluva lacks**, shared, each with a page in `docs/common/`:
   - DOS programs: their header, and EXEPACK unpacked.
   - The PC speaker: a square wave from the timer's divisors.
   - An 8x8 font of our own, in the ROM font's style.
   - CGA: its colours and 2-bit pictures.
   - 320x200 shown at 4:3. Reluva shows square pixels today, which would
     look squat.
3. **The files read.** A reader for each format, commands in `reluva-tool`,
   and data viewer pages for the wheel, wedges, hostess, tunes and
   puzzles. Text, tunes and tables are read from the player's `MENU.EXE`,
   never copied into our source.
4. **The screen.** The board, letters, hostess, wheel and score table, drawn
   natively and compared pixel by pixel with the original's memory, text
   apart.
5. **The rules.** Turns, spinning, vowels, solving, free spins, bankruptcy,
   scores and the computer's players, kept apart from the drawing so they
   can be tested without the game's files. `random::msvcRand` already
   gives the same numbers as the game's generator (`0x9c23`).
6. **A whole game.** The title, players and names, three rounds, the bonus
   round, the champions list, leaving, and all the sound.
7. **The launcher**, by [its checklist](launcher-integration.md#checklist):
   - Used puzzles and champions are saved in Reluva's folder for the game,
     starting from the copy's own, which is never written to.
   - Spin, Buy Vowel, Solve and the rest can be remapped; letters are
     typed.
   - Pausing blacks out the screen, as turns are timed.
   - Not offered, with the reason given: Import, Continue Game (the game
     can't save partway), the game's own icon (it has none).
8. **Checked against the original.** The same keys played in both for whole
   games and compared; a `wof.gamedata` test on the real files; then a
   playthrough by a person.

## Decisions

Proposed, for the project owner to settle before phase 1:

| Date | Decision | Why |
|---|---|---|
| 2026-12-25 | Rewrite the game natively, rather than run `MENU.EXE` in the emulator | It's small and already understood. Reluva's 16-bit processor has no real mode, and hosting would need a DOS, BIOS and CGA built for it, against the README's "no emulator of the old computer" |
| 2026-12-25 | Engine id `wof`, laid out for one game | Later editions exist, but nothing yet shows they share this program. If one does, the docs move to the family layout |
| 2026-12-25 | Text, tunes and tables come from the player's `MENU.EXE` | They're the game's, so they can't be in the repository |
| 2026-12-25 | No import | The game is a folder of files that runs as it is |
| 2026-12-25 | A font of our own | The ROM's letters aren't in the game's files, nor ours to ship |

### Risks

- **Matching the drawing exactly.** The board's arches are ellipses and
  fills from the graphics library, whose rounding has to be worked out from
  its code. Comparing with the original's memory will show any
  difference.
- **Other releases.** The addresses hold for this `MENU.EXE` only. Another
  build would be found as an unknown release, and couldn't be played until
  its own addresses are added.
- **Controllers.** Letters need a keyboard, as in the original. Choosing them
  on screen would be an addition, for later.
