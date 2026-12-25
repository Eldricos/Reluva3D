# Carmen Sandiego: testing

## Automated checks

### Unit tests

`tests/engines/carmen/unit/`, a file per topic, each a suite
`carmen.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `carmen.unit.agents` | The roster's and the Hall of Fame's files, and damaged ones; names compared and put in order; an agent's floor; hiring and striking off, kept from one time to the next; a folder that can't be written in |
| `carmen.unit.controls` | What each key, mouse button and controller input gives, as bound at first and by the player; held arrows; the pointer by mouse and stick |
| `carmen.unit.detection` | Finding a made-up release; not finding it without one of its files, nor taking it for a known one; what the known releases say of themselves; Verify Game Files naming what's missing or damaged |
| `carmen.unit.drawing` | Pictures drawn in each way and cut at the edges; text broken into lines and set in its area |
| `carmen.unit.pages` | The data viewer's pages from a made-up game: each key changing what's shown, texts cut into lines, sounds and tunes starting and stopping |
| `carmen.unit.pictures` | A picture in each of the five packings, and cut short or damaged; shapes; palettes and sets; the colours shown |
| `carmen.unit.playing` | On each device: which version of a sound plays, how long, what it stops, and how loud it is; turning the sound off and on; the same times without any output |
| `carmen.unit.program` | The font, a text, the pointer, and the title's colours and animation from a made-up packed program; damaged ones refused |
| `carmen.unit.resources` | A resource file, with any byte of it wrong; texts written out with the dictionary and names; places whole, and with each part missing or wrong; what each resource of a made-up game is taken for |
| `carmen.unit.screen` | Ticks, waits and what goes on meanwhile; leaving; banks of colours; changing screens; the pointer; animations; random numbers |
| `carmen.unit.sounds` | The speaker's notes by how often their wave rises, digitised sounds and their rates, a tune, AdLib's instruments; damaged ones |
| `carmen.unit.tunes` | What AdLib's driver writes for notes, programs, exclusive messages and the volume; its voices; the tunes' tempo, waits and lost interrupts; the card sounding, and fading to silence |
| `carmen.unit.windows` | Choosing with the mouse and the keys, in both modes; turning the sound off and on; a question's answers; messages; "press any key"; speech bubbles |

Unpacking a program is checked by `common.unit.dos_programs`.

### The basic engine test

`carmen.engine` (`tests/engines/carmen/engine.cpp`), without the game's
files, against its record (`data/engine-record.txt`): a made-up install is
found, and one of a release Reluva doesn't know is refused, saying so. The
made-up game, whose pictures are blocks of colour, is then played from its
title to the way out, with a checksum of the screen at 14 moments, and the
sounds playing at 14.

### The game-files test

```sh
RELUVA_CARMEN=/path/to/carmen ctest --test-dir build -R '^carmen\.gamedata' --output-on-failure
```

| Step | What it does |
|---|---|
| `release` | Recognises the release (`reluva-tool detect`), and verifies its files (`reluva-tool verify`) |
| `program` | The program's texts and its font (`reluva-tool carmen texts`, `carmen font`) |
| `resources` | Every resource read to its exact end (`reluva-tool carmen check`) |
| `sound` | What every tune writes to AdLib's chip, by checksum (`reluva-tool carmen tunes`); and the sounds playing at 17 moments of the title and two rides, on each device |
| `play` | The game played from its title (`reluva-tool carmen play`): the hall, every floor, the question at the street door and two keys' messages; a checksum of all it showed, and 15 screens |
| `viewer` | The data viewer's pages: a place, three pictures, a list of texts and the sounds (`reluva-tool carmen page`) |

Of the 15 screens, 10 are equal to photographs of the original, the
pointer left out. The other five have the title's stars and sparkles, or
the lights across the street, at another moment.

### What the automated checks don't cover

Playing the game in a window, with a real mouse and controller. How the
sounds sound to a person, in the game and in the data viewer.

## A playthrough by hand

As far as the game goes:

1. Start it, and let the title go round once, from the crowns to the
   credits, with its tune. Click.
2. Call the lift with the button by its doors, and ride to every floor.
   Choose each door and sign.
3. Do the same with the arrow keys and Enter, then with a controller.
4. Press Tab twice, Ctrl+V, and Ctrl+S twice, with a ride between.
5. Leave the window for a while in the middle of a ride, and come back.
6. Choose the street door: No, then Yes.
7. Do 1 and 2 again with each *Sound Device* in *Game Settings*.

The order a player meets the rest in is in
[PLAN.md](PLAN.md#how-a-game-goes).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's launcher, by sent clicks: Add Game on the game's folder, and on one without a file, which isn't taken; its name, drawn icon and details; Start, which then said it couldn't be played yet; Verify Game Files whole, and with one file away and one changed near its middle, both named. Not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | The data viewer, by sent keys: each page shown, moved through and left, and a speaker sound started, with no sound output to hear it on. Every picture looked at, as `carmen extract` writes them. Not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | The game started from the launcher, by sent clicks and keys: the title to its name, the hall, a ride to the lobby and the lab by mouse and to the lounge by arrow key, Tab, the street door with No and then Yes, and back to the launcher; Game Controls' list. Not with a controller, and not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen, its sound output kept in a file | *Sound Device* and its three choices in Game Settings. The game started as a Sound Blaster and as the PC speaker, by sent keys: the title's tune, which was the one `reluva-tool carmen play` writes, silence in the building, and the bell and the doors; Ctrl+S twice, with both messages. Not by ear, and not by a person |
