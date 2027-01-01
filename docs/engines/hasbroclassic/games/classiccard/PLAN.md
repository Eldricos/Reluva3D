# Parker Brothers Classic Card Games: plan

## Goal

The English Windows CD release played from its own files, as the original
plays: the logos and intro, signing in, choosing a character, all nine
games (Gin Rummy, Free Parking, Spades, Rack-O, Hearts, Rook, Cribbage,
Mille Bornes and Solitaire) with their variations and levels, computer
opponents, Hot Seat, the tutorials, high scores, saving and loading, the
music, voices and credits. Network play comes last.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, in the layout for a family
   of games
   ([DOCUMENTATION_STANDARD.md](../../../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one)),
   and these pages, with what the CD, an install and a trial of the
   program showed ([research/](research/README.md), [formats/](formats/)).
2. **Detection and import** (done): the English release recognised by
   `ClassicCard.exe` and `Menu/ClassicCard.mnu`, and imported from the CD,
   its image or an install into one folder
   ([systems/game-files.md](systems/game-files.md)), with InstallShield 5's
   cabinets read by
   [`src/common/installshield.cpp`](../../../../common/installshield.md#installshield-5).
   *Missing Content* tells of the movies and music when only the install
   is there.
3. **The shared stand-ins** (done): all but DirectPlay's from
   [the table](research/trial.md#what-the-emulator-lacked), each with unit
   tests and its page in `docs/common/x86/` brought up to date.
4. **The hosted game, with a gate** (done but for its gate's last part):
   the engine runs `ClassicCard.exe` on a thread of its own
   ([systems/running.md](systems/running.md)). Gate: every one of the nine
   games started from the launcher, at the right speed, with sound a
   person has listened to. The nine games start, by a game-files test, at the
   speed and with the sound of [recordings](research/recordings.md) of the
   original; a person has still to listen.
5. **Readers and the data viewer** (done): the pictures, the palette, the
   fonts, the menus, the texts and the sounds, each with a page in
   [`formats/`](formats/) and a reader checked on every one of its files;
   the viewer draws the menus with them, shows the pictures and texts, and
   plays the sounds and movies.
6. **The launcher's checklist** (done; [below](#the-launchers-checklist)), and
   the saves' layout as far as Continue Game needs it
   ([formats/sav.md](formats/sav.md), [formats/dat.md](formats/dat.md)).
7. **A full playthrough** (done but for [what needs a person](#the-playthrough)): each
   game played to its end at each level and in each variation, a saved
   game loaded back, high scores, tutorials, Hot Seat and the credits, by
   a checklist in `TESTING.md`, against the original running on Windows 95
   or 98, or recordings of it. A game-files test runs scripted routes
   through all nine.
8. **Network play** (done): `IDirectPlay4A` over the DirectPlay stand-in's own
   protocol, TCP/IP only, between two copies of Reluva. Modem, IPX and
   the MSN Gaming Zone stay out, and `KNOWN_DIFFERENCES.md` says so.

### The launcher's checklist

What [each item](../../../../launcher-integration.md#checklist) comes to:

| Item | State |
|---|---|
| Game details, icon, name and title | Done: `metadata/classiccard.ini`, from the credits, the CD's dates and the program's icon |
| Verify Game Files | Done: every file of the install, by size |
| Saves and backups | Done: `Player_Card9.dat` and `saved games/`, sent to the save path by the emulator's drives |
| Controls | Nothing to set: played with the mouse; keys are for typing names and the menus' shortcuts. Escape skips a movie |
| Several games | `runsSeveralGames` is on, as the engine is made for both collections |
| Discs Needed, Missing Content | Done: nothing is needed, and the movies and music are missing content |
| Import | Done |
| Options | Done: *Play Opening Movies*. Not `DirDrawFullScreen` or `DirDrawBitDepth`: only full screen at 256 colours draws properly |
| Documents | Done: `ReadmeCard.txt` |
| Players and joysticks | One, by the launcher's count: Hot Seat's players take turns with one mouse, so there are no controls to share out. No joystick is read. Over a network each has a copy, by the game's own screens |
| Continue Game | Done for all nine games, by [what the program's own buttons call](systems/running.md#continue-game) |
| Manual pause, frame rate | Done: Pause/Break, but not in a game over a network, which would hold up the others. No frame limit: the animations go by the program's turns, which it would slow down |

### The playthrough

By scripts, in Reluva, unless it says otherwise:

| Item | State |
|---|---|
| Each game to its end | All nine, by `hasbroclassic.gamedata.whole_<game>` |
| Each variation | Rack-O's three, Rook's three, with three players and with four, and both of Solitaire's, each won or lost |
| Each level | All four, in one game or another; not each game at each |
| A saved game loaded back | All nine ([TESTING.md](TESTING.md#the-game-files-test)) |
| High scores | Counted and shown ([systems/scores.md](systems/scores.md#high-scores)) |
| Tutorials | All nine play, and a click leaves them |
| Hot Seat | Cribbage to its end, two people taking turns |
| Over a network | Each of the eight games joined and played by two copies on one computer, Cribbage to its end; in Free Parking the scores can come apart; not on two ([systems/network.md](systems/network.md#sources-and-checks)) |
| Credits | Shown, and scrolled as far as the Operation heading |
| Against the original | Speed, pictures and sound, by [recordings of each game](research/recordings.md) |
| By a person, with the sound | Not done |

### Open questions

- **Other releases.** Only this English one has been seen. A patch, a
  re-release or another language needs its own entry.
- **The board games.** Adding them needs a copy of *Milton Bradley Classic
  Board Games*; most of this work should carry over *(inferred)*.
- **The debug runtime** checks its memory all the time (`HeapValidate`,
  `IsBadReadPtr`). It costs little so far, and stays an easy place to
  save time if a slower machine needs it.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Run the game's own program in the x86 emulator, as Ultimate Yahtzee, SimAnt and LEGO Island do; don't rewrite it natively, as Clue was | The [trial](research/trial.md) already reaches play in all nine games with few stand-ins, all of them shared code. Nine rule sets, each with its computer players, are in about 1.7 MB of unoptimised code: rewriting them would take far longer, and any slip would change how the opponents play. Hosted, they play as the original by construction. The readers of phase 5 keep a native engine possible |
| December 2026 | An engine for a family of games, `hasbroclassic`, with this game as `classiccard` and `classicboard` kept for the board games | The program holds both games' code. The names are the original's own: `ClassicCard`, `ClassicBoard`, the `Classic` registry key, and *Hasbro Classic Games* in a comment of `Menu/dialogs.inc`. The engine isn't named after Random Games: that its other Hasbro games share this code is only a guess |
| December 2026 | An import keeps the CD's files in a folder of their own beside the install, given to the program as drive D: | Both have a `Wav` folder, with different files, and the program looks for its CD by searching the drives |
| December 2026 | Only the movies the card games play are imported | The board games' eight are 136 MB of the 340. The program names both games' movies, but its code picks the card games' alone ([game-files.md](systems/game-files.md#the-movies-it-plays)), and only those were seen asked for |
| December 2026 | An install plays with no CD, without the movies and the music, and the launcher says they're missing | The program stops without the CD's `Classic.pal`, but only opens it, so any file does ([running.md](systems/running.md#without-the-cds-files)). The nine games are whole in the install, and a player may have no more than that |
| December 2026 | Full screen DirectDraw at 800 by 600 in 256 colours, whatever the player's window is | It's what the program was made for, and the cheapest to run; Reluva scales the picture |
| December 2026 | `Autorun.exe`, `PBUninst.exe`, `ToggleDirectDraw.exe`, the CD's DirectX and Windows' DLLs aren't imported or run | The launcher and Reluva's stand-ins replace them |
