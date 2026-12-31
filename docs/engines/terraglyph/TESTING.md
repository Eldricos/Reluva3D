# TerraGlyph: testing

## Automated checks

### Unit tests

`tests/engines/terraglyph/unit/`, a file per topic, each a suite
`terraglyph.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `terraglyph.unit.detection` | The game found by its files' names as an unknown release, and `Scooby.exe` without `object.ini` (Jinx at the Sphinx's, say) not taken for it |
| `terraglyph.unit.controls` | The controls Game Controls lists, as the game has them and rebound: the mouse's button and Escape given by the inputs bound to them, a stick moving the pointer, nothing moved by a stick held as the game starts, and keys let go when the window loses focus |
| `terraglyph.unit.import` | Importing from a copy of the CD, its image, and an install with the CD added: what goes where, what stays behind, and a CD copy without `phantom.cd` taken only as an install; an install without its CD's files refused (Discs Needed); Verify Game Files on a made-up import, whole and with a file missing |
| `terraglyph.unit.art` | An art file built in the test: its blocks and directory, the animations of two objects whose keys are alike told apart by name, an object's animations, pictures and hit areas, a frame's literals and runs and its colours, a room's objects and background, and files refused |
| `terraglyph.unit.sounds` | A sound file built in the test: its table and names, each sound's header and lips, the samples as written and as the game reads them, where that is with more lips than a block holds, and files refused |
| `terraglyph.unit.text` | The language file's own example, its comments, numbers and trimmed lines; `object.ini` read as Windows reads it, its kinds, names in any case, a key or section given twice |

### The basic engine test

`terraglyph.engine` (`tests/engines/terraglyph/engine.cpp`), without the
game's files: a small install of its own, taken through what playing
does, against its record (`data/engine-record.txt`).

### The game-files test

`terraglyph.gamedata.<step>`, run when `RELUVA_PHANTOM` names an import
of the game, or the launcher has it (`tests/engines/terraglyph/gamedata.cmake`;
see [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests)). Each step
runs `reluva-tool terraglyph` commands and compares what they print, and
the pictures and sound they write, with the step's record in
`tests/engines/terraglyph/data/gamedata/english/`:

| Step | What it runs |
|---|---|
| `release` | The game recognised as the English release |
| `files` | The folder's files and sizes |
| `sounds` | Every sound of the three files listed with its header; Shaggy's voice in the Guest Book written as the game plays it |
| `art` | Every background and frame drawn; the rooms, objects and animations named; the drawbridge and the knight's frames written |
| `text` | The language file's messages; `object.ini`'s objects, checked against the art file |
| `viewer` | Each of the data viewer's pages, after a few keys: the drawbridge a second on, the knight drinking, a voice, `object.ini` |

The records were made on Linux from the English CD imported. To make
another release's, run with `RELUVA_GAMEDATA_UPDATE=1`, then check the
pictures in the build's `gamedata/terraglyph/` folder.

### What the automated checks don't cover

The program needs the game's files, and the game-files test reads them
without running it, so nothing of its play is checked automatically, nor Verify Game Files on the release's own files.
The launcher's own checks of the game, in `gui.unit.library_maintenance`,
take its details, its icon, its name, its controls' group and its
reasons for what it doesn't offer. In the launcher's window, every
item but one has been tried by hand (below): the controls from a
controller are yet to be, as the virtual display had none, and the
container no `uinput` to make one; `terraglyph.unit.controls` checks a
stick moving the pointer, on made-up input. Where the launcher asks
for a folder, the runs answered with a stand-in for `zenity`, the
program SDL asks, which printed the folder; what the launcher does with
it is its own. The stand-ins it needed are checked by
`common.unit.windows` and `common.unit.windows_more`, and the player
with a folder it can't run, and the registry kept in the save folder, by
`terraglyph.unit.player`.

## A playthrough by hand

Play it from the launcher, or, with no window, with the developer
tool. Signing in as SCOOBY and choosing *Spooky*:

```bash
build/reluva-tool terraglyph play <import folder> -for 110 -save <folder> -shots <folder> -click 47@250,425 -click 48@105,390 -click 49@70,425 -click 50@70,425 -click 51@70,390 -click 52@475,425 -click 55@580,330 -click 75@100,420
```

The frames should show The Learning Company's logo, Warner Bros.',
TerraGlyph's, the title, the Guest Book with the name spelt, the choice
of how hard, and then the opening film; the save folder should hold
`SCOOBY.sav` ([systems/running.md](systems/running.md#how-far-it-gets)).

On past the film, the first room's flags are chosen at random, so play
it by hand: run with `-for 3000 -input <file>` as well, look at the
newest frame, and add lines to the file as you go:

1. about two minutes in, at the drawbridge, a `click` on each pole's
   flag (x 220, 320, 410, 480; y 250 to 262) until they match the
   castle's, four seconds apart;
2. `click 200,440` on the box of Scooby Snacks, then `click 515,300`
   on Shaggy;
3. `move 320,200`, then `click 322,200` on the fallen door.

The gang should walk into the town
([systems/running.md](systems/running.md#how-far-it-gets)).

To record the sound, add `-wav <file>`: it should hold the logos'
music, the voices in the Guest Book, and the films' sound, with no gaps
but between the logos
([systems/running.md](systems/running.md#how-far-it-gets)).

To check a save loads, run again with the same `-save` folder and no
`-click`s: `click 238,198` on SCOOBY in the Guest Book, then
`click 580,330` on *Play*. It should go straight to the room the save
was made in.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | English, GSP CD | Linux | `reluva-tool import` on the CD's image, and `reluva-tool detect` on the result: the English release found |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph run` on the import: the logos, the title and the Guest Book shown |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on the import: signed in as SCOOBY, *Spooky* chosen, the opening film shown, `SCOOBY.sav` written |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play -input` on the import: the drawbridge's flags matched, a snack given to Shaggy, and the gang through the fallen door into the town |
| December 2026 | English, GSP CD | Linux, the launcher on a virtual display (Xvfb) | The library lists the game by its name with `Scooby.exe`'s icon; the details panel shows its record; More's Verify Game Files finds every file whole; Game Controls lists the six controls with their defaults |
| December 2026 | English, GSP CD | Linux, `reluva` on a virtual display (Xvfb) | Started from the launcher: the logos, the title and the Guest Book; a click on the alphabet's S wrote S, and C typed wrote C. With Click / Drag bound to Space, the mouse's click did nothing and Space wrote S. The save went to the launcher's folder for the game |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph eng-strings`: the ten messages; `ini-objects` with the art file: 241 objects, 17 names the art file doesn't have |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph art-check`: every room's background and object's frame drawn, 5,810 in all; the rooms' backgrounds and the knight's frames looked at |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph dat-list` on the three sound files: all 1,067 sounds read; `dat-sound` on Shaggy's voice in the Guest Book, which a recording of a run matched up to where the game stops reading it |
| December 2026 | English, GSP CD | Linux | Verify Game Files on a copy of the import with `BK.025` taken away and `SFX.DAT` cut short: both named |
| December 2026 | English, GSP CD | Linux, `reluva` on a virtual display (Xvfb) | F12 in the Guest Book saved its picture to the game's `screenshots` folder. With another window focused, the game was dimmed and its threads held (no time used in 5 s); focused again, it went on, and a click wrote a letter. Quit and *Yes!* in the game went back to the launcher, which showed when it was last played and for how long, more after a second session |
| December 2026 | English, GSP CD | Linux, the launcher on a virtual display (Xvfb) | Backup Game with a save in the game's folder, the save deleted, then Restore Backup: the save came back the same, and the game's Guest Book listed its player. With the game's folder moved, its entry showed Locate Game, which took the new folder and kept its settings and play history |
| December 2026 | English, GSP CD | Linux, the launcher on a virtual display (Xvfb) | Add Game on a folder with only the program, `binkw32.dll` and `object.ini`: Discs Needed, with the engine's reason. Add Disc with the CD's copy imported the game, 66 files of 516 MB, as a second entry, whose Verify Game Files found every file whole |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play -input` on the import: on from the town into the hall of doors, the armoury (the duster taken), the throne room (given to Jane) and the dining room; then a new run on that save, SCOOBY picked and *Play*, straight to the throne room |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play -input` on the throne room's save: on to the dining room, Maria's trays balanced (each dish let go above its tray), Maria added to the suspects, `MariaPuzzle=Yes` saved |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play -every 100 -input` on the dining room's save: the cheeseburger, two rounds of the snack game (8 snacks), Ewan's three questions, the storage room's shield and screwdriver, and its door opened |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` with `down`/`up` input on the second arena's save: Brad's armour pulled off, Brad a suspect, the shield given and the mirror taken |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on: the mirror put in the Royal Gallery's big mirror, a snack given to Shaggy, the gang into the magic mirror room, and the fourth camera's film of the skulls watched (`SkullMovie=Yes`) |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on: the other three cameras, back through the mirror, the jester's poem (`Suspect3=JESTER`) and the red ball found in the gallery (`RedBallFound=Yes`) |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on: the red ball taken by the jester, the gardener's crest (`CrestPuzzle=Yes`), the garden and into the hedge maze (`MazeEntered=Yes`) |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on the maze's save: through the hedge maze to its centre, the shears, the fountain's tokens for the cheeseburger, below the balcony, and the blue ball found and given to the jester (`BlueBallTaken=Yes`) |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on: the sports bottle bought and filled with grease, the armoury's pedestal moved, the rope, the shears sharpened, the thorns cut, and the balcony, the wizard's library and the princess's bedroom reached |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` with `-trace` on: the spell book, the skull shelf (`SkullPuzzle=Yes`), the wizard's game played by a script to the end of its music, the maze map, the well and the yellow ball (`YellowBallTaken=Yes`) |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on, to the end: the rope down the well, the ruby, the throne's passage, two snacks for the gargoyle's fire, the treasury and the final clue (`FinalClue=Yes`), Ewan accused, his unmasking and the credits, then back to the guest book |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` from the treasury's save: Brad accused instead, Ewan unmasked with the other set of scenes, the credits, the save deleted; then a new game at *Spooktacular* begun (`Difficulty=2`), to the drawbridge |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` at *Spooktacular*, from the drawbridge to the credits: every puzzle of the easy route, with the maze walked by script, four snacks for the gargoyle's fire, and Ewan accused |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` at *Spookier*, from the drawbridge to the credits: every puzzle of the route, three snacks each for the mirror and the gargoyle's fire, and Ewan accused |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` at *Spooky*, a new game that drew the jester: every puzzle, his four clues and a red herring, the jester accused and unmasked, the credits |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` at *Spooky*, a new game that drew Brad: every puzzle, his four clues and a red herring from Brad himself, Brad accused and unmasked, the credits |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` at *Spooky*, a new game that drew the wizard: every puzzle, his four clues and a red herring from the wizard himself, three new questions from Ewan, the wizard accused and unmasked, the credits |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` at *Spooky*, a new game that drew Maria: every puzzle, her four clues and a red herring from Maria herself, three more of Ewan's questions, Maria accused and unmasked, the credits |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play -wav` on the import, from the logos to the opening film: voices and music found sample for sample in `VOICE.DAT` and `MUSIC.DAT`, a voice line followed with no slips; the Guest Book's 25 s listened to, and right |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play -save` twice on one folder: `registry.txt` written with `FBFTitleMovies=Yes`, and on the second run Escape skipped both logos and the title, the Guest Book by 7 s; with `AbortMovies=On` in a `Scooby.ini` there, Escape skipped the opening film too |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on eight new games, the drawbridge's first flag clicked once, 0.2 s to 11 s after the room came: it turned each time; a second click a second later did nothing, one two seconds later turned it |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` with `-trace` on the wizard's game, played by the script with its bottles in the room's order: every row right, no wrong click, the snacks from 7 to 19 |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` on eight new games with the opening film watched through, the first flag clicked once: no click in the gang's lines at the room's start turned it, and every one after them did; with the film skipped, their lines skipped by Escape |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play` with the registry kept, Space pressed at 3 s, 5 s and 7 s: each skipped a logo film |
| December 2026 | English, GSP CD | Linux | A longplay of the original on Windows (YouTube, `lOh_45DBjPo`) against Reluva: the drawbridge's picture, colours and places alike; its pointer shown as the gang's lines end; voice over music within 2 dB; one glass a phrase in a lost wizard's game; `BK.057` for the poem as the blue ball is found; six rooms drawn from the file, two layered otherwise |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play -trace` on the drawbridge and the dining room as they loaded, each object's key and parent logged; the data viewer's rooms, drawn in the program's order, against the longplay's closest frame of each: all 35 it shows comparably layered alike |
| December 2026 | English, GSP CD | Linux | `reluva-tool terraglyph play -shots` from saves and a new game, to the screens built mostly in code: twelve against the data viewer, all layered alike after Brad's armour and the options' swords were added; Brad's pieces restacked as the room loads, traced with `-trace`, their keys following the *Spookier* list in the code |
| December 2026 | English, GSP CD | Linux | The longplay's films, music and puzzles: its frames matched with every film's decoded by FFmpeg, its sound with every track by cross-correlation; the opening film, `-shots` and `-wav` on one clock, against FFmpeg's; the music's turn from a dining-room save; Brad's armour pulled; the longplay's Ewan, trays, snack game and ending |
| December 2026 | English, GSP CD | Linux | The longplay's frames that matched no room: 96% match a room's background or a film's frame at its full rate; the rest are the title, conversations' close-ups, fades and the uploader's own intro. Ewan's close-up opened from a kitchen save and compared with the longplay's |
| December 2026 | English, GSP CD | Linux | The ghost brought by clicks in the first arena, its chase in `ROOM_Ghost_Spot` and the town after, compared with the longplay; `ROOM_Cheat` opened by F12 with `CheatRoom=On`, a fingerprint's room name read and the room reached |
| December 2026 | English, GSP CD | Linux | The open items settled from the code: the drawbridge flags' clicks (the pointer held on a flag, how often it was found), the mirror's snacks by the saves, the keys and buttons the program asks for (a right click in the menus, Delete in the Guest Book), the lips' rate and the volume byte |
| December 2026 | English, GSP CD | Linux | The cheat room's room names in the TrueType font Windows would choose, Liberation Mono Bold here |
| December 2026 | English, GSP CD | Linux | The pointer's tests traced (hit areas, frames' pixels and outlines); the poem's films and the quoted lines put through Whisper's small, medium and large models |
