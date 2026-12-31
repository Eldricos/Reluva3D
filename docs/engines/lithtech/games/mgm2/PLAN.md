# Mini Golf Master 2: plan

## Goal

The English Windows release (3LV Games, eGames, one CD), imported from
the CD or from an installed folder and played from its own files, as the
original plays it: the menus, a game for one to four players at either
skill, all 18 courses with their cups and unlocking, practice, the hall
of fame, the settings, sound and music, and progress kept between games.

It's also the first game on a LithTech engine that others could join.

### What the files show

From a first look at the CD's image, an installed folder and a throwaway
host. Each fact moves to its own page, with its source, in phase 1.

- **The game is a LithTech title.** `MiniGolf.exe` is only a launcher. It
  starts `client.exe`, Monolith's engine, which calls itself "LithTech
  build 25.1NMC". The game's own code is in `cshell.dll` (menus, camera,
  panels, scoring) and `object.lto` (the course's objects) *(inferred from
  their exports and strings)*. `d3d.ren` and `Soft.ren` draw, in Direct3D
  and in software. `server.dll` isn't loaded for a game on one machine.
  None of them is packed or encrypted.
- **It's a re-issue of Mini-Golf Megaworld,** by
  [MobyGames](https://www.mobygames.com/game/windows/mini-golf-master-2),
  and its window and main menu still say so. Its programs are dated June
  2002, and the CD, labelled `MGM2`, June 2005.
- **The engine build is KISS: Psycho Circus's** *(inferred)*: that game's
  names are all through the files and strings.
- **All the data is in one archive,** `MINIGOLF.REZ`, in Monolith's REZ
  format. A prototype lists and extracts all of it: 1,214 `DTX` textures,
  258 PCX pictures, 163 `DAT` worlds, 101 WAV sounds, 59 `ABC` models, 18
  `SPR` sprites, 18 `PCF` fonts, 18 `DEF` course descriptions, and others.
- **Every hole is a world of its own.** 18 courses of 9 holes are 162
  worlds, plus a `MEDIEVILLE-10.DAT` that belongs to no course. All are
  version 127. A prototype reads the object list of every one, to the
  byte. They use only 16 classes, such as `ballStart_t`, `inHole_t`,
  `ballTeleport_t`, `invalidArea_t` and `CWater`. Their geometry hasn't
  been worked out.
- **Settings, key bindings and progress are text:** console variables and
  binding lines in `default.cfg`, `autoexec.cfg` and a file per profile.
- **The CD's installer can be read.** `setup.EXE` is a Wise installer of a
  kind `common/wise.cpp` doesn't read yet, with a zip header before each
  file. A prototype unpacks all 151 entries with every size and CRC right.
  134 of the 137 installed files are identical to theirs. The other three
  are written by the installer.

### What hosting it shows

`client.exe` was run in the x86 emulator with a throwaway host, not kept.
With the changes below it reaches the menus, loads and draws all nine
holes of Wood Ridge A, and plays a putt, by keyboard and by mouse: the
meter swings, the ball rolls, the camera follows, and the next putt is
set up. It runs at 40 to 77 frames a second at 640 x 480 on a four-core
cloud machine, with Direct3D drawn in software and up to two other copies
running beside it.

What it needed, or still lacks:

- **The launcher's command line.** It gives `-rez` three times: for
  `Music.rez` (not on the CD), for `MiniGolf.rez`, and for the game's
  folder itself (`MiniGolf.exe`, 0x40508d). Without the third,
  `default.cfg` isn't found and no key works in play. With the game at the
  drive's root, `client.exe` didn't find `de_msg.dll`, so it goes in a
  folder.
- **An empty data format in DirectInput.** The engine tries each device
  with a `DIDATAFORMAT` of no objects. The stand-in refuses it, so the
  game drops the keyboard and the mouse.
- **`LoadLibrary` by a full path** loads a DLL again when it's already
  there. The second copy of `object.lto` broke the first.
- **`LoadLibraryExA` for a DLL's resources only** isn't given one that
  isn't loaded yet, as `CRes.dll` and `SRes.dll` are.
- **`FindFirstFileA` misses the game's own files** in a folder the save
  folder also has. The second start then finds no `MiniGolf.rez`, and
  quits.
- **Calls not stood in for:** DirectPlay's ordinals 1 and 2, and
  `SetPriorityClass`, `HeapCompact`, `GetTempFileNameA`,
  `GetUserDefaultLCID`, `EnumSystemLocalesA`, `FatalAppExitA` and
  `GetDoubleClickTime`. Some are there already for a host that asks for
  the later Windows calls (`provideXpCalls`).
- **The panels lag and flicker:** the game draws them only when they
  change, and each screen buffer keeps an older picture *(seen, not
  traced)*.
- **One early start stalled** connecting to the game's own local server,
  before the changes above were all in. The nine games started since
  haven't *(seen, not traced)*.
- **The menu's pointer doesn't follow the mouse.** It shows, and clicks
  reach the menu, but it stays near the left edge *(seen, not traced)*.
- **Sound isn't checked.** Miles starts, and fills and plays DirectSound
  buffers, but nobody has listened to it.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): the template (`cmake/NewEngine.cmake`,
   engine `lithtech`, "LithTech"), in the
   [family layout](../../../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one)
   with this game as `mgm2`; the standard pages; the rows in the READMEs'
   tables; the facts above on their own pages.
2. **Shared code:** the Windows and DirectX gaps above, and the zip-headed
   kind of Wise installer, each with a unit test on data made in code and
   its page in `docs/common/` brought up to date. They change what every
   hosted game uses, so the other engines' tests are run too. They can go
   first, on a `common/` branch of their own.
3. **Detection and import:** `kVariants` keyed on `client.exe`,
   `cshell.dll`, `object.lto` and `MINIGOLF.REZ`, not on the launcher.
   *Add Game...* on an installed folder. *Import Game...* from the CD, its
   image or an installed folder, into one folder that needs no CD.
4. **The host, with a gate:** `client.exe` run by the engine as the
   launcher starts it, with the picture, keys, mouse and sound passed on.
   Gate: from the menu, a nine-hole game for two played to its score card,
   with no flicker or stall, twice in a row with the same saves folder. If
   it can't be met, the decision to host is looked at again.
5. **Settings and saves:** the profiles, `autoexec.cfg`, the hall of fame
   and the unlocked courses kept under the player's saves folder, and what
   the launcher and the game's Settings menu offer as the engine's
   options. The software renderer, other resolutions and joysticks tried,
   and each supported or explained.
6. **Readers and the data viewer:** REZ, DTX, SPR, PCF, DEF, ABC and DAT,
   each with a page in `formats/`, unit tests and a `reluva-tool lithtech`
   command that checks every file of its kind. The viewer shows textures,
   fonts, models and worlds. The DAT geometry is the hard part, and has a
   gate: all 163 worlds read to the last byte and look right drawn. The
   game doesn't wait for this phase, which can run beside 4 and 5.
7. **The launcher checklist:** every item of the
   [checklist](../../../../launcher-integration.md#checklist), done or
   explained. The bindings are in the game's `default.cfg`; its manual is
   `instructions.htm`.
8. **Testing and a playthrough:** the basic engine test on a small made-up
   install; the game-files test (`RELUVA_MGM2`), which loads all 162
   holes and plays a scripted route; a playthrough of every cup by a
   person, compared with the original running.

### Risks

- **Leaked or unlicensed LithTech source.** Copies of several LithTech
  games' source are public, and we haven't established that any may be
  used. None is opened, whatever its page says, and no name is taken from
  one. Everything comes from this game's own files and programs.
- **The ball has to roll as it did.** The hosted code's arithmetic depends
  on the emulator's x87 unit and on the frame rate. A long putt is
  compared with the original's at several frame rates before the pacing is
  settled.
- **World version 127 has no public description we found.** Community
  readers for LithTech files are leads only, for other versions, and each
  fact is checked against the files.
- **The original has to be seen running.** The panels, the sound and the
  speed of play need a recording, or a Windows machine that still runs it.
- **"The Lost Holes"** turn up only in the Random course, by the readme.
  They have textures but no worlds under that name. `MEDIEVILLE-10.DAT`
  may be one *(guessed)*.
- **Movies are named but not shipped** (`ThirdLaw.smk`, `IntroCine` and
  others). They look like leftovers, to confirm in phase 4.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | One engine, `lithtech`, in the family layout, with this game as `mgm2` | The engine and its formats are Monolith's, shared by many games, so it's named for them, as `phoenixvr` and `ishell` are. The CD's own label is `MGM2`. Pages stay in this game's folder until a second game shares them |
| December 2026 | Run the game's own code in the x86 emulator, as LEGO Island and Jinx at the Sphinx do, with a gate (phase 4) | The throwaway host already plays a putt, with a few gaps to fill in shared code. The rules, the ball and the renderer are then the original's. A native engine would need the whole world format, the physics and the menus worked out first |
| December 2026 | Write the readers and the viewer all the same | They're how the files are checked and documented, and they keep a native engine possible: the worlds use only 16 classes |
| December 2026 | The game's launcher isn't run | Reluva's launcher takes its place. All it gives the game is a command line, which has been read |
| December 2026 | Gaps in Windows, DirectX and Wise are filled in the shared folders | They're faults or missing calls any hosted game could meet |
