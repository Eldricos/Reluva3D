# Reluva

**R**eimplemented **E**ngines for **L**egacy, **U**nsupported & **V**intage **A**dventures.

Reluva runs classic games natively on modern systems by reimplementing
their engines, in the spirit of ScummVM. Games aren't included: you point
Reluva at your own copy, and it plays it on Windows, Linux or macOS. There's
no emulator of the old computer and no original engine, and nothing to
install from the game's CD. Where a game's logic is its own compiled code
(LEGO Alpha Team's, Elite Force's game DLLs, Need for Speed III's whole
program), Reluva runs that code and supplies the parts of Windows it calls,
or, for a DOS game's program (Fable's), the parts of DOS and of the PC it
uses.

## Games

Each engine is a module that can run a family of games.

| Engine | Games | State | Docs |
|---|---|---|---|
| `idtech3` | Star Trek: Voyager - Elite Force (1.0, 1.2, Expansion Pack); later, other Quake III engine games | Playable: single player, Holomatch (multiplayer, LAN and Internet), mods | [docs/engines/idtech3](docs/engines/idtech3/README.md) |
| `stharbinger` | Star Trek: Deep Space Nine - Harbinger (DOS, two CDs) | Every part of the game runs; being checked against the original | [docs/engines/stharbinger](docs/engines/stharbinger/README.md) |
| `newworlds` | Star Trek: New Worlds | Partial: the single-player campaign and tutorials playable from the game's front end, with Game Controls and the launcher's pause (the game has no saves); no multiplayer yet; a data viewer of its files | [docs/engines/newworlds](docs/engines/newworlds/README.md) |
| `stgenerations` | Star Trek: Generations (Windows, two CDs) | Every part of the game runs; a full playthrough to come | [docs/engines/stgenerations](docs/engines/stgenerations/README.md) |
| `awe` | Agatha Christie: Murder on the Orient Express (English 1.0) and And Then There Were None (English); later, AWE's other Agatha Christie games | Playable from a new game to the credits; being checked against the original | [docs/engines/awe](docs/engines/awe/README.md) |
| `clue` | Clue: Murder at Boddy Mansion, and in the UK Cluedo: Murder at Blackwell Grange (Windows, 2.0 and 2.2) | Playable: against computer players at three levels, hot seat, network play; being checked against the original | [docs/engines/clue](docs/engines/clue/README.md) |
| `netimmerse` | LEGO Alpha Team (English, Windows); later, other NetImmerse games | Playable: menus, saving, options, sound in 3D, every mission; slower than the original in busy scenes; a data viewer of its files | [docs/engines/netimmerse](docs/engines/netimmerse/README.md) |
| `nfs` | Need for Speed III: Hot Pursuit (US "Classics" CD); Need for Speed II SE (US CD) | NFS III playable: the retail game hosted, from its menus through every race type, single player and network (TCP, IPX, serial, modem); a data viewer of its files. NFS II SE partial: the retail game hosted (its software and 3dfx programs), every race type, single player and two players over IPX, serial or modem; no playthrough by hand recorded; a data viewer of its files | [docs/engines/nfs](docs/engines/nfs/README.md) |
| `unreal` | Star Trek: Deep Space Nine - The Fallen (Windows); later, other Unreal Engine 1 games | Playable: the intro, the title and its menus, New Game into the missions; every level with its scripts, HUD, saves and sound; being checked against a recording of the original | [docs/engines/unreal](docs/engines/unreal/README.md) |
| `age` | Midtown Madness 2 (English, Windows); later, Midtown Madness | Partial: races, Crash Course and cruising in both cities from the game's menus, city life, multiplayer between copies of Reluva, as a first version; no playthrough by hand recorded; the handling not yet checked against the original; a data viewer of its files | [docs/engines/age](docs/engines/age/README.md) |
| `botf` | Star Trek: Birth of the Federation (English retail, Windows) | The main menu and its screens (options, loading and saving, Hall of Fame, multiplayer setup) and the start of a new game (game setup, empire selection); a data viewer of its files | [docs/engines/botf](docs/engines/botf/README.md) |
| `sith` | Jedi Knight: Dark Forces II (US retail, two CDs); later, Mysteries of the Sith | Recognised and imported from its CDs; played through its menus, cut scenes and levels by its own program in the x86 emulator, with its sound, the CDs' music and multiplayer between copies of Reluva; a data viewer of its pictures, materials, fonts, strings, sounds, episodes and cut scenes | [docs/engines/sith](docs/engines/sith/README.md) |
| `yahtzee` | Ultimate Yahtzee (Windows) | All five modes tested in English, French and German | [docs/engines/yahtzee](docs/engines/yahtzee/README.md) |
| `legoisland` | LEGO Island (English 1.0, Windows) | Playable: the retail game hosted, from its intro through Acts 1, 2 and 3, its builds and saving; its 3D drawn on the GPU or the processor; a data viewer of its files | [docs/engines/legoisland](docs/engines/legoisland/README.md) |
| `phoenixvr` | Sherlock Holmes: The Mystery of the Mummy (English, Windows); later, other Phoenix VR games | Playable from a new game to the credits: its panoramas, puzzles, inventory, movies, sound, saving and loading; a data viewer of its files; being checked against the original | [docs/engines/phoenixvr](docs/engines/phoenixvr/README.md) |
| `ishell` | The Crystal Key (English 1.1, Windows, two CDs); later, perhaps other iShell titles | Imported from its CDs; plays from a new game to its ending, compared in part with a recording of the original | [docs/engines/ishell](docs/engines/ishell/README.md) |
| `scoobydoo` | Scooby-Doo! Jinx at the Sphinx (English, Windows); later, perhaps the series' other mysteries | Playable: the retail game hosted, from its logos and Sign In through a whole mystery to the credits, at each of its three levels, with its saves and settings; a data viewer of its files | [docs/engines/scoobydoo](docs/engines/scoobydoo/README.md) |
| `simant` | SimAnt (1.34, English, Windows 3.1) | Partial: the retail 16-bit program hosted; the tutorial, quick, full and experimental games start and play, with music, sound effects, saving, loading and its help; none played to a win yet | [docs/engines/simant](docs/engines/simant/README.md) |
| `dos` | Fable (English 1.00E, DOS); later, other 32-bit DOS games | Experimental: the game's own DOS/4GW program, from its title menu into its first scene, with the mouse, the keyboard and a Sound Blaster 16's music and speech; saving unchecked | [docs/engines/dos](docs/engines/dos/README.md) |
| `windows` | Flight Unlimited's demo (Windows 95); later, other Windows games that need no engine of their own, each by its record | Experimental: the demo's own program, its office and its tour by the mouse, and quitting; flying not reached yet, sound unchecked | [docs/engines/windows](docs/engines/windows/README.md) |
| `testbed` | A test pattern, no game | For checking a system's graphics, sound and input | — |

