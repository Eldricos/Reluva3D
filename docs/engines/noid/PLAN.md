# Avoid the Noid: plan

## Goal

Play Avoid the Noid (ShareData, 1989, DOS, EGA version 1.1) from the
player's own copy, start to finish, as the original plays: title, street,
thirty floors, roof and ending, with its AdLib music, speaker effects,
keyboard and joystick. Reluva's own code, none of the original program
run.

### What the game is made of

Read from the player's copy: `NOID.EXE` (106,292 bytes, MD5
`6559aa513f6fb521bd2c02a944cd7a88`) and 31 data files. Every file name in
the program is there, and it starts and plays in DOSBox from them, with no
copy protection. Addresses are `segment:offset` in the load image;
`DS` is segment `0x1131`. These move to their own pages in phases 1 and 2.

| Part | What it is | Confidence |
|---|---|---|
| `.XYZ`, `.XXZ` (all but `PHONE.XYZ`) | A 16-byte header (method, packed size, size, CRC-32), then PKZIP's "implode", method 6, as PKWARE's APPNOTE describes it. All 27 unpack and match their CRC | confirmed |
| The pictures in them, and `PHONE.XYZ` (not packed) | Borland `getimage` blocks end to end: width-1, height-1, four one-bit planes a row, a spare word. 674 pictures in 28 files, each file read to its last byte | confirmed |
| `MAN.XXZ`, `NOID.XXZ` | The player's and the Noids' sprites, each followed by its one-plane mask | confirmed; which mask goes with which inferred |
| `MDIDF.BIN` | 14 packed parts: one of 21 AdLib instruments, 13 songs in AdLib's published `.MUS` format, in its percussion mode | sizes and CRCs confirmed; the instruments' layout inferred |
| `SOUNDS.SND`, `LAUGH2` | Speaker effects and a one-bit digitised laugh, by the program's loader (`0a04:000e`) | inferred |
| Tables in `NOID.EXE` | What stands on each floor and where (read by `0969:0006`), the animations, the speaker's tunes | from the code; which table holds what inferred |

The program is Turbo C 2.0, not packed: 70 KB of code, of which 39 KB in
about 116 functions is the game itself. The rest is the C library, the
unpacker, the AdLib driver and drawing routines, which Reluva has or needs
only the behaviour of.

- **Speed.** The main loop (`0069:000b`) waits for two ticks of the BIOS
  clock a frame, 9.1 frames a second, whatever the PC.
- **Chance.** Turbo C's `rand`, seeded with the time (`105a:001c`). The
  first draw is floor 29's access code (`0299:0201`).
- **Things in play.** The player at `DS:78ac`, and up to 20 Noids at
  `DS:7432`, 56 bytes each.
- **Floors.** Number 0 is the street, 1 to 10 three storeys each, 11 the
  roof (`0969:054b`).
- **Nothing is saved.** Every file is opened only to be read (mode
  `0x8001`): no saved games, no high scores.

Published notes for version 1.1 (SFProd's cheats page, TASVideos
submission 3553) agree with this copy on the lives counter, the avoiders
counter, the random numbers and the access code's address, so they
describe the same program. They guide the reading; no code is taken from
them or from anyone else's.

## Phases

1. **Start and recognise** (next). The engine from the template, `noid`;
   its release in `kVariants`; `metadata/noid.ini`; *Verify Game Files* by
   the CRC each packed file carries. The five docs pages, and the engines
   tables' rows. *Ends with:* Add Game finds it, and names a damaged file.
2. **Read every file.** In shared code, with their pages in
   `docs/common/`: PKZIP implode (also for `.zip` files, which can't use
   method 6 yet). In the engine: pictures, music bank, speaker sounds, and
   the tables in `NOID.EXE`. `reluva-tool` commands that check them all,
   data viewer pages for pictures, animations, floors and sounds. *Ends
   with:* every file seen or heard in the viewer.
3. **Title to the first floors.** The 320x200, 16-colour screen, title and
   credits, the fades between screens (eleven, by the published notes), the
   status bar, the street; the player walking, running, jumping, rolling
   and ducking from the program's own animation tables; going from floor to
   floor. *Ends with:* walking the whole building, empty.
4. **The building's dangers.** Noids and what they fire, trap doors,
   doors, lifts, keys, phones (clue, bonus or bomb), Noid Avoiders, the
   clock, pizzas lost, Game Over. *Ends with:* playing from the street to
   floor 28.
5. **The ending.** Floor 29's computer, the roof with the plane and its
   water balloons, the last scene and the bonus score. *Ends with:* a game
   won.
6. **Sound.** In shared code: AdLib `.MUS` songs with their own
   instruments on the OPL chip Reluva has, and the PC speaker (tones and
   one-bit samples). Then the songs by floor, effects, laugh, and the
   speaker's tunes for a PC without an AdLib. *Ends with:* it sounds as
   the original does in DOSBox.
7. **The launcher.** The whole
   [checklist](../../launcher-integration.md#checklist); see
   [Launcher](#launcher).
8. **Checked against the original.** The same run in Reluva and DOSBox,
   from the same random seed; a whole game won by a person; the CGA
   picture, if wanted.

Each phase has unit tests on files made in code, steps in the basic engine
test, and a step in the game-files test (`RELUVA_NOID`).

### Launcher

| Item | For this game |
|---|---|
| Import, Discs Needed, Missing Content, patches | Left out: the game is one small folder of files, played from where it is with *Add Game...* |
| Icon | The generated one: a DOS program holds none |
| Continue Game | Not offered: the game has no saves (`resumeRestriction`) |
| Frame rate | Not offered: the game steps 9.1 times a second (`fpsRestriction`) |
| Manual pause | Offered, once checked with the music; the game's own (Esc) stays |
| Game Controls | Every action, on key, mouse or controller. No controls menu of its own, so `kLauncherOnly` |
| Options | Music on AdLib or the speaker, and the program's own switches worth keeping (its `SYZYGY` cheats as a developer setting) |
| Documents | None known |

### Risks

- **The laugh's speed and the fades.** Both are timed by loops the
  original calibrates to the PC. They have to be matched to DOSBox, or a
  recording, not read from the code.
- **Rules that hang on order.** Which random draw goes to what decides
  where Noids come from. The draws are kept in the original's order, so a
  run can be compared step by step.
- **Other releases.** The tables are read at addresses true of this
  `NOID.EXE` alone. Another release is recognised but not played until its
  addresses are worked out.

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-25 | Reimplement the game, not run its program | Reluva's x86 emulator stands in for Windows; DOS, the BIOS, EGA's planes and the timer chip would all be new, for 39 KB of game code that can be read whole. Our own code also gets controls, pause and tests directly |
| 2026-12-25 | One engine for one game, `noid` | No other game is known to share its program |
| 2026-12-25 | Read floors, animations and tunes from the player's `NOID.EXE` | They are the game's content, which the repository never holds |
| 2026-12-25 | No import | The files come from floppies as one folder; there is nothing to unpack or merge |
| 2026-12-25 | EGA first; CGA perhaps later; Hercules not | EGA is what this release is for. The program makes its CGA pictures from the same files as it loads them (`03be:0bd5`; seen in DOSBox), so it can follow cheaply |
| 2026-12-25 | Unpacking, `.MUS` songs and the PC speaker go in shared code | Other DOS games will need them |
