# Sherlock Holmes: The Mystery of the Mummy

Game id `shmummy`, on the [Phoenix VR engine](../../README.md); made by
Frogwares and published by DreamCatcher in 2002. Its program, `game.exe`,
is "Phoenix VR 1.8p" by 4X Technologies.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, Windows CD | `game.exe` and `Script.lst` ([game-files.md](systems/game-files.md#telling-the-release-apart)) | Recognised and imported; played from a new game to the credits, in the window and without one |

## Where it stands

The English release is recognised in an installed folder, and imported
from its CD, a copy of it or its image
([game-files.md](systems/game-files.md)). Its scripts and hot spots are
read ([script.md](formats/script.md), [tst.md](formats/tst.md)), and its
pictures, panoramas and their animations decoded
([vr.md](formats/vr.md)), as are its movies, picture and sound
([4xm.md](formats/4xm.md)). Its text lists, Targa pictures and WAV
sounds are read too ([text.md](formats/text.md),
[tga-wav.md](formats/tga-wav.md)), and its panoramas drawn as the game
draws them and looked round as it does, with its own pointers ([panorama.md](systems/panorama.md),
[pointers.md](systems/pointers.md)). Its scripts run
([interpreter.md](systems/interpreter.md)): playing it starts at the logos and the main menu,
and its warps can be walked by their hot spots, its sprites shown and
clicked and its pictures' animations played
([sprites.md](systems/sprites.md)), its messages shown and spoken
([messages.md](systems/messages.md)), its sounds and music played
([sound.md](systems/sound.md)), and its items kept in the inventory,
taken in the hand and used ([inventory.md](systems/inventory.md)), and
its movies played ([movies.md](systems/movies.md)), the messages kept
in the notebook ([notebook.md](systems/notebook.md)) and the menus
used ([menus.md](systems/menus.md)), and its games saved and loaded
([saves.md](systems/saves.md)), its puzzles kept track of
([puzzles.md](systems/puzzles.md)), and its gauge and timers run
([timers.md](systems/timers.md)), and its special items put to each
other in the inventory, level 3's torches among them
([items.md](systems/items.md)), and level 5's picture grid played
([puzzles.md](systems/puzzles.md#the-griddlers)). The five levels play from
the first's start to the game's end, in the window as without one
([TESTING.md](TESTING.md#a-playthrough-by-hand)), and the game-files test
checks every file and the whole game again on your own copy
([TESTING.md](TESTING.md#the-game-files-test)).
The plan is in [PLAN.md](PLAN.md).

## Using it

Playable from a new game to the credits. To add the game: *Add Game...*
on its installed folder, or *Import Game...* on its CD (or a copy of it,
or its image), which copies the game's folder to where it will run from.

Its settings, with the game in the launcher or under *Settings...*:
**Colours** (16-bit as the game, or 24-bit), **Frames** (as often as the
display refreshes, or once a step as the game), and **Original Game's
Folder**, for saved games copied to the original on Windows
([saves.md](systems/saves.md#the-original-games-folder)).

In the launcher it has *Continue Game* (each of the six slots the game's
menus list, loaded over the main menu as its Load does), manual pause,
the frame cap from 60 up, the master volume, *Verify Game Files* (the
release's two files, and the logos' and each level's script, which must
hold a warp) and its ReadMe. An install that isn't Full, which left the
movies and sounds on the CD, isn't added as it is: *Discs Needed* asks
for the CD and imports the two together
([game-files.md](systems/game-files.md#the-cd-and-the-install)). Its
details are in `src/engines/phoenixvr/metadata/shmummy.ini`. While the
gauge runs out a puzzle's time (levels 3 to 5), a pause shows a black
screen, so the puzzle can't be studied with the clock stopped.

Left as the launcher's defaults, for these reasons: no *Missing
Content*, as a Full install and an import hold the whole game; no
patches or expansions, as none is recorded for this release; one
player, and no joystick events or driving devices: its ReadMe names only
a mouse and a keyboard.

Every control is in *Game Controls*, bound to any key, mouse or
controller input: the pointer, its buttons, the keys that skip a movie
and the scripts' two jump keys, the pointer also moved by a controller's
stick ([controls.md](systems/controls.md)).

`reluva-viewer` shows what its files hold, a tab for each kind: the
pictures (stills, a panorama looked round as in the game or its six
faces, their animations played, the Targa pictures), the movies with their sound, the sounds, and the text
lists and scripts, the lists numbered as the scripts number them.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/](formats/) | The game's own files, a page each: [scripts](formats/script.md), [hot spots](formats/tst.md), [pictures](formats/vr.md), [movies](formats/4xm.md), [text lists](formats/text.md), [Targa pictures and WAV sounds](formats/tga-wav.md) |
| [systems/](systems/) | How the game behaves, a page per part: [the game's files](systems/game-files.md), [the panorama view](systems/panorama.md), [colour](systems/colour.md), [the pointers](systems/pointers.md), [running the scripts](systems/interpreter.md), [sprites and animations](systems/sprites.md), [the messages](systems/messages.md), [sounds and music](systems/sound.md), [the puzzles](systems/puzzles.md), [the gauge and the timers](systems/timers.md), [the special items](systems/items.md), [mods](systems/content.md), [translations](systems/translation.md) |
| [research/](research/README.md) | Working notes: [game.exe's addresses](research/game-exe.md) |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |
