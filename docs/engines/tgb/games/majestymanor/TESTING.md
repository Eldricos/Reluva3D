# The Haunting of Majesty Manor: testing

## Automated checks

### Unit tests

`tests/engines/tgb/unit/`, a file per topic, each a suite
`tgb.unit.<topic>`, on data built in the tests (never the game's files):

| Suite | What it checks |
|---|---|
| `tgb.unit.controls` | What the mouse, keys and a controller give the game, as bound by default and by the player; typing; focus lost while clicking |
| `tgb.unit.detection` | The engine is there, and doesn't take an empty folder for a game |
| `tgb.unit.scripts` | A script's code taken apart; wrong and damaged ones refused; the objects a script writes |
| `tgb.unit.compiler` | A script of 435 pieces compiles to the original's code and line marks; messages; scripts nested very deep; damaged ones; numbers and text |
| `tgb.unit.machine` | Six scripts log what they do in the original; scripts that never end; compiled ones; files written; damaged code run |
| `tgb.unit.interface` | Controls and dialogs tell the scripts what they do in the original, over 41 steps of clicks and keys; who the keys go to, over 16 steps; fading; where text goes; pages of text; blending and stretching; letters from another font; saves encrypted; the pointer; controls of senseless sizes, and ones removed by their own scripts |
| `tgb.unit.players` | The investigators listed for Continue Game, newest first, and a made-up menu gone through to each; ones that aren't there |
| `tgb.unit.scene` | What scenes and sprites answer, and what the mouse tells them, as in the original; sprites turned over, rotated, tinted and off the window; graphs; particles made and moved; an effect played, mounted and stopped; pictures of the same name, and buttons that come back on, as in the original |
| `tgb.unit.sound` | What the sounds' functions answer, as in the original; how loud they are; their length; a song heard, turned down and stopped |
| `tgb.unit.formats` | The pictures' key and pictures; fonts; the particle effect; rooms; damaged ones refused |
| `tgb.unit.import` | Importing from an installer, a CD's image and an install; other games' installers; a file that comes out damaged; Verify Game Files; the list of the release's files |

The scripts in `tests/engines/tgb/data/scripts/` are ours. Beside each is
its log in the original (`.log`), or the code the original compiled it to
(`compiler.txt`). They're recorded from the original, so a change in
Reluva never calls for new ones. To record one again, run it there
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#methods)), and leave out
empty lines, those about compiling and loading, and `usage:` lines; an
object's number in brackets is `(id)`.

### The basic engine test

`tgb.engine` (`tests/engines/tgb/engine.cpp`), without the game's files.
It makes a small game of its own, with a file of each kind and one room.
It plays it: a name is written, a lamp in the room clicked, a button
pressed, and the name is in the saves. It plays it again with a controller
alone. Then it takes the data viewer through every page of it. What each shows is
checked against the test's record (`data/engine-record.txt`).

### The game-files test

`tests/engines/tgb/gamedata.cmake`, with your own copy of the game, as
Reluva imports it:

```sh
RELUVA_MAJESTYMANOR=/path/to/the/game ctest --test-dir build -L gamedata
```

| Step | What it runs |
|---|---|
| `release` | What the game is |
| `files` | Every script, picture, font, effect, sound and room read, each with a checksum |
| `uses` | What the scripts use of the program |
| `play` | The game, from its logos through a new player to the choice of rooms, the options and back, with a checksum of each screen (`data/routes/choice-of-rooms.txt`) |
| `room` | From the logos into the bathroom: the instructions, a thing found with its orbs, a hint (`data/routes/bathroom.txt`) |
| `rooms` | Each of the 19 rooms as its scripts make it, and one with its lights out and by the flashlight (`data/routes/rooms.txt`) |
| `resume` | A player made, then gone on with as Continue Game does (`data/routes/resume.txt`) |
| `whole` | The whole game, by a script that looks at the screen and clicks: every day with its bonus round, the attic, the culprit, the ending and the credits. It runs out of time, clicks wrongly, asks for hints, leaves and comes back (`data/routes/whole-game.txt`) |

The records are in `tests/engines/tgb/data/gamedata/english/`.

### What the automated checks don't cover

- How the sounds are to the ear.
- The import of the real CD. By hand, `reluva-tool import <folder>
  <new folder>` does what *Import Game...* does.
- The launcher's file dialogs.
- A real controller.

## A playthrough by hand

1. Start the game. A click ends each logo, the title and each letter.
2. *Continue*, write a name, *Okay*. The assignment comes, and with a
   click the choice of rooms.
3. *Options*: each slider moves. *Done*.
4. A photograph on the page: its room comes, with a list. *Done*. A click
   on a thing of the list takes it off, with orbs. *Hint* and *Done*: the
   pointer is a wand. *Map* goes back.
5. A theme plays on the menu, and fades in the choice of rooms, where a
   song begins. Clicks and finds have their sounds.
6. Find all but two of each room's things: the suspect is identified, with
   the choice of a bonus round.
7. *Save & Exit*: the name is on the list. Leave the game and start it
   again: it still is.
8. In the launcher, *Continue Game*: the investigator's day comes at once.
9. In a room, go to another window and back: the clock has stopped, and
   *Game is Paused* waits for *Continue*.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English, one CD | Linux | `reluva-tool import` from the CD's image, a copy of the CD and an unpacked folder. In the launcher: the icon and details, Verify Game Files on a whole copy and on one with a file missing and one damaged, and the message on starting |
| December 2026 | English, one CD | Linux | `reluva-tool tgb check`: 2,167 files read, none wrong. The data viewer: each page, and the bathroom against the original's screen. Sounds weren't listened to |
| December 2026 | English, one CD | Linux | `reluva-tool tgb run` on the game's `main.cs`: it goes through `common/`'s scripts until the window is wanted. The compiler and the machine against the original on random scripts ([scripts.md](systems/scripts.md#sources-and-checks)) |
| December 2026 | English, one CD | Linux | The game from its logos to the choice of rooms, by `reluva-tool tgb play`, against the original's screens and log ([interface.md](systems/interface.md#sources-and-checks)). In Reluva's window, to the choice of rooms, *Save & Exit* and *Quit Game*: the player was saved, in the saves folder only |
| December 2026 | English, one CD | Linux | All 19 rooms, the darkness, the orbs and 1,948 clicks against the original ([rooms.md](systems/rooms.md#sources-and-checks)). The bathroom played by `reluva-tool tgb play`: a thing found, a hint |
| December 2026 | English, one CD | Linux | The whole game by a script, in Reluva and the original: what the screens say, what's played and 119 screens ([days.md](systems/days.md#sources-and-checks)). Saves passed from each to the other ([xav.md](formats/xav.md#sources-and-checks)). Sounds weren't listened to |
| January 2027 | English, one CD | Linux | In the launcher: *Saved Games* lists the investigator and starts on their day; Ctrl+F5 comes back; *Game Controls*. In a room: Pause/Break and losing focus stop the clock, and the sound, recorded to a file, is silent meanwhile; the theme plays at the menu. The space bar bound to the click. Without a real controller, and sounds weren't listened to |
| January 2027 | English, one CD | Linux, against a recording of the original | The client's letter, the assignment and the choice of rooms: the same picture and colours. The flashlight in two rooms: the same size, edge and darkness. How loud sounds are, the theme's fade, and when the songs begin ([sound.md](systems/sound.md#sources-and-checks)) |
