# The Clue: Murder at Boddy Mansion engine

Hasbro Interactive's Clue, developed by EAI. Engine id `clue`, in
`src/engines/clue/`. This page is the overview: what the game is made of,
where it stands and how to use it. How Reluva goes about it is in
[PLAN.md](PLAN.md).

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Clue: Murder at Boddy Mansion (in the UK, Cluedo: Murder at Blackwell Grange) | `clue`, `clue-uk` | Hasbro Interactive (developed by EAI), 1998 | Windows | 2.0 (CD) and 2.2 (patch), US or UK data, an install or the CD | Playable, being checked against the original |

### What the game is made of

Source: the retail CD, a clean install from it and the 2.2 patch
(October 2026).

- **`Clue.exe`**: the game, Visual C++ 5 with MFC. It uses DirectDraw
  (16-bit colour; the title screen is 640×480), DirectInput, DirectShow for its videos
  (`AviPlayer.cpp`), the Miles Sound System (`Mss32.dll`), CD audio
  through Miles' "redbook" functions, DirectPlay and the MSN Gaming Zone
  for networked games, and SmartHeap (`SHW32.dll`).
- **`!EagleM.dll`**: EAI's "Eagle" library, used by the game for
  everything below its rules: the data files (`EGDataDrive`,
  `EGDataFile`), images and animations (`EGfxImage`, `EGfxRLEImage`,
  `EGfxAnimation`), fonts, cursors, the screen, and a window system
  (`EGuiWindow`, `EGuiButton`, `EGuiListCtrl`, `EGuiDialogBox`, ...). It
  exports 1,280 C++ functions under their decorated names, so the names
  of its classes and methods are known.
- **`ImageRLE16.dll`**: draws the run-length images, clipped, flipped,
  scaled and sheared.

