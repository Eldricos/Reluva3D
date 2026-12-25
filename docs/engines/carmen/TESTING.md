# Carmen Sandiego: testing

## Automated checks

### Unit tests

`tests/engines/carmen/unit/`, a file per topic, each a suite
`carmen.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `carmen.unit.agents` | The roster's and the Hall of Fame's files, and damaged ones; names compared and put in order; an agent's floor; hiring and striking off, kept from one time to the next; a folder that can't be written in |
| `carmen.unit.career` | A solved case counted; every promotion with its test and texts; right, wrong and hidden answers, and five wrong ones; the leader and the Hall of Fame; retiring; a case saved, gone on with, given up, and damaged |
| `carmen.unit.cases` | Taking turns; the joins between the places; the trail, and clues at every rank; the last place, and who hides the thief; evidence and whom it fits; which thief comes when |
| `carmen.unit.chronoskimmer` | The Chronoskimmer opening; its menus by mouse and by keys; the scanner's object; henchmen and accomplices; computing, warrants and dossiers; another case; one won, and one lost in each way |
| `carmen.unit.controls` | What each key, mouse button and controller input gives, as bound at first and by the player; held arrows, and a pause letting go of them; the pointer by mouse and stick; typing |
| `carmen.unit.detection` | Finding a made-up release; not finding it without one of its files, nor taking it for a known one; what the known releases say of themselves; Verify Game Files naming what's missing or damaged |
| `carmen.unit.drawing` | Pictures drawn in each way and cut at the edges; text broken into lines and set in its area |
| `carmen.unit.pages` | The data viewer's pages from a made-up game: each key changing what's shown, texts cut into lines, sounds and tunes starting and stopping |
| `carmen.unit.pictures` | A picture in each of the five packings, and cut short or damaged; shapes; palettes and sets; the colours shown |
| `carmen.unit.playing` | On each device: which version of a sound plays, how long, what it stops, and how loud it is; turning the sound off and on; the same times without any output |
| `carmen.unit.program` | The font, texts, groups of them and menus, the pointer, the beep, the title's colours, the suspects, the hours and the animations from a made-up packed program; damaged ones refused |
| `carmen.unit.resources` | A resource file, with any byte of it wrong; texts written out with the dictionary and names; places whole, and with each part missing or wrong; what each resource of a made-up game is taken for |
| `carmen.unit.rooms` | Signing in at a desk by mouse and by keys, and going back; being hired; names that aren't taken; the developers' shortcut; a full roster; the roster's window with its pages, rows and buttons; the Lab, the Lounge and the Hall of Fame |
| `carmen.unit.saved_cases` | A saved case's bytes, there and back, and each thing in one that there can't be |
| `carmen.unit.screen` | Ticks, waits and what goes on meanwhile; leaving; banks of colours; changing screens; the pointer; animations and their sounds; random numbers |
| `carmen.unit.sounds` | The speaker's notes by how often their wave rises, digitised sounds and their rates, a tune, AdLib's instruments; damaged ones |
| `carmen.unit.tunes` | What AdLib's driver writes for notes, programs, exclusive messages and the volume; its voices; the tunes' tempo, waits and lost interrupts; the card sounding, and fading to silence |
| `carmen.unit.windows` | Choosing with the mouse and the keys, in both modes; turning the sound off and on; typing a line; a question's answers; messages; "press any key"; speech bubbles |

Unpacking a program is checked by `common.unit.dos_programs`.

### The basic engine test

`carmen.engine` (`tests/engines/carmen/engine.cpp`), without the game's
files, against its record (`data/engine-record.txt`): a made-up install is
found, and one of a release Reluva doesn't know is refused, saying so. The
made-up game, whose pictures are blocks of colour, is then played from its
title, by an empty roster, Personnel and the Chronoskimmer, to the way out,
with four cases: one won, with the test for a new rank, one with nobody
named, one with the wrong suspect, and one out of time. It has a checksum of
the screen at 42 moments,
the sounds playing at 17, and the roster's file, whose agent has solved one
case.

The buttons that win a case are for the test's seed: whatever changes what's
drawn at random before it changes them.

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
| `building` | Three games with one saves folder. An empty roster and Hall of Fame, a desk with no agents, Personnel, the desk and the Chronoskimmer opening and checking itself; then the roster again, a name that's on it, and a second agent hired; then the Lab, the Lounge and that one signing in. A checksum of all each showed, 22 screens, and the roster's file |
| `case` | A new agent's first four cases, ending as the engine test's do. Each press comes once the screen has been still for 8 seconds, so it doesn't depend on how long anything takes. A checksum of all it showed, 27 screens, and the roster's file |
| `saving` | Two games with one saves folder: a case saved after its first trip, then gone on with till the thief is found. A checksum of all each showed, 9 screens, the saved case and the roster's file |
| `career` | An agent's whole career, 80 cases, each solved (`reluva-tool carmen career`): the case each rank came at, a checksum of all it showed, the roster and the Hall of Fame. About half a minute |
| `viewer` | The data viewer's pages: a place, three pictures, a list of texts and the sounds (`reluva-tool carmen page`) |

Of `play`'s 15 screens, 10 are equal to photographs of the original, the
pointer left out. The other five have the title's stars and sparkles, or
the lights across the street, at another moment.

### What the automated checks don't cover

Playing the game in a window, with a real mouse and controller. How the
sounds sound to a person, in the game and in the data viewer.

## A playthrough by hand

1. Start it, and let the title go round once, from the crowns to the
   credits, with its tune. Click.
2. Call the lift with the button by its doors, and ride to every floor.
   Choose each door and sign: the records, Personnel, the four desks, the
   Lab, the Lounge and the Hall of Fame.
3. In Personnel, sign with a name, taking letters back; try one that's
   already on file, and Esc. Watch the Chronoskimmer open.
4. Solve a case: follow the clues, enter what's said of the thief, and
   compute until there's a warrant. Look at Travel's chart, the dossiers,
   and the scanner's object with its hints on the way.
5. Lose three: find the thief without a warrant, with one for somebody
   else, and run out of hours. Ask for a new case once in the middle, and
   go home after the last.
6. Leave the game and start it again. Sign in at the same agent's desk, then
   find them in the records and strike them off.
7. Save a case on its way, leave the game, start it again and go on with
   it. Save another, and ask for a new one instead.
8. Answer the question for a new rank, once wrong; then turn *Show
   Encyclopedia Answers* off in *Game Settings* and win a case up to the
   next one. An agent made with the developers' shortcut
   ([systems/building.md](systems/building.md#the-form)) has one case to go.
9. Catch the leader with an agent of rank 5, find them in the Hall of Fame,
   and retire one of rank 6.
10. Do 2, 4 and 6 with the arrow keys and Enter, then with a controller.
11. Press Tab twice, Ctrl+V, and Ctrl+S twice, with a ride between.
12. Leave the window for a while in the middle of a ride, and come back. Turn
    *Manual Pause* on in *Game Settings*, and pause a tune with Pause/Break.
13. Choose the street door: No, then Yes.
14. Do 1 to 4 again with each *Sound Device* in *Game Settings*.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | 1.1 | Linux, on a virtual screen | In Reluva's launcher, by sent clicks: Add Game on the game's folder, and on one without a file, which isn't taken; its name, drawn icon and details; Start, which then said it couldn't be played yet; Verify Game Files whole, and with one file away and one changed near its middle, both named. Not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | The data viewer, by sent keys: each page shown, moved through and left, and a speaker sound started, with no sound output to hear it on. Every picture looked at, as `carmen extract` writes them. Not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | The game started from the launcher, by sent clicks and keys: the title to its name, the hall, a ride to the lobby and the lab by mouse and to the lounge by arrow key, Tab, the street door with No and then Yes, and back to the launcher; Game Controls' list. Not with a controller, and not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen, its sound output kept in a file | *Sound Device* and its three choices in Game Settings. The game started as a Sound Blaster and as the PC speaker, by sent keys: the title's tune, which was the one `reluva-tool carmen play` writes, silence in the building, and the bell and the doors; Ctrl+S twice, with both messages. Not by ear, and not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | The game started from the launcher, by sent clicks and keys: an agent hired in Personnel, their name typed with a letter taken back, and the Chronoskimmer opening. Out by the street door, the launcher ended and started again: the agent in the records and on floor 2's duty roster, signed in, and given the Chronoskimmer. Not with a controller, not by ear, and not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | The game started from the launcher, by sent clicks: an agent hired, and four cases played by reading the screen as a player does. One won, by its clues to places and to the thief; one lost with nobody named, one with somebody else named, and one on trips till no hours were left. The dossiers, the scanner's object with both hints, and the trip home; the roster then had the agent with one case solved. Not with a controller, not by ear, and not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen | *Show Encyclopedia Answers* in Game Settings, on and off. The game started from the launcher, by sent clicks and keys, with made-up agents and saved cases one search from the end: a case gone on with and won, the question with its answer below, answered, and the new rank; another case, saved, and the game left. Started again with the option off: that one won, the question without its answer, five wrong ones, and the launcher back with the case not counted. Another agent caught the leader, went home, and was in the Hall of Fame. Not with a controller, not by ear, and not by a person |
| 2026-12-25 | 1.1 | Linux, on a virtual screen, its sound output kept in a file | The launcher checklist, by sent clicks and keys. *Manual Pause* on in Game Settings: a pause in the middle of the title held the picture, took no key or click, and went on where it was, its tune to a tenth of a millisecond; left with Ctrl+F5 while paused. Another window given the keyboard: held, and went on. A narrower window with bars above and below, fullscreen and back, and a screenshot. Choose moved to another key, with the mouse button then doing nothing. A backup made, the saves taken away, and restored the same. The game's folder renamed, and found with Locate Game. Play time and launches counted; the reasons in Reluva Capabilities. Not with a controller, not by ear, and not by a person |
