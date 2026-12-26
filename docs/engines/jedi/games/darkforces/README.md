# Star Wars: Dark Forces

Game id `darkforces`, on the [Jedi engine](../../README.md); made and
published by LucasArts in 1995, for DOS. Its code is in
`src/engines/jedi/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, 1.0: the CD, and the digital edition | `DARK.EXE`'s size and MD5, and `DARK.GOB`'s size (`kVariants`, `src/engines/jedi/detection.cpp`) | Recognised by its published sizes; no copy at hand yet ([UNCONFIRMED.md](UNCONFIRMED.md#inferred)) |
| Anything else with the program and the four archives: another language, a copy with changed levels | Their names (`kFallback`): "unknown release" | One copy with changed levels recognised |

Signatures, for detection:

| File | MD5 (first 5000 bytes) | Size |
|---|---|---|
| `DARK.EXE` | `46b40a891c8b0860ccf1dd70679d2ee9` | 1172219 |
| `DARK.GOB` | Not known: any | 14244049 |

Verify Game Files compares all 50 files with the MD5s of the whole files
in the digital edition's listing. `DARK.GOB`'s there is
`4ea874b38b1272db67b6e04401bd4274`. How the releases differ, and where the
listing is, is in
[game-files.md](systems/game-files.md#telling-the-releases-apart).

## Where it stands

- The launcher finds the game, shows its details and checks its files.
- Its files are read, and can be looked at in the data viewer
  (`reluva-viewer`,
  [DEVELOPMENT.md](../../../../DEVELOPMENT.md#the-data-viewer)).
- Starting it plays the opening, with its sound and music. Then agents can be
  made and chosen, each mission's cut scene and briefing seen, and the game's
  settings changed.
- All 14 missions can be played, from the first briefing to the ending, at
  each difficulty, as in the original: their enemies and bosses, weapons and items
  ([enemies.md](systems/enemies.md), [fighting.md](systems/fighting.md)), their machinery
  ([machinery.md](systems/machinery.md)), the map and the status display
  ([display.md](systems/display.md)), and music that changes as a fight begins and ends
  ([music.md](systems/music.md)).
- The game's cheats work ([cheats.md](systems/cheats.md)), and so do levels made by players.
- The game's settings all count, and its keys can be changed in the launcher.
- Pictures can be larger, wider and more than the original's, if the player wants.
- No person has played it through yet ([TESTING.md](TESTING.md#last-checked)). What comes next is in
  [PLAN.md](PLAN.md).

## Using it

**Add Game...** with the folder holding `DARK.EXE`, `DARK.GOB` and the
`LFD` folder: a *Full* install, the CD's `DARK` folder, or the digital
edition's folder.

- **A *Standard* install** leaves the levels, among other files, on the CD. *Discs Needed* asks for it: with *Add
  Disc...*, or *Import Game...*, Reluva copies both into a folder of their own.
- **The CD alone** can be imported too: it has the whole game in its `DARK` folder.
- **Files you've added** change nothing. An opening with the demo's scene
  put back (a `CUTSCENE.LST` beside the program, and `LFD/GEARUP.LFD`) is
  found like one without, and neither file is ever asked for
  ([game-files.md](systems/game-files.md#the-opening-and-a-loose-cutscenelst)).
- **Changed levels** make it an "(unknown release)": found, but not a
  release Reluva is checked against.
- **Verify Game Files** compares every file of the release it knows, whole.
  Of any other it reads each archive's list to its end, so one that's
  missing or cut short is told, but not one changed inside.
- **Music Instruments**, in the game's options, takes a sound font or DLS
  file of your own for the music. Without one it plays on Reluva's own
  instruments, which sound like a sound card of the time.
- **Your Own Levels**, there too, takes a `.gob` with levels made by players, as `dark -u` did.
- **In a cut scene,** Space or the left mouse button goes to the next, and
  Esc, Enter or the right mouse button leaves them all.
- **Your agents and settings** are kept in Reluva's own folder for the game,
  as `DARKPILO.CFG` and `JEDI.CFG`. Until there are any, the install's are
  read; Reluva never writes those. The original can read Reluva's: copy them
  beside `DARK.EXE`.
- **In the menus,** the mouse, the arrows and Tab choose, and each button has
  its underlined letter. Enter goes on, and Esc goes back.
- **Continue Game** goes straight to an agent's next mission. The game saves nothing within one.
- **In a mission,** the keys are those in `JEDI.CFG`, which the game's installer
  changes. At first the arrows walk and turn, Shift runs, X jumps, C crouches, Space
  opens doors and works switches, `,` and `.` step aside, and Page Down and Page Up look
  up and down. The mouse turns and walks too. Esc opens the menu.
- **To fight,** Ctrl or the left mouse button fires, and Z fires the other way, where there is
  one. 1 to 0 choose a weapon ([which](systems/fighting.md#the-weapons)), F9 and F10 go through
  them, Backspace takes the last one, F8 puts it away, and Alt+F8 has the next
  one come by itself when one is empty.
- **What's worn:** F2 the goggles, F3 the cleats, F4 the gas mask, F5 the headlight.
- **To see where you are:** Tab for the map ([its keys](systems/display.md#the-map)), F1 for the data
  pad, with the map, what you carry, the goals and the briefing. F7 is for the status
  display, and F6 for whether the head moves.
- **The picture's size** is one of ten, in *Configuration* or with Alt+`-` and Alt+`=`. As in the original it isn't the
  largest at first.
- **Sharper pictures, a wide screen, smoother movement:** *Picture Size*, *Widescreen* and *Frame Rate* in the game's
  options. All are as the original at first. Sizes over 3x want a fast processor, as it does the drawing. With *Frame
  Rate* as the display, turn VSync on, or set *Maximum FPS*.
- **Other keys, or a controller:** *Game Controls* in the launcher gives any input to any control. A controller
  works in the menus at once. In a mission it's the game's joystick, once *Configuration* has *Joystick* on; or it
  does what *Game Controls* says, with that on or off.
- **The game's set-up program,** `INSTALL.EXE`, changes the keys in `JEDI.CFG`. *Game Controls* can keep those and its
  own in step (*Import Native Controls...*).
- **Slow mode** is Caps Lock at first, which Reluva can't tell. Give it another key in *Game Controls*.
- **To pause,** open the menu with Esc, or turn on *Manual Pause* in the launcher's settings for the game and press
  Pause.
- **The cheats** are typed in a mission, `la` first ([the words](systems/cheats.md)).
- **Manual and Documents** offers the digital edition's `Manual.pdf`, and
  `README.TXT`, where they are.
- **The icon** is one the launcher draws, as a DOS program has none.

## This folder

| Page | What's in it |
|---|---|
| This page | The releases, where it stands, how to use it |
| [PLAN.md](PLAN.md) | The phases, what each must show, and the decisions |
| [systems/game-files.md](systems/game-files.md) | The game's files, telling its releases apart, and how the program finds a file |
| [systems/cut-scenes.md](systems/cut-scenes.md) | How a cut scene plays: time, pictures, cuts, the crawling text, sounds and music |
| [systems/menus.md](systems/menus.md) | The agent menu, the briefings, the menu and the data pad in a mission, and the settings |
| [systems/moving.md](systems/moving.md) | How the player walks, jumps and falls, what does harm, and how a mission goes |
| [systems/fighting.md](systems/fighting.md) | Weapons, shots, explosions, items and gear |
| [systems/enemies.md](systems/enemies.md) | The enemies: what each is, how it sees, hunts, fights and dies |
| [systems/cheats.md](systems/cheats.md) | The cheats: how they're typed, and what each does |
| [systems/display.md](systems/display.md) | What's over the picture: the weapon, the status display, the map |
| [systems/music.md](systems/music.md) | The missions' music: when it's a fight, and how one tune leads to another |
| [systems/machinery.md](systems/machinery.md) | What moves in a level: doors, lifts, switches, conveyors |
| [systems/drawing.md](systems/drawing.md) | How a level is drawn: walls, floors, skies, light, sprites and models |
| [formats/](#file-formats) | A page for each kind of file |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

### File formats

| Kind | Pages |
|---|---|
| Archives | [`.gob`](formats/gob.md), [`.lfd`](formats/lfd.md) |
| Levels | [`.lev`](formats/lev.md), [`.o`](formats/o.md), [`.inf`](formats/inf.md), [`.gol`](formats/gol.md) |
| Pictures in a level | [`.bm`](formats/bm.md), [`.fme`](formats/fme.md), [`.wax`](formats/wax.md), [`.3do`](formats/3do.md) and how they move, [`.vue`](formats/vue.md) |
| Colours | [`.pal`](formats/pal.md), [`.cmp`](formats/cmp.md), [`PLTT`](formats/pltt.md) |
| Cut scenes and menus | [`FILM`](formats/film.md), [`DELT`](formats/delt.md), [`ANIM`](formats/anim.md), [`FONT`](formats/font.md) |
| Characters over the game | [`.fnt`](formats/fnt.md) |
| Sounds and music | [`.voc`, `VOIC`](formats/voc.md), [`.gmd`](formats/gmd.md) |
| Lists and texts | [`JEDI.LVL`](formats/lvl.md), [`CUTSCENE.LST`](formats/cutscene-lst.md), [`BRIEFING.LST`](formats/briefing-lst.md), [`CUTMUSE.TXT`](formats/cutmuse-txt.md), [`.msg`](formats/msg.md) |
| The player's | [`DARKPILO.CFG`](formats/darkpilo-cfg.md), [`JEDI.CFG`](formats/jedi-cfg.md) |

## Terms

- **LFD:** the archives of the cut scenes, the menus and the briefings
  (`.LFD`).
- **INF:** a level's machinery (its lifts, doors and switches), in a text
  file of its own (`.INF`).
- **iMUSE:** LucasArts' music system, which changes the tune with the
  action; `IMUSE.EXE` sets up the sound card for it.
