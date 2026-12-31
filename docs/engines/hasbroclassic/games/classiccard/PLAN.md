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
3. **The shared stand-ins** (next): all but DirectPlay's from
   [the table](research/trial.md#what-the-emulator-lacks), a commit each,
   on `common/` branches or this one, each with unit tests and its page
   in `docs/common/x86/` brought up to date.
4. **The hosted game, with a gate:** the engine runs `ClassicCard.exe` on
   a thread of its own: frames, mouse and keys, sound, the CD as drive
   D:, the registry's settings, and everything it writes under the save
   path. The program redraws over 800 times a second in the trial and
   never sleeps, so the host paces it. Gate: every one of the nine games
   started from the launcher, at the right speed, with sound a person
   has listened to. A `reluva-tool` command runs it with a script of
   clicks and says how far it gets.
5. **Readers and the data viewer:** `.obj`/`.spr` pictures, the palette,
   fonts, menus, strings and the sound index, each with a page in
   `formats/`; the viewer shows pictures, plays sounds and movies, and
   lists the menus. The trial readers show the layouts are right; the
   code is written fresh. This can go alongside phase 4.
6. **The launcher's checklist** ([below](#the-launchers-checklist)), and
   the saves' layout as far as Continue Game needs it.
7. **A full playthrough:** each game played to its end at each level and
   in each variation, a saved game loaded back, high scores, tutorials,
   Hot Seat and the credits, by a checklist in `TESTING.md`, against
   the original running on Windows 95 or 98, or recordings of it. A
   game-files test runs scripted routes through all nine.
8. **Network play:** `IDirectPlay4A` over the DirectPlay stand-in's own
   protocol, TCP/IP only, between two copies of Reluva. Modem, IPX and
   the MSN Gaming Zone stay out, and `KNOWN_DIFFERENCES.md` says so.

### The launcher's checklist

What [each item](../../../../launcher-integration.md#checklist) should come to:

| Item | Plan |
|---|---|
| Game details, icon, name and title | Done: `metadata/classiccard.ini`, from the credits, the CD's dates and the program's icon |
| Verify Game Files | Done: every file of the install, by size |
| Saves and backups | `Player_Card9.dat` and `saved games/`, sent to the save path by the emulator's drives |
| Controls | Played with the mouse; keys are for typing names and the menus' shortcuts. *None: its controls are fixed*, unless phase 4 finds more |
| Several games | `runsSeveralGames` is on, as the engine is made for both collections |
| Discs Needed, Missing Content | Done: nothing is needed, and the movies and music are missing content |
| Import | Done |
| Options | Skip the movies. Not `DirDrawFullScreen` or `DirDrawBitDepth`: only full screen at 256 colours draws properly |
| Documents | Done: `ReadmeCard.txt` |
| Players and joysticks | `localPlayers` for Hot Seat's most; no joystick is read |
| Continue Game | `resumeRestriction` at first. The [numbers on the command line](research/program.md#its-developers-ways-in) or scripted clicks may make it possible |
| Manual pause, frame rate | Pause is safe in play with no network. The frame limit waits for phase 4: the animations' timing has to be checked first |

### Open questions

- **What the program does without a movie or a tune.** An install alone is
  to play without them (a [decision](#decisions)). If the program stops
  at one that's missing, phase 4's host has to answer for it.
- **Other releases.** Only this English one has been seen. A patch, a
  re-release or another language needs its own entry.
- **The board games.** Adding them needs a copy of *Milton Bradley Classic
  Board Games*; most of this work should carry over *(inferred)*.
- **The original's timing.** The animation speeds, the computer players'
  delays and the sound levels need a recording of the original, or it
  running on Windows 98, to compare with.
- **The debug runtime** checks its memory all the time (`HeapValidate`,
  `IsBadReadPtr`). It costs little so far, and stays an easy place to
  save time if a slower machine needs it.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Run the game's own program in the x86 emulator, as Ultimate Yahtzee, SimAnt and LEGO Island do; don't rewrite it natively, as Clue was | The [trial](research/trial.md) already reaches play in all nine games with few stand-ins, all of them shared code. Nine rule sets, each with its computer players, are in about 1.7 MB of unoptimised code: rewriting them would take far longer, and any slip would change how the opponents play. Hosted, they play as the original by construction. The readers of phase 5 keep a native engine possible |
| December 2026 | An engine for a family of games, `hasbroclassic`, with this game as `classiccard` and `classicboard` kept for the board games | The program holds both games' code. The names are the original's own: `ClassicCard`, `ClassicBoard`, the `Classic` registry key, and *Hasbro Classic Games* in a comment of `Menu/dialogs.inc`. The engine isn't named after Random Games: that its other Hasbro games share this code is only a guess |
| December 2026 | An import keeps the CD's files in a folder of their own beside the install, given to the program as drive D: | Both have a `Wav` folder, with different files, and the program looks for its CD by searching the drives |
| December 2026 | Only the movies the card games play are imported | The board games' eight are 136 MB of the 340. The program names both games' movies, but its code picks the card games' alone ([game-files.md](systems/game-files.md#the-movies-it-plays)); a playthrough is to confirm it |
| December 2026 | An install plays with no CD, without the movies and the music, and the launcher says they're missing | The program stops without the CD's `Classic.pal`, but the file is empty: phase 4's host gives it one of its own. The nine games are whole in the install, and a player may have no more than that |
| December 2026 | Full screen DirectDraw at 800 by 600 in 256 colours, whatever the player's window is | It's what the program was made for, and the cheapest to run; Reluva scales the picture |
| December 2026 | `Autorun.exe`, `PBUninst.exe`, `ToggleDirectDraw.exe`, the CD's DirectX and Windows' DLLs aren't imported or run | The launcher and Reluva's stand-ins replace them |