## Requirements

**To play:**

- 64-bit Windows, Linux (X11 or Wayland) or macOS.
- For 3D games, a graphics driver with Vulkan (Windows, Linux) or Metal
  (macOS). Current drivers for AMD, Intel and NVIDIA have it; on Linux,
  Mesa's is the `mesa-vulkan-drivers` package (or your distro's
  equivalent).
- Your own copy of the game. Each engine's docs say which releases it
  recognises.

**To build:**

- CMake 3.24 or later, Git, and a C++20 compiler: GCC, Clang, Visual Studio
  2022, or Apple's command line tools.
- SDL3 and Dear ImGui are downloaded and built by CMake. The first configure
  needs internet access and takes a few minutes.
- On Linux, the system headers SDL builds against (below).

## Building

### Linux

1. **Install the tools and SDL's build dependencies.**

   **Ubuntu / Debian / Mint / Pop!_OS** (tested on Ubuntu 24.04):

   ```sh
   sudo apt install build-essential git cmake ninja-build pkg-config \
     libasound2-dev libpulse-dev libpipewire-0.3-dev libjack-dev libsndio-dev \
     libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev \
     libxss-dev libxtst-dev libxkbcommon-dev libdrm-dev libgbm-dev \
     libgl1-mesa-dev libgles2-mesa-dev libegl1-mesa-dev \
     libdbus-1-dev libibus-1.0-dev libudev-dev libwayland-dev libdecor-0-dev liburing-dev
   ```

   **Fedora:**

   ```sh
   sudo dnf install gcc-c++ git cmake ninja-build \
     alsa-lib-devel pulseaudio-libs-devel pipewire-devel pipewire-jack-audio-connection-kit-devel \
     libX11-devel libXext-devel libXrandr-devel libXcursor-devel libXfixes-devel libXi-devel \
     libXScrnSaver-devel libxkbcommon-devel libdrm-devel mesa-libgbm-devel \
     mesa-libGL-devel mesa-libGLES-devel mesa-libEGL-devel vulkan-devel \
     wayland-devel wayland-protocols-devel libdecor-devel dbus-devel ibus-devel systemd-devel liburing-devel
   ```

   **Arch / Manjaro / SteamOS:**

   ```sh
   sudo pacman -S base-devel git cmake ninja alsa-lib jack libpulse pipewire sndio \
     libx11 libxcursor libxext libxinerama libxkbcommon libxrandr libxrender libxss libxtst \
     mesa vulkan-headers wayland wayland-protocols libdecor ibus libusb hidapi
   ```

   The Fedora and Arch lists follow SDL's own
   [Linux build notes](https://wiki.libsdl.org/SDL3/README-linux#build-dependencies).
   Check there if a package name has changed.

2. **Build and run:**

   ```sh
   git clone https://github.com/Eldricos/Reluva3D.git
   cd Reluva3D
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build
   ./build/reluva
   ```

### Windows (Visual Studio 2022)

1. **Install Visual Studio.**
   1. Run the [Visual Studio 2022 installer](https://visualstudio.microsoft.com/vs/)
      (Community edition is free).
   2. Tick the **Desktop development with C++** workload. Its default
      components include **C++ CMake tools for Windows** and a **Windows
      SDK**, the two you need.
   3. Under **Individual components**, also tick **Git for Windows**, unless
      you have Git already.
2. **Open the project.**
   1. Start Visual Studio, choose **Clone a repository**, and paste
      `https://github.com/Eldricos/Reluva3D.git`. If you've cloned it
      already, use **File > Open > Folder...** instead.
   2. Visual Studio configures the project from `CMakeLists.txt`. The first
      time, it downloads and builds SDL3 and ImGui. Wait for *"CMake
      generation finished."* in the **Output** window, with "CMake" chosen
      in its dropdown.
3. **Build and run.**
   1. In the toolbar, the configuration dropdown lists the project's
      presets (`CMakePresets.json`): choose **x64 Release (fast)** to play
      (**x64 Debug** for debugging, which runs games' own code several
      times slower). **x64 Release, Clang (fastest)** builds the x86
      emulator to faster code still; it needs **C++ Clang Compiler for
      Windows** and **MSBuild support for LLVM (clang-cl) toolset**, ticked
      under **Individual components** in the installer. If the dropdown
      shows Visual Studio's own **x64-Debug** and **x64-Release** instead,
      turn on **Tools > Options > CMake > General > Use CMakePresets.json**
      and reopen the folder.
   2. In **Select Startup Item**, next to the green ▶ button, choose
      **reluva.exe**.
   3. Press **F5** to build and run under the debugger, or **Ctrl+F5** to
      run without it.

   A console window beside the game shows Reluva's log.

**From a command prompt instead:** use the **x64 Native Tools Command Prompt
for VS 2022** (in the Start menu):

```bat
git clone https://github.com/Eldricos/Reluva3D.git
cd Reluva3D
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\reluva.exe
```

With this generator, pick Debug or Release with `--config` when building.

### macOS

1. **Install the tools:** Apple's command line tools
   (`xcode-select --install`), then CMake and Ninja, for example with
   [Homebrew](https://brew.sh): `brew install cmake ninja`.
2. **Build and run:**

   ```sh
   git clone https://github.com/Eldricos/Reluva3D.git
   cd Reluva3D
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build
   ./build/reluva
   ```

macOS builds and passes the tests and the 3D render check on Apple Silicon
in CI. It hasn't been played on a Mac yet.

### Choosing engines

`engines.cfg`, at the top of the repository, lists the engines to build, one
per line:

```
idtech3=enabled
stharbinger=enabled
newworlds=enabled
stgenerations=enabled
clue=enabled
nfs=enabled
```

- **Leaving an engine out.** Set it to `disabled` (say, one that doesn't
  build at the moment), and back to `enabled` to build it again. The next
  build picks the change up by itself, in Visual Studio too.
- **Just for your machine.** Put the lines to change in `engines.local.cfg`
  beside it. Its lines win, and git ignores it.
- **The testbed** is always built.

A typo is caught when CMake configures:

- **A line naming no engine, or a value other than `enabled` or
  `disabled`,** stops it with a message.
- **An engine folder with no line** is reported and left out.

The summary line, `Reluva engines: ...`, shows what's built.

### Build options

| Option | What | Default |
|---|---|---|
| `RELUVA_BUILD_TESTS` | the unit tests | on |
| `RELUVA_USE_SYSTEM_SDL` | use an installed SDL3 instead of building it | off |
| `RELUVA_ENGINES_FILE` | another engine list, instead of `engines.cfg` | `engines.cfg` |
| `RELUVA_UPDATE_CHECKS` | check for new releases, when libcurl is installed | on |
| `RELUVA_DISCORD_APP_ID` | the Discord application id presence needs | none: no presence |

In Visual Studio the options are under **Project > CMake Settings**.
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) has debug builds, tests, the
render check and troubleshooting.

## Using Reluva

`reluva` opens the launcher, a list of your games.

- **Add Game...** finds the games in a folder, such as an existing install,
  and plays them from there.
- **Import Game...** copies a game from its CD, a disc image, or an install
  into Reluva's own library folder. It takes only the files Reluva needs, so
  nothing has to be installed, on any system. Some engines can apply a
  game's patches and expansions as they're copied. If the source offers
  more than one supported language for the game, **Language** lets you
  pick the edition to import.
- **Start** (or a double-click) plays the selected game. Settings for the
  selected game, where an engine has them, are shown below the buttons.
- **Keys** in the list: Enter starts the selected game, Delete asks
  whether to remove it, Ctrl+F goes to the search box.

### The library

- **Views:** *Details* (columns), *Compact List* or *Large Icons*, under
  *View*. *Customize Columns...* picks the columns, among them Date
  Added, Last Played and Time Spent Playing; a column's header sorts by
  it, with blanks last.
- **Finding a game:** the search box matches names; the filters narrow by
  genre, developer, publisher, release year, theme, engine and whether
  it's installed; *Favourites Only* and a
  collection show just those. *Favourites First* keeps favourites at the
  top whatever the order. *Manage Collections...* adds, renames and
  deletes collections.
- **Scan for Games...** looks through a folder and every folder below it
  and offers each game found that isn't in the list yet.
- **A game whose folder has gone** shows *Locate Game...* in place of
  *Start*: pick where it is now, and it keeps its settings and history.

A game's *More* menu:

- **Verify Game Files** checks the files the game needs, and names any
  that are missing or damaged.
- **Move Game...** copies the game to one of the library folders, checks
  the copy, and plays it from there. A game Reluva imported is moved: the
  old folder is deleted, unless anything in it changed while it was
  copied. An install of your own is copied, and the original is left for
  you to delete; Remove can uninstall the copy.
- **Backup Game...** and **Restore Backup...** save and bring back its
  settings and saved games. A restore keeps the saves it replaces.
- **Create Desktop Shortcut** starts the game from the desktop or the
  system's menu of programs.
- **View Logs...**, **Save Diagnostic Report**, **Reset Settings...**
  (its settings back to the defaults; its saves, history and install are
  kept), and the game's folders.
- **Remove...** takes the game off the list. A game Reluva imported can
  be uninstalled with it; any other install is left where it is.

### Settings

Settings are kept at three levels, and a game takes the most specific one
set:

- **Every game:** **Settings...**, with *Every Game* chosen.
- **An engine's games:** **Settings...**, with *All <engine> Games* chosen,
  for an engine made for several games (Sith's Jedi Knight and Mysteries
  of the Sith, say). An engine's own settings, where it has some, are here
  too, and with each of its games. An engine named for its one game (Clue,
  Ultimate Yahtzee) isn't offered: its game's settings do the same.
- **One game:** *This game's settings*, under the selected game's buttons.

Each setting starts out unset: Reluva's default, or what's set at the
level above. Its list has each choice once, the one it has now marked
with where that comes from ("Off (default)", "On (every game's)");
picking that one leaves it unset, following the level above if that
changes. The settings every engine has:

| Setting | Choices | Default |
|---|---|---|
| Start in | a window, full screen | a window |
| Window size | as it is, 2x where it fits, 1x to 8x the game's picture | as it is |
| Fit | letterbox, stretch (its shape not kept), fill (its edges cut off) | letterbox |
| Scaling | any size, whole multiples only (over Fit), whole multiples down only | any size |
| Aspect | square pixels; auto (4:3 for the modes a 4:3 monitor filled, such as 320x200, or the game's own); 4:3 | square pixels |
| Overscan | none, 2% to 10% cut off each edge | none |
| Zoom | none, 110% to 200% about the centre | none |
| Pixels | sharp, nearest, smoothed, prescaled (a whole multiple, then smoothed the rest): 2D and 3D pictures alike | sharp |
| Pixels On the GPU | off; on: sharp by each pixel's area, smoothed as light | off |
| Palette On the GPU | off; on: an 8-bit game's colours looked up by the GPU, the same picture | off |
| Scanlines | none, light, medium, strong, full; with a Vulkan or Metal GPU, each line's beam wider where it's brighter | none |
| Brightness | 75% to 200%, worked out on the light | 100% |
| Contrast | 75% to 150%, about middle grey, black kept black | 100% |
| Colour vision | off; corrected for protanopia, deuteranopia or tritanopia; shown as one sees ([presentation.md](docs/common/graphics/presentation.md#colour-vision-and-the-processors-adjustments)) | off |
| CRT preset | none, PC monitor, television, arcade, LCD: the settings below to start from | none |
| Mask | none, light, medium, strong | none |
| Mask type | aperture grille, slot mask, shadow mask | aperture grille |
| Convergence | none to a pixel: red and blue either side of green | none |
| Double scan | off, auto (240 lines or fewer), on: each line shown as two of the tube's | off |
| Curvature | flat to strong: the picture bent as a tube's glass, the mouse following | flat |
| Rounded corners | square to round | square |
| Bloom | none to strong: bright parts glowing out | none |
| Halation | none to strong: a warm haze of all the light | none |
| Composite colour | none to strong: colour smeared as a television's signal | none |
| Persistence | none to long: each frame fading over the next | none |
| Interlace | off, on: every other line a frame | off |
| Vignette | none, light, medium, strong: the corners darkened | none |
| Vertical sync | on, off, adaptive: late frames shown at once, torn, where the renderer offers it | on |
| Black frame insertion (Advanced, experimental) | off; on: black refreshes between pictures on a display of 120 Hz or more, with vertical sync | off |
| Master volume | 0% to 200% | 100% |
| Music, speech and effects volume | 0% to 200% each, a share of the game's own volume of that kind, where its menus set one | 100% |
| Surround (Advanced) | off; Pro Logic, to a 4.0 or 5.1 device; passive matrix; headphones, folded back to stereo | off |
| Resampling (Advanced) | default: each sound as it plays between its samples; nearest sample; linear; cubic ([mixer.md](docs/common/audio/mixer.md)) | default |

Pixels On the GPU, Palette On the GPU, Brightness, Contrast, Convergence,
Curvature, Rounded Corners, Bloom, Halation, Composite Colour, Persistence and Interlace need
a Vulkan or Metal GPU; without one they do nothing.

**Display profiles** keep a look under a name. *Manage Display
Profiles...*, under the display settings, makes and edits them: its
sliders and lists are the picture's filtering and the tube's looks, shown
live on the testbed's moving pattern as a game would show them. A game, an
engine or every game can then have a *Display Profile*, which is the whole
of its look in place of the page's own rows.

**Graphics**, a page for the games drawn in 3D on the graphics card
(Midtown Madness 2, the Agatha Christie games, Elite Force, Need for Speed
III, Jedi Knight and Mysteries of the Sith on the card, and The Fallen),
draws them with the player's own render scale (1x to 4x, or as the
window), anti-aliasing (as the game, off, 2x, 4x, 8x), texture filtering (trilinear), anisotropic filtering (off to 16x) and
texture detail (sharper or softer), whatever the game's own settings ask;
each as the game by default
([the Graphics page](docs/common/graphics/graphics-options.md)).

They're stored in `reluva.ini`: every game's in `[reluva]`, an engine's in
`[engine:<engine>]`, a game's in its own section. An older Reluva's
`smooth` key becomes `pixels` (`smooth=1` is `pixels=smooth`) the first
time this one starts, and in a library export or game backup it restores.

In a game:

- **Ctrl+F5** returns to the launcher.
- **Alt+Enter** toggles fullscreen.
- **F12** saves a screenshot (or F11 or Print Screen, or none: *Screenshot
  shortcut*): of the window as it shows the game, or of the game's own
  picture at its own size (*Screenshot of*).
- **Pause** pauses, where the game's settings allow it.
- **Next Pixels** and **Next Aspect** shortcuts, none unless chosen in the
  game's settings (Ctrl+F9 to Ctrl+F11), switch those display settings
  until the game ends.
- **Slower** and **Faster** shortcuts, none unless chosen likewise, move
  *Game Speed* a step, from 25% to 400%, in a game that offers it (the
  windows engine's): slow motion or fast-forward, its sound with it.
- **Record**, none unless chosen likewise, starts and stops recording the
  game's picture and sound to an AVI file in its saves folder's
  `recordings`, as Motion JPEG or uncompressed.

Each is Reluva's only with exactly its modifiers held: with Ctrl, F12 is
the game's. A word at the window's top left says what a shortcut did.

What each game's keys are is in its engine's docs.

### The data viewer

`reluva-viewer` is for working on the engines: it shows what a game's
files hold (models, textures, maps, sounds, text) in its engine's
viewer, from the same list of games as the launcher. `reluva`, the program
players get, has none of it. Each engine's docs list its viewer's pages
and keys.

### From the command line

| Command | What it does |
|---|---|
| `reluva <name>` | Starts a game from the launcher's list directly, by its entry's name |
| `reluva-viewer` | The data viewer, with the launcher's list of games |
| `reluva-viewer <name>` | A game from the launcher's list in its engine's data viewer |
| `reluva-viewer <folder>` | The game in a folder in its engine's data viewer, without adding it |
| `reluva-viewer testbed` | The test pattern: **Esc** to exit, **Space** for a tone, **C** for a cursor of its own |
| `reluva-viewer --list` | Lists the engines that have a data viewer |
| `reluva --hash <files...>` | Prints files' detection signatures, for an engine's table of releases |
| `reluva --detect <folders...>` | Lists the games found in each folder |
| `reluva-tool` | Developer tools for studying games' files: `reluva-tool <engine> <command>`; alone, it lists the engines and the commands for any game |

From a build folder, `reluva-viewer`'s **Tests...** button runs the
build's tests, including the game-files tests on the games in its list
([DEVELOPMENT.md](docs/DEVELOPMENT.md#the-tests-window)).

### Where Reluva keeps its files

Everything goes in SDL's preferences folder for Reluva:

| System | Folder |
|---|---|
| Linux | `~/.local/share/reluva/reluva/` |
| Windows | `%APPDATA%\reluva\reluva\` |
| macOS | `~/Library/Application Support/reluva/reluva/` |

In it:

- **`reluva.ini`:** the launcher's list of games, and the settings (for
  every game, each engine's games, and each game).
- **`games/<name>/`:** each game's own files: its settings, saved games,
  screenshots and downloads.
- **`library/`:** games copied by *Import Game...*.
- **`reluva.log`:** Reluva's messages (errors, warnings, what an engine
  reports), also written to the console; the run before's is kept as
  `reluva-previous.log`. Send it with a problem report.
- **`logs/<name>/`:** each game's last five runs' messages, one file a
  run, named by the date and time it started. *View Logs...* in the
  game's *More* shows them.
- **`reports/`:** diagnostic reports, saved by *Save Diagnostic Report*
  in a game's *More* or in *System Information*, to attach to a bug
  report: the system, the game's settings and logs, with the home folder
  written `~`. Reluva sends nothing itself.

**Portable mode** (*Settings*, restart required) keeps all of this in
`reluva-data/` beside the program instead, for a copy of Reluva on a
removable drive; a `portable.flag` file beside the program turns it on.
Turning it on offers to copy the existing data over first.

## Repository layout

```
src/
  base/              main.cpp: the program
  common/            the core the rest builds on: the System interface, events, config and
                     settings, case-insensitive file lookup, byte streams, detection, archives
                     (folders, .zip/.pk3) and search sets, PKWARE DCL, Wise installers, PE files,
                     text, hashes, logging
  audio/             sound decoders, streams and the mixer: WAV (PCM, IMA ADPCM), MP3, raw PCM,
                     EA-XA and MicroTalk; a Dolby Pro Logic decoder model
  video/             video decoders: Bink, Smacker, Cinepak and Indeo 5 in AVI
  graphics/          surfaces and 8-bit drawing, palettes, fonts (built-in and TrueType),
                     cursors, the 3D rendering interface (gfx3d.h) and software 3D (soft3d/),
                     GPU compute, and the Glide stand-in's pipeline (glide/)
  image/             pictures (TGA, JPEG, PNG, BMP)
  emulation/x86/     an x86 emulator (with a JIT on x86-64) and stand-ins for Windows,
                     DirectX, A3D and Glide, for games' native code
  backends/          the only code that touches SDL or the system: platform/sdl3/ (window,
                     input, audio), graphics/sdl3/ (2D and 3D on SDL's GPU API),
                     networking/sockets/
  gui/               the launcher (Dear ImGui)
  engines/           one folder per engine, each laid out the same way
                     (docs/ADDING_AN_ENGINE.md), plus registry.cpp listing them
  devtools/          reluva-tool, with its commands for any game, and reluva-render-check
tests/               the tests (reluva-tests) and their data: shared code's in common/, each
                     engine's in engines/<engine>/
tools/               scripts for working on Reluva (docs checks, moving files)
third_party/         outside code built in, each with its licence (minimp3, stb_image,
                     stb_truetype, stb_vorbis, dr_flac, Nuked OPL3, musl's maths, the Liberation
                     fonts)
docs/                documentation: shared in docs/common/, each engine's in docs/engines/<engine>/
```

Each folder under `src/` that is a library has its own `CMakeLists.txt`
and links only the libraries it uses: `reluva_common`, then
`reluva_audio`, `reluva_graphics`, `reluva_image`, `reluva_video` and
`reluva_emulation`. Engines link `reluva_shared`, which is all of those,
and nothing else under `src/`.

Engines use only the shared code (`common/`, `audio/`, `video/`,
`graphics/`, `image/`, `emulation/`) and `src/engines/engine.h`. They
never include SDL.

## Documentation

[docs/README.md](docs/README.md) is the map. In short:

- [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md): working on Reluva.
- [docs/CODING_GUIDE.md](docs/CODING_GUIDE.md): how its code is written.
- [docs/COMMIT_STANDARD.md](docs/COMMIT_STANDARD.md): how its commits and
  pull requests are written.
- [docs/DOCUMENTATION_STANDARD.md](docs/DOCUMENTATION_STANDARD.md): how its
  docs are laid out, named and written.
- [docs/common/](docs/common/): formats and components shared by engines.
- `docs/engines/<engine>/`: everything about one engine and its games.

## Adding an engine

```sh
cmake -DENGINE=<name> -DTITLE="<Name shown>" -P cmake/NewEngine.cmake
```

starts one from a template: its folder in `src/engines/`, its first
`reluva-tool` command, its tests and its docs folder, and its line in
`engines.cfg`. It builds and passes its tests from the start.
[docs/ADDING_AN_ENGINE.md](docs/ADDING_AN_ENGINE.md) goes from there to an
engine that runs a game.

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) first: only clean-room work is
accepted. Code follows [docs/CODING_GUIDE.md](docs/CODING_GUIDE.md), and
docs follow [docs/DOCUMENTATION_STANDARD.md](docs/DOCUMENTATION_STANDARD.md),
and commits and pull requests
[docs/COMMIT_STANDARD.md](docs/COMMIT_STANDARD.md).

## License

Copyright (C) 2026 The Reluva contributors.

Reluva is free software, licensed under the GNU General Public License,
version 3 or (at your option) any later version. [LICENSE](LICENSE) is the
license's text, as the Free Software Foundation publishes it; it isn't
changed. Each source file says the same in its first lines
(`SPDX-License-Identifier: GPL-3.0-or-later` and the copyright line), as
the license's "How to Apply These Terms" asks; `tools/check-headers.py`
checks that every file does. Code in `third_party/` keeps its own
licenses.

The Liberation fonts built in (`third_party/liberation/`) are under the SIL
Open Font License 1.1. GNU Unifont's glyphs for the DOS machine's text
modes (`third_party/unifont/`) are under the GNU GPL version 2 or later,
taken under version 3.

The Indeo 5 decoder (`src/video/indeo5*`) is derived from FFmpeg's
LGPL 2.1+ decoder by Maxim Poliakovski, used under the GPL 3 as the LGPL
allows.

Reluva doesn't include any game data. Games and their assets remain the
property of their respective owners.
