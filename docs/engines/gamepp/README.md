# The Game++ engine

Star Wars: Force Commander (LucasArts and Ronin Entertainment, 2000), a
real-time strategy game in 3D: an engine for this one game. Game++ is what
its program calls Ronin's engine, which runs the game from its own scripts
([systems/scripts.md](systems/scripts.md)). Engine id `gamepp`, in
`src/engines/gamepp/`.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Wars: Force Commander | `forcecommander` | LucasArts, 2000 | Windows | English 1.0, and 1.1 (LucasArts' update); any other by its files' names, as an unknown release | Recognised and imported; its tutorials and skirmishes play to their end, and up to 4 people can play each other; 18 of its campaigns' 21 missions have been won by a program with help, none yet by a person |

## Where it stands

It recognises an install of the English 1.0 and 1.1 releases, imports the
game from its two CDs, with the 1.1 update if it's given, checks its files, and shows its details, icon and documents
in the launcher ([systems/game-files.md](systems/game-files.md)).

Started, it runs the game's front end from the game's own scripts
([systems/scripts.md](systems/scripts.md)), as the original shows it
([systems/scene.md](systems/scene.md)): the main menu, making and choosing
a player, the campaigns' and single missions' lists, a skirmish's
settings, the credits, and the cut scenes
([systems/cut-scenes.md](systems/cut-scenes.md)). The three tutorials can be
played from their briefings to their scores. Every mission of both
campaigns starts, its units fight, and it saves and loads; each leads to
the next as far as the credits. 18 of the 21 have been won by giving their
units orders, with units that can't be killed; no person has played one
through yet ([TESTING.md](TESTING.md#last-checked)). Skirmishes against the computer play to
their end, and up to four people can play each other over a network
([systems/multiplayer.md](systems/multiplayer.md)).

It reads the game's archives ([formats/rpk.md](formats/rpk.md)) and what
they hold: models, animations, landscapes, fonts, texts, pictures, sounds
and scripts ([formats/](formats/)). `reluva-viewer` shows them all, the
scripts as text ([systems/data-viewer.md](systems/data-viewer.md)), and
plays the cut scenes ([SANM](../../common/video/sanm.md)) and the music
([iMUSE](../../common/audio/imuse.md)).

`reluva-tool gamepp host` runs the retail program in the x86 emulator, to
compare with: through its menus and cut scenes into the first tutorial
mission, with a log of what its scripts call
([systems/hosting.md](systems/hosting.md)). What comes next is in
[PLAN.md](PLAN.md).

## Using it

*Add Game...* takes the folder the game was installed to, the one with
`Force.exe` (`C:\Program Files\LucasArts\Force Commander` by default).

*Import Game...* copies the game from its CDs, with nothing installed. It
takes a CD, a copy of one, or the folder its image is in, and asks for the
other with *Add Other Disc...*; both images in one folder are taken at
once. It copies the cut scenes too, which the game's own setup leaves on
the second CD. An install can be imported the same way.

**In the launcher:** its details, icon (from `focom.exe`), window title,
its readme, troubleshooting guide and cutscene script under *Manual and
Documents*, *Verify Game Files*, which checks the program and the two
archives, *Import Game...*, and what an install lacks (its cut scenes, its
music) under *Missing Content*. Everything the game writes, its players,
options and saved games, is in the save folder, for *Backup*. *Continue
Game* lists the saved games ([systems/saved-games.md](systems/saved-games.md)),
and *Game Controls* has every action of the game's
([systems/controls.md](systems/controls.md)), which has no screen for them
itself. Game Settings has no tab for it: the game has screens of its own
for its options, in a mission's menu. Manual pause is offered, and a frame cap from 40 to 60: with more
pictures than steps the same mission came out the same, and with fewer some
units' places differed. Pausing and a controller haven't been tried by
hand.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/](formats/) | A page per file format: [rpk.md](formats/rpk.md) (the archives), [code-bin.md](formats/code-bin.md) (the scripts), [rto.md](formats/rto.md) (models), [rta.md](formats/rta.md) (animations), [maps.md](formats/maps.md) (landscapes), [fnt.md](formats/fnt.md) (fonts), [gtx.md](formats/gtx.md) (texts), [pro.md](formats/pro.md) (properties), [sfe.md](formats/sfe.md) (players and options), [update.md](formats/update.md) (the 1.1 update) |
| [systems/](systems/) | How the game works: [game-files.md](systems/game-files.md) (its files, and telling releases apart), [scripts.md](systems/scripts.md) (what runs the game), [scene.md](systems/scene.md) (what it shows), [landscape.md](systems/landscape.md) (the ground and the sky), [units.md](systems/units.md) (whose units are where and what they see), [movement.md](systems/movement.md) (how they move), [controls.md](systems/controls.md) (the mouse and the keys), [radar.md](systems/radar.md) (the radar), [shadows.md](systems/shadows.md) (what's under units), [particles.md](systems/particles.md) (smoke, dust and sparks), [sound.md](systems/sound.md) (sound effects and speech), [music.md](systems/music.md) (the music), [cut-scenes.md](systems/cut-scenes.md) (the movies), [mission-commands.md](systems/mission-commands.md) (what the scripts call, and what isn't done), [saved-games.md](systems/saved-games.md) (saving and loading), [hosting.md](systems/hosting.md) (its own program, run in the emulator), [data-viewer.md](systems/data-viewer.md) (a look at its files) |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `gamepp.cpp` | The `MetaEngine` (what the launcher knows of the game) and the `Engine` |
| `play_page.cpp`, `native_game.cpp` | The game run from its scripts, and its window, mouse and keys |
| `script/` | The script machine: templates, objects, lines, operators |
| `commands/` | What the scripts' commands do |
| `scene/` | What's on the screen, and its drawing |
| `detection.cpp` | Recognising the game, and checking its files |
| `formats/` | Readers for the game's formats, and the scripts' listing |
| `game_files.cpp` | Its archives, and what's found in them; its cut scenes and music |
| `host/` | The retail program in the x86 emulator, and its script commands |
| `import.cpp` | Importing the game from its CDs, and what an install lacks |
| `metadata/` | The game's details in the launcher |
| `pages/` | The data viewer's pages |
| `tools/` | `reluva-tool gamepp` commands (`reluva-tool help gamepp` lists them) |

## Tests

- `reluva-tests gamepp` runs its unit tests and its engine test
  (`tests/engines/gamepp/`).
- `RELUVA_FORCECOMMANDER=<the game's folder> ctest --test-dir build -L
  gamedata` runs its test with the game's own files
  ([docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests)).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).
