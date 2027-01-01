# Mini Golf Master 2

A miniature golf game by 3LV Games, published by eGames in 2002: 18
courses of 9 holes, for one to four players at one computer. It's a
re-issue of Mini-Golf Megaworld, by
[MobyGames](https://www.mobygames.com/game/windows/mini-golf-master-2),
and its window and main menu keep that name. Game id `mgm2`, run by
[the LithTech engine](../../README.md).

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, Windows, one CD (label `MGM2`, June 2005) | `client.exe`, `cshell.dll`, `object.lto` and `MINIGOLF.REZ` ([files.md](formats/files.md#recognising-it)) | Added, imported, verified and played |

## Where it stands

Partial: its own program runs in the x86 emulator, with its menus,
pictures, sound, keyboard, mouse and controller ([running.md](systems/running.md)). Scripts
have loaded every hole and played every course from the menu to its last
score card, one of them for two players. Beside a
recording of the original, a putt's meter, ball and sounds are the same. No
person has played it through yet, or listened to its sound. Its settings,
its hall of fame and its averages are kept between games. Every kind of file it has is
read and shown by a data viewer (`reluva-viewer`), its 163 holes among
them. What comes next is in [PLAN.md](PLAN.md).

## Using it

- **From the CD:** *Import Game...*, then the CD's drive, a folder with a
  copy of it, or its image (`.iso` or `.cue`). The game goes into a folder
  of its own and doesn't need the CD again.
- **An install:** *Add Game...*, then its folder, or the `Game` folder in
  it. *Import Game...* copies it instead.
- **Playing.** Space or the left button starts the putt's meter, sets its
  power, and for a Pro its aim. The arrow keys or the mouse turn the view;
  F1 shows the rest, Tab the score card, Escape the menu.
- **A controller's** left stick turns the aim and, pulled back, changes the
  view. The rest, the putt and the menus too, can be given to its buttons in
  *Game Controls*.
- **Game Controls** moves any control to another key, mouse button or
  controller input, for a hole and for the menus each
  ([controls.md](systems/controls.md)). A letter chosen for the menus can't be
  typed in a player's name.
- **Pause/Break** holds the game where it is, once *Manual Pause* is on.
- **Progress** is kept in the game's saves folder, not among its files: the
  courses finished, the hall of fame, the averages and the settings. A round
  can't be left and gone on with.
- **Options** in the launcher: *Unlock All Courses*, and *Game Controller*. The
  size of the picture, the renderer and the volumes are in the game's own
  Settings.

## This folder

| Page | What's in it |
|---|---|
| This page | The game's releases, where it stands |
| [formats/](formats/) | The game's files: [what is where](formats/files.md), [the archive](formats/rez.md), [the worlds](formats/dat.md), [models](formats/abc.md), [textures](formats/dtx.md), [sprites](formats/spr.md), [fonts](formats/pcf.md), [courses](formats/def.md), [settings and results](formats/cfg.md) |
| [systems/](systems/) | How the game behaves: [running its own program](systems/running.md), [controls](systems/controls.md) |
| [PLAN.md](PLAN.md) | The plan, its risks and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

- **Course, hole:** nine holes make a course, and each hole is a world.
- **Cup:** a group of courses, opened by finishing the ones before: Bronze,
  Silver, Gold, Bonus and Special.
- **Random course:** a course made of holes already played, in the
  Special cup.
- **The Lost Holes:** holes that turn up only in the Random course, by the
  readme.
- **Mini-Golf Megaworld:** the name the game was first sold under.