Data (`Data\Classic\` once installed: the CD's `LangIndepend`,
`ClueSpecific` and `US` folders together, file for file):

| Folder | |
|---|---|
| `Resource` | the mansion's rooms, floors, walls, objects and the six characters: `.res` images, `.a` animations, `.o` objects |
| `Levels/clue.lvl` | the mansion, put together from them |
| `UI` | menus, dialogs, fonts, cursors, the notepad, the ticker |
| `dialogInfo.res` (install folder) | the layout of the menus and dialogs: a format of its own, named `RESI` by its first four bytes ([resi.md](formats/resi.md)) |
| `Sounds` | WAV, all PCM: effects, and each suspect's spoken lines |
| `Text` | the How to Play pages, the ticker's sentences, credits |
| `Video` | AVI, Cinepak with PCM sound: the intro, the deal, a clip for each suspect with each weapon (`CM_candle.avi` ...) and a `_prison` clip for each suspect |

The CD also has `UK` data: the same sounds and text in British English
("Miss Scarlett", "Rev. Green", "dagger" for "Miss Scarlet", "Mr. Green",
"knife"). The patch replaces `Clue.exe`,
`!EagleM.dll`, `clue.lvl`, `dialogInfo.res` and `small`/`ticker` in `UI`.

The readme (`readme.txt`: at the top of the CD, 11,136 bytes, MD5
`de31c159da09065dd599ba8467aa8acd`; and beside `Clue.exe` in an install,
both the 2.0 one and one patched to 2.2; the
patch has a short one of its own, which Reluva doesn't copy) gives the
system requirements, how to install, "You must have the CLUE CD-ROM in
the CD-ROM drive to play", and describes options for translucency, dynamic lighting,
walk cycles and walls, clickable animated objects in the rooms, hot-seat
play for several people at one computer, and a "no die roll" variant
played with credits: no die, but nine moves to spend each turn, a square
costing one and a secret passage, a suggestion or an accusation three
(the readme calls the moves credits; How to Play's "Game Variants" page,
moves).

### Identification

| File | Version | Size | MD5 of first 5000 bytes |
|---|---|---|---|
| `Clue.exe` | 2.0 (CD) | 386,048 | `7ddb4f359cfd8827b4f7b054e95b1cba` |
| `Clue.exe` | 2.2 (patch) | 391,168 | `cb43d1d845b786193353ac221e5f0ac1` |
| `!EagleM.dll` | 2.0 | 248,832 | `b512233497bbc18ed4dd875b0b6ec556` |
| `!EagleM.dll` | 2.2 | 242,688 | `a36d7d82e6ad515aca6307cc5968fc4c` |

`Clue.exe` gives the version; the language's files give the language. The
UK's have one file the US's don't: `Sounds/end turn.wav` (175,220 bytes,
MD5 of its first 5000 bytes `95881a34ccc9579a3d7bafa45ccaa8b6`), a spoken
"end turn" that both versions of `Clue.exe` name in their table of voices
(the string at 0x45ECE0) but never play (see the voices in [systems/playing.md](systems/playing.md#in-the-game)). So an install (`Data/Classic`) with it is the
UK's, without it the US's; the CD (`Data/US`, `Data/UK`) is found as both,
to play either. A `Clue.exe` not in the table is still found, as an
unknown release, in the language its files are.

The UK release is Cluedo: its own files say so ("Are you sure you want to
exit Cluedo?" in its `dialogInfo.res`, "Cluedo" on its menus) and
`Clue.exe` names itself "Clue / Cluedo". Reluva names it as it was sold,
Cluedo: Murder at Blackwell Grange, in the launcher and the window's title.

### The 2.2 patch

Source: the patch as a zip of its files, read December 2026 (the names,
sizes and hashes; `Patch.exe`'s strings). Its readme: "Patch version 2.2
fixes several bugs and improves multiplayer performance. This patch is
now required for play at the MSN Gaming Zone."

| File | Size | MD5 of first 5000 bytes |
|---|---|---|
| `Clue.exe` | 391,168 | `cb43d1d845b786193353ac221e5f0ac1` |
| `!EagleM.dll` | 242,688 | `a36d7d82e6ad515aca6307cc5968fc4c` |
| `dialogInfo.res` | 87,428 | `c8076c1015e8494044eaf99bd1166a95` |
| `clue.lvl` | 49,585 | `c525b145f5f00e400aa26370d008332f` |
| `small.a`, `small.res` | 930, 3,736 | `877938ec6ce493dacdc778f3d6e00a04`, `8f9626ba79a16de0173e5da04d6b71a0` |
| `ticker.a`, `ticker.res` | 976, 3,799 | `768e4513f31de5d12e91adccedfe8eb2`, `433d0788c03f85b9f87a64d731caf641` |
| `Patch.exe` | 169,984 | `f3ed77eb9d9daeff5838bd3b3bac123a` |
| `readme.txt` | 219 | `105fe76eca17e47dfd475b4cd7a35452` |

`Patch.exe` ("Clue Patch Version 2.2", an MFC program) updates "Clue/Cluedo
from version 2.00": it reads the install's folders from the registry
(`Software\Hasbro Interactive\Clue\`: `Path`, `Base_Path`, `levels_path`,
`ui_path`), backs `Clue.exe` up as `Clue.exe.bak`, and copies the other
seven files *(from its strings; where each goes inferred from the value
names)*. It says it's for both games ("Clue/Cluedo has been successfully
updated"), and all but one of its files are the same for both: the CD has
one `Clue.exe` and one `clue.lvl`, and the same `small` and `ticker` UI
files in `Data/US` and `Data/UK`. The one that isn't is `dialogInfo.res`,
the menus' and dialogs' text, which is the US game's: the US 2.0 file with
"Entering the mansion ..." made "Entering the mansion...", where the UK's
has "Are you sure you want to exit Cluedo?", Miss Scarlett, Rev. Green,
Lead Piping and "Loading ..." for the US's "exit Clue?", Miss Scarlet,
Mr. Green and "Entering the mansion ..." (the CD's files compared,
December 2026).

**In Reluva:** *Apply Patch...* (for a 2.0 install or CD copy) and Import
Game's *Add Patch...* take the patch unzipped: `Patch.exe` or any file
beside it, or its folder. Its eight game files go beside `Clue.exe`,
where Reluva looks first (`GameData`), not into the Levels and UI
folders the copier uses, so an install and a CD copy are patched alike.
Both games are offered it; Cluedo takes all of it but `dialogInfo.res`,
keeping its own dialogs, and in a copy of the CD patched for Clue (whose
`dialogInfo.res`, the patch's, is beside `Clue.exe`) Cluedo still reads
its own, from `Data/UK` ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#by-choice)).
Import Game copies an install or the CD whole, with the patch if it's
added. From the CD it offers English (US) for Clue and English (UK) for
Cluedo (the two plans share a `languageGroup`), and both are found in
the copy. A copy imported as Cluedo with the patch has no patch
dialogs, so Clue, found there as 2.2 too, reads the US 2.0 ones: they
differ from the patch's only in "Entering the mansion ...".

With the content system on, as the launcher keeps it, *Apply Patch...*
leaves the game's folder as it is: the eight files become an official
layer, `patch-2.2` (from the folder's release to `2.2`), in the content
system's store, read over the folder's as a mod's folder is (`GameData`'s
layers), without a profile and under any that plays it; the Mods window
chooses the release each profile plays ([content
system](../../common/content-system.md#p92-add-ons-kept-as-official-layers)).
The launcher's version still reads the folder's `Clue.exe`, so it says
2.0. A folder patched in place before can't be taken apart: the patch
replaced its `Clue.exe`, which nothing else holds.

## Where it stands

Every phase of the [plan](PLAN.md) is done: detection and a data viewer,
the mansion, video, the interface, the game, the computer players, the
rest (hot spots, weather, saved games, preferences) and network play.
Still to do: the mansion, the game and the rest to be checked against
the original, the computer players to be compared with more of the
original's games, and network play to be tried between real machines.

## Using it

The game itself, its menus and its keys: [systems/playing.md](systems/playing.md).

In the launcher:

- **Continue Game** lists the game's own saved games (the eight slots of
  [saves.md](systems/saves.md), read only) and starts the one chosen;
  one that can't be loaded is reported, not replaced by a new game.
  Network games aren't saved, so they aren't offered.
- **Pause** (Pause/Break, and when the window loses focus) stops a game
  played at one computer. While a network session is open, the lobby
  included, neither pauses it, as the other players can't wait.
- **Frame rate:** a cap from 30 to 60 frames a second may be chosen, and
  isn't applied while a network session is open. The game is timed by
  the clock, not by frames; the range hasn't been checked with the real
  game yet ([TESTING.md](TESTING.md#the-launcher)).
- **Game Controls** binds every control to any key, mouse or controller
  input. The game has no key settings of its own, so the launcher's are
  its controls ([playing.md](systems/playing.md#overview)):

  | Control | Keyboard | Controller |
  |---|---|---|
  | Camera Left, Right, Up, Down | the arrows | the right stick, the D-pad |
  | Camera Faster (held with a move) | Shift | R1 |
  | Pointer Left, Right, Up, Down | the mouse | the left stick |
  | Left Mouse Button | the mouse's | A |
  | Escape | Esc | Back |
  | Enter | Enter | Start |

  The pointer, its button, Esc and Enter reach the game as the mouse's and
  the keyboard's own, so a controller plays the menus and the board
  alike; while a name, a message or a note is typed, the keys are text.
  The mouse's own pointer stays confined to the window as the player
  sets it: the menus and the board are both played with it there.
- **Documents:** the game's `readme.txt`, in an install or a copy of the
  CD.
- **Missing Content** says when the CD's music hasn't been ripped
  ([music.md](systems/music.md)).
- **No Game Settings** of the launcher's own: the game's choices are in
  its Preferences, in its menus and its Esc menu
  ([preferences.md](systems/preferences.md)). Nor does the game ask for
  its CD ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#by-choice)).

A viewer of the game's data opens in `reluva-viewer`, not in the game:
from its list, or as `reluva-viewer <name>` (a game added in the launcher)
or `reluva-viewer <folder>`. **Tab** switches between
its pages, **Esc** leaves it (from the mansion's whole house, it goes
back to the house first).

- **The mansion**, first: **arrows** or a mouse drag scroll (**Shift**
  faster), **Home** goes back to the middle, **M** shows the whole house
  (click to go to a place there), **W** makes the walls nearest the camera
  see-through, solid or hidden, **O** shows or hides the black outside,
  **N** the move numbers' templates the level keeps, **F** every object's box,
  **Space** pauses the animations. The info line names what's under the
  mouse pointer, with its layer, place and box.

- **Videos**, playing with their sound: **Left/Right** the previous or
  next one, **Space** or **Enter** plays it again or stops it, **Z** the
  size.
- **Animations**, playing: **Left/Right** the previous or next one,
  **Up/Down** the previous or next file, **Space** pauses, **,/.** step a
  frame, **Z** zooms, **A** shows the anchor point (a character's feet),
  **L** one layer at a time.
- **Images**: **Left/Right** step (**PageUp/PageDown** by 10,
  **Home/End**), **Up/Down** the file, **Z** zooms, **B** changes the
  background.
- **Sounds**: the game's WAV files and the ripped music, if any.
  **Left/Right** step, **Space** or **Enter** plays or stops, **A** plays
  each as it's selected.
- **Text**: **Left/Right** the file, **Up/Down**, **PageUp/PageDown** and
  **Home/End** scroll.

`reluva --detect <folder>` lists what's found in a folder.

## Mods

Under a mod profile each mod's folder is searched before the game's, the
later mod first, laid out as an install's (`Data/Classic/...`) or the
CD's (`Data/US`, `Data/LangIndepend`...), and its top as the game
folder's. A profile keeps its own preferences and saved games. In
network play each side's files are compared as a player joins. See
[the content system](../../common/content-system.md) (P7.8d).

### Translations

A profile's language is a translation pack, its lines written over the
game's English where the game reads it: the ticker's sentences, the
notepad, How to Play, the credits, the menus' labels and buttons, and
Reluva's own English (its network screens, the players' levels), in
Windows-1252, with letters the fonts lack built of their own
([translation.md](../../common/translation.md#clue)). The US set and
the UK set each need a pack of their own. `reluva-tool clue game-run
<game> -translation <pack> [-subtitles on|speaker]` plays with one
outside the launcher.

The butler's spoken lines can be shown over the picture as subtitles,
from a pack's `subtitles.tsv`. His words aren't on file, so a pack's
are written by someone who listened: `reluva-tool translation-export
<game> <pack> -language en -spoken-only` writes an English pack's 28
places for them, and `translation-check` says which are written
([translation.md](../../common/translation.md#subtitles-over-a-game)).

## This folder

| Page | What's in it |
|---|---|
| This page | The game's files and releases, where it stands, the data viewer |
| [formats/](formats/) | The game's files: [resource files](formats/res.md), [`dialogInfo.res`](formats/resi.md), [objects and the mansion](formats/level.md), [the board](formats/board.md), [videos](formats/videos.md) |
| [systems/](systems/) | How the game behaves, and how Reluva does it: [playing](systems/playing.md), [the screen](systems/screen.md), [the computer players](systems/ai.md), [hot spots, weather and sounds](systems/sounds.md), [music](systems/music.md), [preferences](systems/preferences.md), [saved games](systems/saves.md), [network play](systems/network.md) |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check in a playthrough |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the recordings of the original |
| [PLAN.md](PLAN.md) | The approach, and the plan's phases with what each did |

## Code

| Path | What |
|---|---|
| `clue.cpp` | The `MetaEngine` (detection) and the `Engine` |
| `content.*` | A mod profile's folders, scripts and layout, and the fingerprint for network play |
| `game_data.cpp` | `GameData`: the game's level and resource files, read from its folder |
| `formats/` | The level file, the resource files and `dialogInfo.res` ([formats/](formats/)) |
| `game/` | The board, the rules, the computer players, the mansion and network play |
| `ui/` | The front end, the game's screens and its movies |
| `pages/` | The data viewer's pages (in `reluva-viewer`) |
| `tools/` | `reluva-tool clue` commands (`reluva-tool help clue` lists them) |

## Tests

The unit tests, the basic engine test and the game-files test, what they
cover, and what to check by hand in a playthrough: [TESTING.md](TESTING.md).
