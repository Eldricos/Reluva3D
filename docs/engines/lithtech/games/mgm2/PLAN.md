# Mini Golf Master 2: plan

## Goal

The English Windows release (3LV Games, eGames, one CD), imported from
the CD or from an installed folder and played from its own files, as the
original plays it: the menus, a game for one to four players at either
skill, all 18 courses with their cups and unlocking, practice, the hall
of fame, the settings, sound and music, and progress kept between games.

It's also the first game on a LithTech engine that others could join.

### What the files and a first run show

- **The game is a LithTech title.** `client.exe` is Monolith's engine. The
  game's own code is in two libraries, and nothing is packed or encrypted
  ([files.md](formats/files.md)).
- **All the data is in one archive,** and every hole is a world of its own.
  The archive reads whole ([rez.md](formats/rez.md)), and so do the
  163 worlds, whose objects are of only 16 classes
  ([dat.md](formats/dat.md)).
- **The CD alone is enough.** Reluva's zip reader opens the installer as it
  is, and every file of the game comes out as the install has it
  ([files.md](formats/files.md#the-installer)).
- **The game's own program runs in the x86 emulator,** at 60 frames a
  second, from the menu to a course's last score card
  ([running.md](systems/running.md)).

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template (`cmake/NewEngine.cmake`,
   engine `lithtech`, "LithTech"), in the
   [family layout](../../../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one)
   with this game as `mgm2`; the standard pages; the rows in the READMEs'
   tables; the facts above on their own pages.
2. **Shared code** (done): what the game
   [needs of the emulator](systems/running.md#what-it-needs-of-the-emulator),
   in the Windows and DirectX stand-ins, each with a unit test on data made
   in code and its page in `docs/common/`.
3. **Detection and import** (done): `kVariants` keyed on `client.exe`,
   `cshell.dll`, `object.lto` and `MINIGOLF.REZ`, not on the launcher.
   *Add Game...* on an installed folder. *Import Game...* from the CD, its
   image or an installed folder, into one folder that needs no CD. The
   installer is opened by `ZipArchive`.
4. **The host, with a gate** (done): `client.exe` run by the engine as the
   launcher starts it, with the picture, keys, mouse and sound passed on.
   Gate: from the menu, a nine-hole game for two played to its score card,
   with no flicker or stall, twice in a row with the same saves folder. The
   host has to keep the loader thread from being interrupted between its
   reply and the end of its request
   ([running.md](systems/running.md#a-request-lost-between-two-threads)).
   If the gate can't be met, the decision to host is looked at again.
5. **Settings and saves** (done): the profiles, `autoexec.cfg`, the hall of fame
   and the unlocked courses kept under the player's saves folder, and what
   the launcher and the game's Settings menu offer as the engine's
   options. The software renderer, other resolutions and joysticks tried,
   and each supported or explained.
6. **Readers and the data viewer** (done): REZ, DTX, SPR, PCF, DEF, ABC and DAT,
   each with a page in `formats/`, unit tests and a `reluva-tool lithtech`
   command that checks every file of its kind. The viewer shows textures,
   fonts, models and worlds. The DAT geometry is the hard part, and has a
   gate: all 163 worlds read to the last byte and look right drawn. The
   game doesn't wait for this phase, which can run beside 4 and 5.
7. **The launcher checklist** (done): every item of the
   [checklist](../../../../launcher-integration.md#checklist), done or
   explained. The bindings are in the game's `default.cfg`; its manual is
   `instructions.htm`.
8. **Testing and a playthrough** (the tests done, the playthrough next): the
   basic engine test on a small made-up install; the game-files test
   (`RELUVA_MGM2`), which loads all 162 holes and plays a scripted route; a
   playthrough of every cup by a person, compared with the original running
   ([TESTING.md](TESTING.md#a-playthrough-by-hand)). A script has played
   every course meanwhile, and a recording of the original agrees with
   Reluva ([running.md](systems/running.md#beside-the-original)).

### Risks

- **Leaked or unlicensed LithTech source.** Copies are public, and none is
  opened ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#ground-rules)).
  Everything comes from this game's own files and programs.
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
  They have textures but no worlds under that name, bar perhaps one
  ([dat.md](formats/dat.md#open-questions)).
- **Movies are named but not shipped** (`ThirdLaw.smk`, `IntroCine` and
  others). None was missed in play; the original has yet to confirm it.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | One engine, `lithtech`, in the family layout, with this game as `mgm2` | The engine and its formats are Monolith's, shared by many games, so it's named for them, as `phoenixvr` and `ishell` are. The CD's own label is `MGM2`. Pages stay in this game's folder until a second game shares them |
| December 2026 | Run the game's own code in the x86 emulator, as LEGO Island and Jinx at the Sphinx do, with a gate (phase 4) | A throwaway host played a putt, with a few gaps to fill in shared code, and the host kept meets the gate. The rules, the ball and the renderer are then the original's. A native engine would need the whole world format, the physics and the menus worked out first |
| December 2026 | Write the readers and the viewer all the same | They're how the files are checked and documented, and they keep a native engine possible: the worlds use only 16 classes |
| December 2026 | The game's launcher isn't run | Reluva's launcher takes its place. All it gives the game is a command line, which has been read |
| December 2026 | Gaps in Windows and DirectX are filled in the shared folders | They're faults or missing calls any hosted game could meet |
| December 2026 | The CD's installer is read as a zip archive, not as a Wise installer | It has a zip directory, with names. `common/wise.cpp` reads installers without one, and would have to be extended |
