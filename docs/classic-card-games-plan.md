# Parker Brothers Classic Card Games: plan

## Goal

The English Windows CD release played from its own files, as the original
plays: the logos and intro, signing in, choosing a character, all nine
games (Gin Rummy, Free Parking, Spades, Rack-O, Hearts, Rook, Cribbage,
Mille Bornes and Solitaire) with their variations and levels, computer
opponents, Hot Seat, the tutorials, high scores, saving and loading, the
music, voices and credits. Network play comes last.

No engine code is written yet. This page becomes the game's `PLAN.md` in
the engine's folder in [phase 1](#phases).

## What was found

From the CD image and an install of it. **Confidence:** confirmed unless
marked.

### The release

| | |
|---|---|
| Title | *Parker Brothers Classic Card Games*, Hasbro Interactive, 1999; developed by Random Games Inc. (`Data/Credits.dat`) |
| CD | label `PBCLASSIC`, one data track, 464,691,200 bytes, mastered 13 March 1999 |
| Program | `ClassicCard.exe`, 1,823,744 bytes, MD5 `0efda4de9de6041dadf020dcef5764c5`, linked 9 March 1999, 32-bit, built with Visual C++ 5 and its debug runtime, linked in statically |
| Install | 329 files, 78 MB: `Anim`, `Data`, `Fonts`, `Menu`, `Sounds`, `Wav` |
| Only on the CD | 20 Smacker movies (`Ace Smacks/`, 340 MB), 6 music tracks (`Wav/`, 67 MB), and `Classic.pal`, an empty file the program knows the CD by |

### It's one of two games

`ClassicCard.exe` also holds the code of a sister game, *Milton Bradley
Classic Board Games*: names of its pictures, its games and its source
files, for Backgammon, Checkers, Chess, Connect 4, Dominoes, Parcheesi
and Pente. One flag (`0x7028cc`) picks `ClassicCard.mnu` or
`ClassicBoard.mnu` (`0x561519`) *(from the code)*. The setup script names
`ClassicBoard.exe`, and this CD carries the board games' movies too. The
rest of the board games' files aren't on it, so that game can't be tried
from this CD.

### The program runs in the x86 emulator

A throwaway host, outside the repository, ran the unchanged
`ClassicCard.exe` in [the x86 emulator](common/x86/README.md) with the
stand-ins there are, and a few missing ones filled in roughly:

| Tried | Result |
|---|---|
| Logos and intro movies | Play, through the game's own `SMACKW32.DLL` run in the emulator |
| Signing in, characters, choosing a game | Work |
| Single Player, all nine games | Each deals, and waits for the player; in Gin Rummy, Mille Bornes, Rook, Spades and Free Parking the computer's players were seen to play or bid |
| The **?** menu, and saving a game | Work: "Your game has been saved" |
| Sound | Music and effects reach the mixer; nobody has listened to them |
| Hot Seat | Its set-up screen opens |
| `UseDirDraw` off | Draws the same through GDI, at several times the work |
| DirectDraw in a window | Garbled: the program expects a desktop of 256 colours |
| Loading a saved game, a game played to its end, the tutorials, network play, running with no CD | Not tried |

### What the emulator lacks

Each is shared code, to be written from Microsoft's published
documentation, with tests of its own:

| Missing | What the game does with it |
|---|---|
| DirectDraw's class through `CoCreateInstance`, giving the interface asked for | Makes `IDirectDraw2` this way (`0x40512b`), then calls its `Initialize`. Only its functions, `DirectDrawCreate` and `DirectDrawCreateEx`, are there now |
| WINMM's memory files: `mmioOpenA` with no file name, and `mmioWrite` | Unpacks every sound effect from one memory file into another (`0x578d53`, `0x5791a8`). Without them each game stops as it starts |
| `IsChild`, `PtInRect` (32-bit), `RegQueryInfoKeyA`, `GetProfileIntA`, `WriteProfileStringA`, the clipboard's functions, comdlg32's two file dialogs | The menus call `PtInRect` all the time; the dialogs and the clipboard were never reached |
| `IDirectPlay4A`, and `DirectPlayCreate` (`DPLAYX.dll` by number, 1) | Lists the kinds of connection. Without it only Hot Seat can be chosen |
| InstallShield 5 cabinets | The CD's files are in them; [`installshield.cpp`](common/installshield.md) reads version 7's |

### The files

| Files | What they are | How sure |
|---|---|---|
| `.obj`, `.spr` | Pictures: a table of offsets, then run-length rows of 256 colours | Confirmed: a trial reader unpacks all 21,187 to their last byte |
| `Classic.col` | The palette: 8 bytes, then 256 colours | Confirmed |
| `.mnu`, `.inc` | The menus, as commented text: 93 menus, 886 parts | Confirmed as text; what each field does is inferred |
| `.eng`, `Credits.dat`, `charsound.dat`, `.fnt` | Text: strings, credits, which voice a character's expression has, a font's letters | Confirmed as text |
| `classic.ds`, `classic.dwd` | About 160 sound effects in Microsoft ADPCM, and their index: 2,048 entries of 204 bytes | Confirmed |
| `Player_Card9.dat`, `saved games/<player>.<game>` | Players, and one saved game for each player and game (`.sol` for Solitaire) | Seen, not traced; layouts unknown |
| `Card/data1.cab`, `Shared/data1.cab` | InstallShield 5 cabinets, their header inside | Confirmed: a trial reader takes out all 331 files; 326 are the install's, byte for byte, and the other 5 are Windows' own DLLs, which the install doesn't keep |

No public write-up of the `.obj`, `.mnu` or `.ds` files was found. All of
it was worked out from the files, and from the program's own code where
an address is given.

### Settings and the CD

The program reads `HKEY_LOCAL_MACHINE\Software\Hasbro Interactive\Classic`:
`UseDirDraw`, `DirDrawFullScreen` (`TRUE` or `FALSE`), `DirDrawBitDepth`,
`Display Resolution` (as `800 x 600`) and `Multimode`. With no
`Display Resolution` it asks for a screen of -1 by -1 and draws nothing,
so the host always gives one. It looks through every drive for
`Classic.pal`, C: first, and keeps the path it found in `PALFILE`.

Two developers' files help testing: `nomovies.txt` in the program's folder
skips the movies, and `quickgame.txt` (three numbers) starts a game
directly *(from the code; only the first was tried)*.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): `cmake/NewEngine.cmake` makes
   `hasbroclassic`, its docs in the layout for a family of games, with
   this game as `classiccard`. This page moves there; the findings above
   go to its `research/`, `formats/` and `REVERSE_ENGINEERING.md`.
2. **Detection and import:** `kVariants` keyed on `ClassicCard.exe` and a
   data file. InstallShield 5 in `src/common/installshield.cpp`, with
   tests that build a cabinet of their own. *Import Game...* from the CD,
   its image or an install, into one folder: the install, and beside it
   the CD's movies, music and `Classic.pal`. *Missing Content* tells of
   the movies and music when only the install is there.
3. **The shared stand-ins:** all but DirectPlay's from
   [the table](#what-the-emulator-lacks), a commit each, on `common/`
   branches or this one, each with unit tests and its page in
   `docs/common/x86/` brought up to date.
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

What [each item](launcher-integration.md#checklist) should come to:

| Item | Plan |
|---|---|
| Game details, icon, name and title | `metadata/classiccard.ini`, from the credits, the CD's dates and the program's icon |
| Verify Game Files | The program, `Classic.col`, `classic.ds`, `classic.dwd` and each folder's count, by size and MD5; tested on a made-up install |
| Saves and backups | `Player_Card9.dat` and `saved games/`, sent to the save path by the emulator's drives |
| Controls | Played with the mouse; keys are for typing names and the menus' shortcuts. *None: its controls are fixed*, unless phase 4 finds more |
| Several games | `runsSeveralGames` stays off until the board games are added |
| Discs Needed, Missing Content | Nothing needed if the install plays alone (an [open question](#open-questions)); movies and music as missing content |
| Import | Phase 2 |
| Options | Skip the movies. Not `DirDrawFullScreen` or `DirDrawBitDepth`: only full screen at 256 colours draws properly |
| Documents | `ReadmeCard.txt` |
| Players and joysticks | `localPlayers` for Hot Seat's most; no joystick is read |
| Continue Game | `resumeRestriction` at first. `quickgame.txt` or scripted clicks may make it possible |
| Manual pause, frame rate | Pause is safe in play with no network. The frame limit waits for phase 4: the animations' timing has to be checked first |

## Decisions

Proposed, until the first phase is agreed.

| Date | Decision | Why |
|---|---|---|
| December 2026 | Run the game's own program in the x86 emulator, as Ultimate Yahtzee, SimAnt and LEGO Island do; don't rewrite it natively, as Clue was | The trial already reaches play in all nine games with few stand-ins, all of them shared code. Nine rule sets, each with its computer players, are in about 1.7 MB of unoptimised code: rewriting them would take far longer, and any slip would change how the opponents play. Hosted, they play as the original by construction. The readers of phase 5 keep a native engine possible |
| December 2026 | An engine for a family of games, `hasbroclassic`, with this game as `classiccard` and `classicboard` kept for the board games | The program holds both games' code. The names are the original's own: `ClassicCard`, `ClassicBoard`, the `Classic` registry key, and *Hasbro Classic Games* in a comment of `Menu/dialogs.inc`. The engine isn't named after Random Games: that its other Hasbro games share this code is only a guess |
| December 2026 | An import keeps the CD's files in a folder of their own beside the install, given to the program as drive D: | Both have a `Wav` folder, with different files, and the program looks for its CD by searching the drives |
| December 2026 | Only the movies the card games play are imported | The board games' eight are 136 MB of the 340. The program names both games' movies, so a playthrough checks that this one never opens them before they're left out |
| December 2026 | Full screen DirectDraw at 800 by 600 in 256 colours, whatever the player's window is | It's what the program was made for, and the cheapest to run; Reluva scales the picture |
| December 2026 | `Autorun.exe`, `PBUninst.exe`, `ToggleDirectDraw.exe`, the CD's DirectX and Windows' DLLs aren't imported or run | The launcher and Reluva's stand-ins replace them |

## Open questions

- **Does an install play with no CD?** The program asks for `Classic.pal`
  and stops without it. Whether the host may answer with an empty file of
  its own, so that a player with only the install can play without music
  and movies, is a decision for phase 2.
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

## Sources

- The CD image and the install, read with scripts written for this, and
  `ClassicCard.exe`'s own code, disassembled. Addresses are in the
  program with the MD5 above.
- The [ESRB's rating](https://www.esrb.org/ratings/3962/parker-brothers-classic-card-games/)
  (title, platform, Everyone) and Wikipedia's
  [list of Hasbro Interactive's games](https://en.wikipedia.org/wiki/List_of_Hasbro_Interactive_video_games)
  (the board games' title, year and developer) *(published)*.
- No other project's code was read. The scripts and the trial host aren't
  kept: the engine's code is written fresh in phases 2 to 5.
