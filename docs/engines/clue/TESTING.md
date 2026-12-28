# Clue: testing

How Reluva's Clue engine is checked: the automated checks, what they
cover and don't, and a list of things to try in a playthrough by hand.

## Automated checks

### Unit tests

`ctest --test-dir build` runs the engine's suites (`tests/engines/clue/unit/`,
`reluva-tests clue` alone) among the others, on files made up in the tests
and needing no game files, so they run in CI:

| Suite | What it checks |
|---|---|
| `clue.unit.detection` | Finding the game: an install's language by `Sounds/end turn.wav` (the UK's alone have it), the CD as both, a `Clue.exe` not in the table as an unknown release; the import (the CD copied whole, a plan for each language), and what isn't the 2.2 patch refused, and Cluedo reading its own dialogs in a CD copy patched for Clue; Verify Game Files reading the layouts, the level and each drive, and naming one damaged or missing; Game Controls' twelve controls |
| `clue.unit.formats` | Packed archives, images, animations (their rate and play flags), the game's folders (an install's, the CD's), objects, levels, `dialogInfo.res` |
| `clue.unit.mansion` | What's drawn in front of what, the hot spots' boxes, lighting, a mansion built from a level |
| `clue.unit.frontend` | A dialog drawn and clicked, typing in its boxes; the original's `Prefs.ini` |
| `clue.unit.board` | The board a level lays out: squares, doors, passages, moves |
| `clue.unit.rules` | Dealing, suggestions, disproving, accusations; the notebook; computer players at each level |
| `clue.unit.saves` | A game saved and read back; one damaged, by a table of values and by each number in turn, refused with the game being played left as it was, or played on safely; what Load Game says of it |
| `clue.unit.network` | Two machines over the in-memory network: finding a game, joining, the lobby, chat, the start, every action in one order (walks about a room among them), a network losing about a third of its packets, a player gone, each side's files compared as a player joins (let in and told, or refused by a host playing only with its own) |
| `clue.unit.translation` | A translation pack's text (T11): Reluva's own lines and what goes in them, `dialogInfo.res`'s labels written over (cut at 255 bytes), the text files' lines found and written in place, a font's letters built of its own glyphs, and a pack written into the layer the game reads ([translation.md](../../common/translation.md#clue)) |
| `clue.unit.content` | A mod profile (P7.8d): its mods' folders searched first, as an install's or the CD's, the later first; a choice kept or told; an empty profile the same as none; the preferences taken once; the layout; the fingerprint; scripts; the releases' files (the CD's, an install's, the 2.2 patch's) and the installer's log apart |

### The basic engine test

`clue.engine` (`tests/engines/clue/engine.cpp`) makes a small install of
its own and plays it through the engine as the launcher starts it, so a
change anywhere (in `src/common/`, say) that alters what the engine does is
caught. CI runs it on Linux and Windows with the rest.

- **The install:** a stand-in `Clue.exe` beside the ticker's sentences
  (found by the fallback detection, which looks for the files whatever
  their contents), a `dialogInfo.res` of its own with the menus a game
  goes through (each a column of buttons), a short Cinepak intro and deal
  with sound, and the unit tests' small board as `clue.lvl`, with floors
  to draw.
- **The play:** the intro; New Game, a game here; Miss Scarlet a person,
  Colonel Mustard and Mrs. White computer players (the game needs three),
  Start; the deal; the game, saved in the first slot as "Test" from the Esc
  menu, and left; the saved game loaded from the main menu; back to the
  launcher.
- **The viewer:** the same install in the data viewer, as `reluva-viewer`
  runs it: the mansion scrolled, its whole house and back; **Tab** to the
  videos, the animations, the images and the text (the install has no
  sounds, so their page is passed over), with a key on each; **Tab** round
  to the mansion, and **Esc**, which must end it.
- **The record** (`tests/engines/clue/data/engine-record.txt`): what's
  detected, every screen shown (a checksum), the window's titles, and the
  saved game's name and a checksum of the game it holds; for the viewer,
  how it ended (by Esc), its screens' checksum and its titles.
- **When it fails:** it prints each line, with the old value beside any
  that changed. If the change is meant, `reluva-tests clue.engine --update`,
  review the record's diff, and commit it with the change.

### The game-files test

Point `RELUVA_CLUE` at the game's folder (an install, the one holding
`Clue.exe` and `Data/Classic`, or the CD or a copy of it) and run the steps
labelled `gamedata` (`tests/engines/clue/gamedata.cmake`):

    RELUVA_CLUE=/path/to/Clue ctest --test-dir build -L gamedata -R clue

