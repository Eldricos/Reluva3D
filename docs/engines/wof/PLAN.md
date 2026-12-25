# Wheel of Fortune: plan

What's known of the game is on this folder's pages, listed in the
[README](README.md#this-folder). This page has only the plan and what was
decided.

## Goal

A player adds a folder with their copy of the 1987 DOS game and plays it as
it was: one to three people, the computer in the empty seats, three rounds,
the bonus round and the champions list, with its pictures, colours, tunes
and timing. It's "done" when whole games match the original's screens and a
person has played it through in Reluva.

## Phases

Each ends with something that runs, with its tests and docs.

1. **The engine's start** (done). The game is recognised and its files are
   checked. The facts are on their pages, and the tools they came from in
   `tools/wof-re/`.
2. **What Reluva lacked** (done), shared, each with a page in `docs/common/`:
   - [DOS programs](../../common/mz.md): their header, and EXEPACK unpacked.
   - [The PC speaker](../../common/audio/pc-speaker.md): a square wave from
     the timer's divisors.
   - [An 8x8 font](../../common/graphics/pc-font.md) of our own, in the ROM
     font's style.
   - [CGA](../../common/graphics/cga.md): its colours and 2-bit pictures.
   - [320x200 shown at 4:3](../../common/graphics/screen-shape.md), as square
     pixels look squat.

   `reluva-viewer testbed` shows them: press D.
3. **The files read** (done). A reader for each format, commands in
   `reluva-tool`, and data viewer pages for the wheel, wedges, hostess,
   tunes, puzzles and champions. Text, tunes and tables are read from the
   player's `MENU.EXE`, never copied into our source.
4. **The screen** (done). The board, letters, hostess, wheel and score
   table, drawn natively and compared pixel by pixel with the original's
   memory: text too, with our letters in its ROM's place. The data viewer
   has a page of it at work.
5. **The rules** (done). Turns, spinning, vowels, solving, free spins, bankruptcy,
   scores and the computer's players, kept apart from the drawing so they
   are tested without the game's files. Whole rounds were compared with the
   original's, by the same keys: every screen, sound and time. The data
   viewer has a round to play.
6. **A whole game** (done). The title, players and names, three rounds, the
   bonus round, the champions list, leaving, and all the sound. Whole games
   were compared with the original's, by the same keys.
7. **The launcher** (done), by [its checklist](../../launcher-integration.md#checklist):
   - Used puzzles and champions are saved in Reluva's folder for the game,
     starting from the copy's own, which is never written to.
   - Spin, Buy Vowel, Solve and the rest can be remapped; letters are
     typed.
   - Pausing blacks out the screen, as turns are timed.
   - Not offered, with the reason given: Import, Continue Game (the game
     can't save partway), the game's own icon (it has none).
8. **Checked against the original** (next: the playthrough). The same keys
   played in both for whole games and compared, and the original in DOSBox too,
   with what ran it until then; a [`wof.gamedata` test](TESTING.md#the-game-files-test)
   on the real files (both done). Then a
   [playthrough by a person](TESTING.md#a-playthrough-by-hand).

## Decisions

All agreed on 2026-12-25, with the plan.

| Decision | Why |
|---|---|
| Rewrite the game natively, rather than run `MENU.EXE` in the emulator | It's small and already understood. Reluva's 16-bit processor has no real mode, and hosting would need a DOS, BIOS and CGA built for it, against the README's "no emulator of the old computer" |
| Engine id `wof`, laid out for one game | Later editions exist, but nothing yet shows they share this program. If one does, the docs move to the family layout |
| Text, tunes and tables come from the player's `MENU.EXE` | They're the game's, so they can't be in the repository |
| No import | The game came on floppy disks, and is a folder of files that runs as it is |
| A font of our own | The ROM's letters aren't in the game's files, nor ours to ship |
| Keep the random numbers as they are, unseeded at the start | It's what the original does ([playing.md](systems/playing.md#random-numbers)); the used puzzles still move it on |
| Seed them from the time waited, not from how often a loop ran | The loop's count depends on the PC's speed, so there's no one right number |
| Keep a losing champion's place being lost | It's what the original does ([champions.md](systems/champions.md#not-winning)) |
| Draw at once, and keep every timed wait | The original draws as fast as the PC can, visibly slowly on one of 1987 |

### Risks

- **Other releases.** The addresses hold for this `MENU.EXE` only. Another
  build would be found as an unknown release, and couldn't be played until
  its own addresses are added.
- **Controllers.** Letters need a keyboard, as in the original. Choosing them
  on screen would be an addition, for later.
