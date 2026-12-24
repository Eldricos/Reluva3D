# Streets of SimCity

Game id `streets`, on the [Sparkal engine](../../README.md); its code is
in `src/engines/sparkal/`.

Maxis's driving and car combat game of 1997, set in cities made in
SimCity 2000: races, missions, five careers, and network play.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English 1.0, Windows | `Streets.exe` and `geo/SIM3D1.MAX` | Recognised and imported; its program runs and is played, its menus, careers and drives, in software or with its 3dfx or OpenGL renderer, and over the network |
| Any other | The same files' names, as an unknown release | Recognised and imported, not supported |

## Where it stands

It recognises the English 1.0 release, and other releases by their
files' names, and imports the game from its CD, or the CD and an
install, into one folder
([systems/game-files.md](systems/game-files.md)). It reads the cities,
SimCity 2000's own files ([formats/sc2.md](formats/sc2.md)), and the
3D models ([formats/max.md](formats/max.md)) with their textures, and
the pictures ([formats/textures.md](formats/textures.md)) and its
bitmap fonts ([formats/fonts.md](formats/fonts.md)), SCURK's tiles
([formats/tiles.md](formats/tiles.md)), and the careers' scenarios and
the cars ([formats/miff.md](formats/miff.md)), which the data viewer
draws. Its own program, `Streets.exe`, runs in the emulator through
its intro movie to the main menu, drawn by its software renderer
([systems/hosting.md](systems/hosting.md)), and is played from the
launcher: its menus, the careers, the garage, the car lot, Player's
Choice with a city chosen, and driving, with its sound
([systems/playing.md](systems/playing.md)), its radio
([systems/radio.md](systems/radio.md)), and the drive's views, other
drivers, settings panel and settings kept
([systems/driving.md](systems/driving.md)), in software or with its
3dfx renderer on Reluva's Glide stand-in
([systems/glide.md](systems/glide.md)), or its OpenGL one on Reluva's
OpenGL stand-in ([systems/opengl.md](systems/opengl.md)), and in network games between
copies of Reluva, a city sent to a joiner who hasn't it
([systems/network.md](systems/network.md)). The plan is in
[PLAN.md](PLAN.md).

## Using it

*Import Game...* in the launcher, with the CD (or a copy of it),
copies everything the game needs, 450 MB, into a folder of its own;
started from an install folder, *Add CD or Installed Game...* adds the
CD, and the install's own files (the player's careers, their cities)
are kept. *Add Game...* takes only a folder with the CD's data beside
the program, as an import leaves it; for an install alone, *Discs
Needed* offers to import it with the CD.

**Playing:** Esc skips the intro movie. The game takes the keyboard,
the mouse and up to two game controllers (the launcher's *Game
Controller* setting leaves them out). Where the game opens Windows'
file dialog, for Player's Choice's city, Reluva shows a list of the
files instead: the arrows or the mouse choose, Enter opens, Esc
cancels. The launcher's *Renderer* setting gives the game a 3dfx
board: its drives are drawn with Glide, and its menus in software, as
on the board. Glide's pixels are drawn on the GPU, or with *3dfx Drawn*
on *On the Processor*, or with no GPU that can, on the processor, more
slowly than in software. Its OpenGL
choice runs the game's OpenGL renderer, which draws its drives without
fog. Pause/Break, or the window losing focus, holds the game where it
is, its clock too, except in a network game, where the others would
wait on it. The launcher's *Game Controls* changes the game's keys for
a drive, and binds them to the mouse's buttons or a controller too;
with *Native Controls* on, the keys are kept in step with the game's
own Controls page ([formats/input-cfg.md](formats/input-cfg.md)). What the game writes (`streets.cfg`, `input.cfg`, careers, cars)
goes to the save folder, which Backup and Restore takes with the game;
the original keeps them in its install folder.

**Network play:** Network, then New Game on one copy and Join Game on
the others, with Internet TCP/IP as the provider. Join Game finds the
games hosted by other copies of Reluva on the local network and on the
same machine; for a host further away, give its address (`host` or
`host:port`) as the *Join Address* setting. A
host's router has to pass UDP port 47624 on to it for players from
outside. A joiner without the host's city is offered it, and keeps it
in the save folder's `cities`.

**The data viewer:** `reluva-viewer` with the game; Tab goes from page
to page.

- **The cities,** each drawn from above, a square a tile: the ground by
  its height and water; L shows what's built, then the zones. Up/Down
  pick a city (PageUp/PageDown by 10, Home/End); the tile under the
  mouse is said below the map.
- **The models,** every one in `geo\`, filled with the palette's colours
  where they're flat and with their textures where they have them;
  Left/Right turn it, W draws its wires, T leaves the textures off.
  Up/Down pick a model (PageUp/PageDown by 10, Home/End).
- **The pictures,** every `.bmp` in `bmp\`: Windows bitmaps with their
  own palettes, and the texture files a picture at a time (Left/Right).
  Up/Down pick a file.
- **The fonts,** every `.DEF` in `fonts\`: its bitmap with each
  character's rectangle (R hides them), and lines set in it. Up/Down
  pick a font.
- **SCURK's tiles,** `TILES.DB` in WinSCURK's palette, a screen of them
  at a time: Left/Right pick a tile, said below them, Up/Down a screen
  (Home/End).
- **The scenarios and cars,** every `.scn` in `scenarios\` and `.car` in
  `games\`: a scenario's numbers, texts and events, and its city with
  its start, checkpoints and events' areas on it; a car's worth and its
  chunks. Up/Down pick a file (PageUp/PageDown by 10, Home/End).

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and the decisions taken |
| [formats/](formats/) | The game's own files: [sc2.md](formats/sc2.md) (SimCity 2000's cities), [max.md](formats/max.md) (the 3D models), [textures.md](formats/textures.md) (the texture files), [fonts.md](formats/fonts.md) (the bitmap fonts), [tiles.md](formats/tiles.md) (SCURK's tiles), [miff.md](formats/miff.md) (the scenarios and cars), [input-cfg.md](formats/input-cfg.md) (the controls); and, not the game's, [menu-files.md](formats/menu-files.md) (the CD menus' pictures and sounds) |
| [systems/](systems/) | How the game behaves: [game-files.md](systems/game-files.md) (its files, and telling releases apart), [hosting.md](systems/hosting.md) (its own program run in the emulator), [playing.md](systems/playing.md) (played in Reluva's window: menus, input, dialogs, sound), [radio.md](systems/radio.md) (the car's radio: its stations, when it plays, its settings), [driving.md](systems/driving.md) (a drive: its keys, the other drivers, the settings panel, settings and careers kept), [glide.md](systems/glide.md) (its 3dfx renderer on the Glide stand-in), [opengl.md](systems/opengl.md) (its OpenGL renderer on the OpenGL stand-in), [network.md](systems/network.md) (network play over DirectPlay) |
| `research/` | Working notes |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

- **Streets:** what the game's readme calls it, for short.
- **SCURK:** the engine's README has it ([Terms](../../README.md#terms)).