On Windows: `set RELUVA_CLUE=C:\Games\Clue`, then
`ctest --test-dir build -C Release -L gamedata -R clue`. Without the variable
the steps show as skipped.

| Step | What it runs |
|---|---|
| `clue.gamedata.release` | What the game is (`detect`): an install's one language, the CD's two |
| `clue.gamedata.files` | Every image, animation, object and dialog read, the mansion built from `clue.lvl`, every picture the dialogs name found (`clue check`) |
| `clue.gamedata.levels` | `clue.lvl`'s placements, each one (`clue level -v`) |
| `clue.gamedata.boards` | The board it lays out, and 200 games of computer players on it, the same games every time (`clue board`) |
| `clue.gamedata.play` | The game itself, headless, as below (`clue game-run`; on the CD, the US's and the UK's) |
| `clue.gamedata.viewer` | The data viewer, headless, as below (`clue viewer-run`; on the CD, for the US's game and the UK's) |
| `clue.gamedata.content` | Mod profiles over the game, as below (`clue content-check`; the install, the CD and the 2.2 patch each have a record) |
| `clue.gamedata.translation` | A pack made from each language's text (`translation-export -game`), its tables checksummed, made again over itself (nothing new) and held up to the game (`translation-check`); and the English as its own translation held up to it: the letters How to Play's font lacks |
| `clue.gamedata.translation-play` | A made-up translation of every line held up to the game, its counts recorded, then played as the play step plays (`clue game-run -translation`): its screens not the game's; the English as its own translation, the game's own screens |

`reluva-tool clue game-run <game folder> [-uk] [-shots <folder>] [-translation <pack>]
[-subtitles off|on|speaker] [-computers <seconds>]` plays the game
on a System with no window whose clock moves only as the game waits, so
every run is the same: the intro skipped, a new game of Miss Scarlet (a
person) and two computer players set up in the menus by clicking the game's
own buttons where `dialogInfo.res` puts them, the deal, ten seconds of the
game, saved as "Reluva" from the Esc menu, left, and loaded again from the
main menu. It prints a checksum of every screen shown and of the saved
game; `-uk` plays the UK's game (Cluedo: Murder at Blackwell Grange)
where the folder has it; `-shots` writes a screen a second as PNG files,
to look at; `-translation` plays with a translation pack's text, and
names the files it wrote; `-subtitles` sets the profile's subtitles and
prints each line said, with the time; `-computers` makes all six suspects
computer players and lets them play that many seconds, unsaved, so the
butler's lines for computer players' turns are heard. On the CD the files step
also checks the UK's files (`clue check -uk`).

`reluva-tool clue viewer-run <game folder> [-uk] [-shots <folder>]` runs
the data viewer the same way, as `reluva-viewer` runs it: the mansion
scrolled, its whole house and back, its walls; **Tab** through the
videos, animations, images, sounds and text, two or three keys on each;
**Tab** round to the mansion, and **Esc**. It prints a checksum of every
screen shown, the window's titles, and whether Esc ended it.

Each step's output is kept in the build (`gamedata/clue/<step>/`), the
previous run's beside it, and its checksum and summary line go in the
record, `tests/engines/clue/data/gamedata/<release>/<step>.txt`. Records so
far, made on Linux: `english-2.2` (the US install patched to 2.2),
`english-2.0` (the US install as the CD installs it) and `2.0-cd` (the CD
itself, both languages). A UK install's would go in `uk-english-2.0` or
`uk-english-2.2`; none has been seen yet. Another release's go in a folder of their own,
with `RELUVA_GAMEDATA_UPDATE=1`. See
[DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests) for the shared helpers.

**A baseline of your own in `reluva-viewer`'s Tests window**
([DEVELOPMENT.md](../../DEVELOPMENT.md#the-tests-window)) is kept in a folder
per engine, this engine's in `<the window's folder>/clue/`
(`RELUVA_GAMEDATA_RECORDS_ROOT`). One made from the command line with
`RELUVA_GAMEDATA_RECORDS` isn't found there: make it again in the window,
with **Make my baseline**, before making the changes it's to check.

### By hand, with `reluva-tool`

- **Mod profiles:** `reluva-tool clue content-check <game> [scratch]`
  plays the game under mod profiles of a content system of its own, as
  the launcher starts them: a test mod's copy of a resource file and a
  script, a rival's file chosen against, the files the game takes and a
  run to its menus, safe mode, and the game's folder and mods unchanged
  after. `capture-check <release> <changed copy> [scratch]` makes a mod
  of a copy changed outside Reluva. Both gave 0 problems on the 2.0 CD
  and an install from it
  ([content system, P7.8e](../../common/content-system.md)).

### What the automated checks don't cover

Sound and music as heard, timing against the original, network play
between two real machines, and anything that needs a person's eye on the
screen against the original: those are what the playthrough below is for.
The reverse-engineering harnesses (`tools/clue-re/`, see
[REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md)) aren't built or run by
the tests.

## A playthrough by hand

A checklist for playing Reluva's Clue (and, where it says so, the original
beside it) to confirm what was built from `Clue.exe`'s code but hasn't been
seen working, and to collect what [UNCONFIRMED.md](UNCONFIRMED.md) still
needs. Highest value first within each part.

**Have running:** a screen recording with sound, for anything about timing,
motion or sound; screenshots are enough for positions. Note the recording's
time with each finding. **[shot]** = a screenshot is enough; **[rec]** =
needs a recording; **[orig]** = compare with the original game.

**Set up:** the game data from the CD and the 2.2 patch; the CD's music
ripped (`reluva-tool cue-rip CLUE.cue <game folder>`) for the music checks.

### 1. The board and moving

- **Walking about your room** [rec]: on your turn, in a room, click its
  floor in a few places, round the furniture. The suspect should walk
  there without using a move; a move you had started planning is dropped
  (with `unting`). Clicking a door's square starts a move as before. Try it
  before and after rolling. [orig] Compare the way taken round furniture:
  straight steps before slanting ones, never cutting a corner.
  In a network game, the other players should see the same walk.
- **Move numbers** [rec]: plan a move square by square. Each number should
  appear on its square with a `ting`; clicking back to an earlier square
  takes the later numbers away with an `unting`; a square you can't go to
  gives `nogo`.
- **Secret passages** [rec]: take one from a corner room; the suspect
  should come out of the other end's passage, facing out of it, and walk
  a few steps to its place.
- **Walking into a room** [rec]: move into rooms through several doors,
  the hall's and the lounge's among them. The suspect should walk from
  the door to its place round the furniture and the others, never
  through them. [orig] Compare the ways taken.

### 2. Hot spots

- **Reactions** [rec]: on your turn, in a room, click its furniture that
  reacts (the bear and the rhino in the billiard room, the piano, the
  phonograph, the stove, the globe, the grandfather clock ...). Each
  should play one of its reactions with its sound, and not again until it
  has finished.
- **When they don't react** [rec]: clicking them on a computer player's
  turn, from the corridor, or in a room you're not in should do nothing
  (the click is then a move's, or nothing).
- **The credits portraits** [rec]: in the study and the ballroom, the two
  small portraits in the credits painting should react when the pointer
  passes over them, with no click.
- **The board from above** [rec]: with the board shown, click where a hot
  spot of your room is drawn; it should react.

### 3. Sounds and music

- **Speed** [rec] [orig]: every game sound (clicks, steps, voices,
  thunder, the menus' thunder) plays 1/64 faster and higher than the
  file. Compare a voice line ("... cannot disprove") with the original.
- **Weather** [rec]: start a game and leave it running for six minutes
  without menus. Light gusts with rain should start at 1:00, stop at 1:15,
  start at 1:30, turn heavy at 2:00, a big thunder at 2:30, light again at
  3:00, stop at 3:30, light at 3:45, stop at 4:00, and the cycle starts
  again at 5:00; the drapes blow with the gusts. Small and middle thunders
  come by chance during the gusts. [orig] Time the same in the original
  (see [UNCONFIRMED.md](UNCONFIRMED.md#the-weathers-pace)).
- **The fire and the fountain** [rec]: walk past the library's fire and
  the conservatory's fountain; each should fade in and out with distance
  and pan with the view.
- **Footsteps** [rec]: each suspect's steps should fall as its feet come
  down (two a walking cycle), men's and women's different.
- **Music by screen** [rec] (needs the ripped tracks): the menus with the
  storm play no CD music; the character picker starts track 5, which plays
  on through the menus; leaving the main menu's Preferences stops it; the
  loading screen plays its own loop; the game starts on track 2 and goes
  2, 3, 4, 2 ...; after a suggestion's video one of 2-4 starts by chance.
- **Volumes** [rec]: the music slider changes only the music, the master
  slider the game's sounds and voices; the videos (the intro, the deal,
  the suggestions) play at full whatever either says. At the default settings the music should sit
  about as loud against the effects as in the original [orig].

### 4. Pictures and animation

- **Animation speeds** [rec] [orig]: the suspects walk at 13-16 frames a
  second, their idles go to the end and back (4-8 a second), the fires
  flicker at 8, the menus' storm runs at 15.
- **The fountain** [shot]: its water should show the floor through it.
- **The menus' lightning** [rec]: each click in a menu with the storm
  flashes the four corner pictures with a thunderclap for about a second
  before the click acts.
- **The screen's frames** [shot]: the left and right frames start at y 5
  (just under the top one) and meet the bar; the ticker's text scrolls
  between x 41 and 599.

### 5. The windows over the game

- **Esc menu** [shot]: the Esc menu, its Save window, Preferences, How to
  Play and the exit window all at the same place (left 205, top 11).
- **In-game Preferences** [rec]: each switch, both volume sliders (the
  change heard at once), Continue back to the game, Esc back to the Esc
  menu; the game going on behind it.
- **In-game How to Play** [rec]: each of the seven topics; the text's
  arrows and scroll knob; Back to the topics; Continue back to the game.
- **The loser's window** [shot] [orig]: make a wrong accusation and note
  where its window is (see [UNCONFIRMED.md](UNCONFIRMED.md#the-losers-window-dialog-40)).

### 6. The computer players

- **Self-naming** [rec] [orig]: in a game against five experts (and one
  against normal players), note every suggestion from the ticker: who
  suggests whom, and when each kind of the answer seems settled. Count
  those where a player names itself before that. The more games the
  better (see [UNCONFIRMED.md](UNCONFIRMED.md#computer-players-naming-themselves)).
- **Pace** [rec]: a computer player's turn without a suggestion takes 5-9 s
  from one "..., it is your turn." to the next; with one, about 20 s.

### The launcher

What the launcher offers for Clue and Cluedo
([README.md](README.md#using-it)). The shared tests in
`gui.unit.library_maintenance` check it without the game's files: the
metadata record (both editions share it), the names without the files,
`Clue.exe` as the icon, the readme as a document, the controls' group
(Launcher only), and that each capability is offered or explained.
`clue.unit.detection` checks the import, the 2.2 patch, Missing
Content and the controls declared (every one, in one conflict scope, no
two sharing a default input); `common.unit.sdl_controller` the pointer's
basic set as Clue has it; and `clue.engine` Verify Game Files on its
made-up install, and the game played through the pointer.
None of these has been tried with the game's own files yet:

- **The icon** [shot]: the library shows `Clue.exe`'s icon, for an
  install and for a copy of the CD; and the generated one for a folder
  whose `Clue.exe` has none.
- **The details panel** [shot]: the record's details; Version 2.0 or 2.2
  from `Clue.exe`; Language English (US) or English (UK); the readme
  under Documents, for an install and a copy of the CD; Missing
  Content until the music is ripped.
- **The window's title** [shot]: the game's name, and the version and
  language as the title options choose (Cluedo's language as English
  (UK)).
- **Import** [shot]: the CD offers English (US), Clue, and English (UK),
  Cluedo, the folder named after the one chosen; both are found in the
  copy, the one chosen added; the 2.2 patch is offered for both, and Cluedo patched keeps
  its own dialogs (Miss Scarlett, "exit Cluedo?").
- **Display** [shot]: full screen and back, a resized window, and
  Ctrl+F5 back to the launcher with the pointer shown again.
- **Focus** [rec]: the window left and come back to, in the menus, in a
  game and in a video: it pauses, dimmed, and goes on where it was (the
  clocks, sound, weather and video); in a network game it doesn't pause.
- **Pause** [rec]: Pause/Break in a game at one computer, its sound and
  timers held and let go, and quitting while paused; not offered in a
  network game or its lobby.
- **Frame rate** [rec]: caps of 30 and 60, VSync on and off: walks, the
  ticker, the animations and the weather at the same pace as without one;
  no cap in a network game.
- **Continue Game** [shot]: the saves listed with their names and times;
  one started; a damaged one reported, not a new game.
- **Game Controls** [rec]: each of the twelve controls rebound to another
  key, a mouse button and a controller input, with the Live Action
  Preview; the defaults back. With a controller alone: the intro skipped,
  the menus and the players' set-up clicked through, a game played (the
  die, a walk, a suggestion, the notepad), Esc's menu opened and left.
  Camera Faster, rebound away from Shift, speeds the view and Shift no
  longer does; a name and a note typed with a letter bound to a control
  type the letter. No automated test builds a board to check Camera
  Faster.

## Last checked

Runs of the automated checks above. The playthrough list hasn't been
worked through yet.

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-24 | US 2.2 (install, patched); US 2.0 (install); the 2.0 CD, US and UK | Linux (x86-64, GCC) | T11's translation: the unit tests and `clue.engine` as recorded; the *translation* and *translation-play* steps' records made, the play and content steps as recorded. The files step (2.2, the CD) and the viewer step (all three) differ from their records with the copies of the game checked here, the same with the build before T11 (each command's output the same, built from commit `db998956`): the records are this copy's to make again, not changed here |
| 2026-12-23 | The 2.0 CD, imported as Cluedo with the 2.2 patch | Linux (x86-64, GCC) | After the CD's languages were offered as Clue and Cluedo: `reluva-tool import --language en-gb -patch` took Cluedo's plan, without the patch's `dialogInfo.res`; Clue and Cluedo found there as 2.2. Not run by hand: the launcher's Language list |
| 2026-12-23 | The 2.0 CD's UK game, imported with the 2.2 patch; the CD imported with it for Clue | Linux (x86-64, GCC) | After Cluedo was offered the patch: imported alone, Cluedo took all but `dialogInfo.res` and was found as 2.2; every file read, and `game-run -uk` played through and saved; in the copy patched for Clue, Cluedo read its own dialogs and played the same screens (`35c3c428ae5534d8`); the players' set-up shows Miss Scarlett and Rev. Green, the same picture as Cluedo 2.0's |
| 2026-12-23 | The 2.0 CD, US and UK (a second copy, not the one recorded); it imported with the 2.2 patch | Linux (x86-64, GCC) | After every control was made bindable: on the CD, `release`, `levels`, `boards` and `play` (both languages) as recorded, the game played the same through the pointer; `files` and `viewer` differ from the records, with the same counts and screens, and the tool as of 2026-11-14 differs from them the same way on this copy, so it's the copy, not the code (and `main`'s viewer titles in Title Case change `viewer` on any copy). The CD imported with the 2.2 patch (`reluva-tool import -patch`): found as 2.2, every file read, and `game-run` the same screens as the patched install's record (`6453a4e88192ae85`); but Cluedo is found in it as 2.2 too, and would take the patch's US `dialogInfo.res`. Both `Clue.exe`s hold an icon. Not run by hand: the launcher's windows (no display here) |
| 2026-11-14 | US 2.2 (install, patched); US 2.0 (install); the 2.0 CD, US and UK | Linux (x86-64, GCC) | After the source layout, formatting and renames, and the data viewer's move to `reluva-viewer`: the unit tests, `clue.engine`'s game and the game-files test as recorded (the game draws every screen as before); the viewer, driven through all its pages on the 2.2 install, the same pixel for pixel as the viewer before the move (behind F9 in the game, at commit `63860aa6`); the viewer's new records made; the style checks clean; the 47 harnesses built, `doorwalk` and `roomwalk` as before |
| 2026-11-12 | US 2.2 (install, patched); US 2.0 (install); the 2.0 CD, US and UK | Linux (x86-64, GCC) | After walks into rooms took the way-finder: the unit tests, `clue.engine` and the game-files test, all as recorded; `harness/doorwalk` on the 2.2 install, all 17 doors' ways and the 4 passages' good |
| 2026-11-12 | US 2.2 (install, patched); US 2.0 (install); the 2.0 CD, US and UK | Linux (x86-64, GCC) | The unit tests, `clue.engine`, and every step of the game-files test: all as recorded |
| 2026-11-07 | None (`clue.engine`'s own install) | Windows (Visual Studio 2022, CI) and Linux (CI) | The unit tests and `clue.engine`, after saved games were made the same on every system (the Windows run had found them different) |
| 2026-11-07 | US 2.2 (install, patched); US 2.0 (install); the 2.0 CD, US and UK | Linux (x86-64, GCC) | The game-files test's records made: every file read, `clue.lvl`'s placements, 200 games of computer players, and the game played headless (`game-run`, with `-uk` for the CD's UK game) |
