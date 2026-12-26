# Avoid the Noid: plan

## Goal

Play Avoid the Noid (ShareData, 1989, DOS, EGA version 1.1) from the
player's own copy, start to finish, as the original plays: title, street,
thirty floors, roof and ending, with its AdLib music, speaker effects,
keyboard and joystick. Reluva's own code, none of the original program
run.

### What the game is made of

`NOID.EXE` (106,292 bytes, MD5 `6559aa513f6fb521bd2c02a944cd7a88`) and 31
data files. Every file name in the program is there, and it starts and
plays in DOSBox from them, with no copy protection. What each file holds is
on the [format pages](README.md#this-folder). Addresses are
`segment:offset` in the load image; `DS` is segment `0x1131`.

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

1. **Start and recognise** (done, 2026-12-25). Add Game finds it, and
   *Verify Game Files* names a damaged file, by the CRC-32 each packed one
   carries. That needed PKZIP's implode, in shared code and now for `.zip`
   files too ([explode.md](../../common/explode.md)).
2. **Read every file** (done, 2026-12-25).
   [Pictures](formats/pictures.md), [songs and sounds](formats/sounds.md),
   and the [tables in `NOID.EXE`](formats/program.md), with `reluva-tool`
   commands and data viewer pages for all of them. The players for
   [AdLib songs](../../common/audio/adlib-song.md) and
   [the PC speaker](../../common/audio/pc-speaker.md) are in shared code.
3. **Title to the first floors** (done, 2026-12-25). The
   [title, credits, fades and status bar](systems/screens.md), and the
   [player walking the whole building](systems/player.md), empty. The
   player moves and is drawn as in films of the original, to the pixel.
4. **The building's dangers** (done, 2026-12-25).
   [Noids and what they fire](systems/noids.md), and
   [doors, keys, trap doors, phones, the clock, pizzas lost and Game
   Over](systems/building.md). There are no lifts: the program has none.
5. **The ending** (done, 2026-12-25). [Floor 29's computer, floor 30's last
   door, the roof's keys, the last scene and the time left counted
   out](systems/building.md#floor-29s-computer), and
   [the plane with its water balloons](systems/noids.md#the-plane-and-its-water-balloons).
   The run in the game-files test now wins a game.
6. **Sound** (done, 2026-12-25). [The songs by floor, the effects, laughs
   and tones, and the speaker's tunes for a PC without an
   AdLib](systems/sound.md), at the pitches and times recorded from the
   original.
7. **The launcher** (done, 2026-12-25). The whole
   [checklist](../../launcher-integration.md#checklist), as
   [below](#launcher): [Game Controls, the joystick](systems/controls.md),
   Manual Pause, and developer settings.
8. **Checked against the original** (under way). Done: [a whole game, won with
   the same seed and the same keys in Reluva and
   DOSBox](systems/building.md#sources-and-checks), and the
   pictures of [the CGA](formats/pictures.md#with-a-cga) and [the
   Hercules](formats/pictures.md#with-a-hercules), compared in the same way. Left: a
   whole game won [by a person](TESTING.md#a-playthrough-by-hand).

Each phase has unit tests on files made in code, steps in the basic engine
test, and a step in the game-files test (`RELUVA_NOID`).

### Launcher

| Item | For this game |
|---|---|
| Import, Discs Needed, Missing Content, patches | Left out: the game is one small folder of files, played from where it is with *Add Game...* |
| Icon | The generated one: a DOS program holds none |
| Continue Game | Not offered: the game has no saves (`resumeRestriction`) |
| Frame rate | Not offered: the game steps 9.1 times a second (`fpsRestriction`) |
| Manual pause | Offered everywhere; the game's own (Esc) stays |
| Game Controls | Every key and the joystick, on key, mouse or controller. No controls menu of its own, so `kLauncherOnly` |
| Options | The picture as an EGA's, a CGA's or a Hercules's, and music on AdLib or the speaker. For developers, [the game's cheats](systems/controls.md#cheats) and which screen to start on |
| Players, driving devices | One player, by the program; nothing is driven |
| Mouse | Does nothing until Game Controls gives it something; its pointer is hidden |
| Documents | None known |

### Risks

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
| 2026-12-25 | EGA first, then CGA and Hercules | EGA is what this release is for. The program makes its CGA pictures from the same files as it loads them (`03be:0bd5`), so the CGA could follow cheaply, and the Hercules, which shows those same pictures |
| 2026-12-26 | The Hercules's dots are white | Its monitors were green, amber or white; white takes no side |
| 2026-12-25 | The CGA's colours are a CGA's: red, not the magenta an EGA shows in the same mode | Who has the better card plays with 16 colours; the four were chosen for the CGA |
| 2026-12-25 | Unpacking, `.MUS` songs and the PC speaker go in shared code | Other DOS games will need them |
| 2026-12-25 | Fades and waits as in DOSBox at 3,000 cycles | The game times them by the PC, and gets it wrong on fast ones. There, its milliseconds come out true |
| 2026-12-25 | A controller is the game's joystick, not more keys | Its stick then walks, runs and stops as the original's does, and that can be compared with it |
| 2026-12-25 | Effects and laughs at the speed the game aims for, not one PC's | It plays them faster the faster the PC is; the aim is one number, and close to a PC of its day |
