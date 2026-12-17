# Streets of SimCity: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

- **The OpenGL renderer on Windows:** its calls are read from the code
  and run on Reluva's stand-in, never on a period card's driver. The
  fog left at its defaults, the text's black backgrounds and the
  signed line colours follow from the specification, but a driver may
  have drawn them otherwise
  ([systems/opengl.md](systems/opengl.md#what-the-games-calls-draw)).

- **The open dialog's filter is cut short:** the program copies only
  the filter's first string, so it rests on Windows listing what the
  name `cities\*.sc2` matches, as Reluva's emulator does. Settled by
  the dialog on Windows
  ([systems/playing.md](systems/playing.md#the-open-dialog)).
- **The radio's pacing and settings:** a turn every 1.2 seconds, 4
  seconds between items, the chances of each kind of item, its volume
  and its settings, all from the program's code; in Reluva the game's
  own code does it, so it can't differ, but the timings rest on the
  emulator's clocks. Settled by timing the gaps in a recording on
  Windows ([systems/radio.md](systems/radio.md#on-and-off)).

## Seen running, not traced in the code

- **The OpenGL frames' faces unshaded** where the Glide frames' are
  darker, seen in a drive's frames; not followed into what the Glide
  renderer does with its colours
  ([systems/opengl.md](systems/opengl.md#what-the-games-calls-draw)).

- **Network play as seen between two copies of Reluva,** on one
  machine: the menus, DirectPlay's calls in turn, the city's download;
  not against two copies on Windows, nor over a network with loss
  ([systems/network.md](systems/network.md)).

- **The frame rates of a drive,** about 60 a second in `Arena.sc2` and
  30 to 45 in a career's city; the game keeps time by the clock, so
  this changes how smooth it looks, not its speed. Settled by the same
  drives on Windows ([systems/driving.md](systems/driving.md#speed)).

- **The game finds its CD by its drives:** run in the emulator it lists
  the drives, asks each one's type and opens `smk\intro.smk` on the
  CD-ROM drive, then reads the CD's own pictures from there. An import
  is both its install and its CD, as drives C and D. Settled by tracing
  its search in the code
  ([systems/game-files.md](systems/game-files.md#where-the-game-looks)).
- **What the program does at start-up** with what it reads: the
  temporary file it makes, the `.INI` values it reads, and how it picks
  its renderer when a 3dfx board is there; with one it draws its drives
  with Glide, as the readme says
  ([systems/hosting.md](systems/hosting.md#its-start-up-as-run),
  [systems/glide.md](systems/glide.md#finding-the-board)).
- **The game's Glide calls,** counted over a drive: the polygons, fog,
  textures and the dashboard's locks a frame, and Esc closing Glide's
  screen; seen, not followed in the code but for the locks
  ([systems/glide.md](systems/glide.md#a-drive)).
- **Smacker's colours:** with twenty colours kept by Windows it gives
  the movie a palette of its own; told 256, it remapped the movie to the
  system palette's greys. Reluva answers as an 8-bit screen does, and
  realizes palettes entry for entry; checked by the movie's look, not
  against Windows ([systems/hosting.md](systems/hosting.md#the-intro-movie)).

- **The colours of the game's boxes' text:** drawn on surfaces
  without a palette, in the display's, so the menu is green and OK
  and Cancel orange by the colours asked; not seen on Windows
  ([systems/playing.md](systems/playing.md#the-games-boxes)).
- **Esc ends the intro movie; a click doesn't**, and the garage's Car
  Lot plate does nothing in a career, as in Reluva's runs; settled by
  playing the original
  ([systems/playing.md](systems/playing.md#the-way-through-the-menus)).
- **The Car Factory's Save** writes the car under its plate, asking no
  name, and refuses a car without an engine; and **closing the window**
  makes the game ask whether to quit, Yes saving its settings. As in
  Reluva's runs; settled by the same on Windows, or by following the
  code from the window procedure
  ([systems/playing.md](systems/playing.md#input)).
- **The files the game looks for and goes on without** (`tweak\`,
  `sound\English\`, some of `bmp\`'s): neither the CD nor the install
  has them; what they'd hold, and whether another release has them,
  isn't known
  ([systems/game-files.md](systems/game-files.md#where-the-game-looks)).

## Inferred

- **The dashboard's map screen without its map in OpenGL:** its texture
  is uploaded with one level and never given a filter of its own, so
  it keeps the default, which wants mipmaps, and isn't complete. Read
  from the code's calls; the texture's state wasn't dumped
  ([systems/opengl.md](systems/opengl.md#what-the-games-calls-draw)).

- **The size Windows gives a font of a positive height:** the largest
  em whose cell is no taller, the cell measured as VDMX would hold it.
  The rule isn't published; it gives the sizes of the recordings'
  Arial, of 14, 16 and 18, and Hatten.ttf's VDMX; and Liberation Sans'
  glyphs stand in for Arial's in measuring. Settled by `GetTextMetricsA`
  on Windows for Arial at each height the game asks for
  ([systems/playing.md](systems/playing.md#the-games-text)).
- **The fonts with no name** are mapped to Arial: the recordings' "Enter
  Player Name" looks it, but what Windows' font mapper chose for a face
  of stray bytes, and why the program passes one, isn't traced. Settled
  by following the face's pointer back from 0x538d4a
  ([systems/playing.md](systems/playing.md#the-games-text)).
- **Windows 95's Open dialog wrote the file's title** into a buffer the
  program gave a size of 0: the game sends the title to the players
  joining as the city's name, so a joiner could find no city
  otherwise; Reluva writes it
  ([systems/network.md](systems/network.md#the-city)).

- **The boards the game was sold for didn't check a lock's
  `GrLfbInfo_t` size:** the game hands its dashboard's locks the
  picture's height there, and the manual says an unrecognized size
  fails; Reluva doesn't check it
  ([systems/glide.md](systems/glide.md#the-dashboard)).

- **A won episode saves the career** as Leave City's does, through the
  same function; not reached in a run
  ([systems/driving.md](systems/driving.md#careers-saved-and-loaded)).
- **The cities' maps of traffic, crime and the rest** are a byte for
  each 2 by 2 or 4 by 4 tiles, by their sizes: Reluva reads none of them
  yet ([formats/sc2.md](formats/sc2.md#the-chunks)).
- **The palette's green entries** (0 to 9, 246 to 255), which flat
  faces use, are colours the game sets itself, as Windows keeps them;
  the viewer draws them green
  ([formats/max.md](formats/max.md#cmap-the-palette)).
- **The textures' palette and see-through colour:** drawn with the
  models' palette the textures look as they should, and colour 0 is
  round the trees and fire; the game may use a palette of its own
  ([formats/textures.md](formats/textures.md#the-palette)).
- **How a face picks its texture:** a picture by number, or an atlas's
  cell, by the faces' bytes; drawn so the models look right
  ([formats/max.md](formats/max.md#textures)).
- **What a font leaves out, and how it spaces its characters:** the
  colour at its bitmap's top left, and each character after the last
  with nothing between, as the viewer draws them
  ([formats/fonts.md](formats/fonts.md#whats-drawn)).
- **SCURK's tiles' palette:** WinSCURK's bitmap 125's, by how the
  tiles look in it; SCURK's code hasn't been traced to say so, nor what
  the 4 bytes after each tile's number are
  ([formats/tiles.md](formats/tiles.md#the-palette)).
- **A scenario's tiles,** its start, checkpoints and events' areas: x
  taken as the city's row and y its column, by where they land (on
  roads, along the races' courses); and which numbers of an event are
  its area's corners ([formats/miff.md](formats/miff.md#the-tiles)).
- **The models' z axis** may run the other way to the viewer's, which
  would show them mirrored ([formats/max.md](formats/max.md#in-reluva)).
- **The CD is a reissue with the first release's program:** its readme
  is the "Classic" one; the program's version is 1.0
  ([systems/game-files.md](systems/game-files.md#telling-releases-apart)).

## Guessed

- **How often the network thread runs:** it runs below normal priority
  and never waits, nor does the main thread; Reluva gives it a turn
  once it has waited 20 ms, which keeps network play going. How often
  Windows 95 did isn't published; settled by timing the game's
  `Receive` calls on Windows
  ([systems/network.md](systems/network.md#the-network-thread)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- **The rear-view mirror at a drive's start** (2026-12-17): on in the
  original, seen in a fresh install with a new game on Windows, so not
  from a press of M before; Reluva now starts with it on
  ([systems/driving.md](systems/driving.md#the-rear-view-mirror)).
