# Star Wars Battlefront: plan

Written from a survey of the English retail release (three CDs' images and
a folder installed from them), before any code. The survey used throwaway
scripts and a disassembler.

## Goal

The English Windows release, version 1.0 (Pandemic Studios, LucasArts,
2004), imported once and played from its own files with no CD: the menus,
Instant Action on every map, both campaigns, Galactic Conquest, profiles
and saves, and multiplayer between copies of Reluva. It's a native engine:
the game's own program isn't run.

### What the install holds

2.9 GB in 193 files. All but `device.def` under `GameData/Data/_LVL_PC/`
is one container format, `ucfb`.

| Where | What |
|---|---|
| `GameData/Battlefront.exe` (5,128,192 bytes, 29 August 2004) | The program: Visual C++ .NET 2003, Direct3D 9, DirectSound, DirectInput 8, Winsock, Bink |
| `core.lvl` | 5 fonts, 6 text tables, 26 shader sets |
| `Common/ENG/common.lvl`, `Shell/ENG/shell.lvl` | 107 scripts, the menus' pictures and models, effects, shared classes |
| `mission.lvl` | 44 nested levels, a mission script in each |
| `BES`, `END`, `GEO`, `HOT`, `KAM`, `KAS`, `NAB`, `RHN`, `TAT`, `YAV` | 21 maps' files |
| `SIDE/` | Ten files of units, vehicles and weapons, nested by unit |
| `FPM/` | First-person models |
| `Load/` | Loading screens |
| `Sound/` | 1 sample bank and 13 files of streams and sound properties, 816 MB |
| `Movies/shell.mvs` | 55 Bink films end to end, 843 MB |
| `device.def` | Text: video cards and the settings each starts with |

The CDs hold an InstallShield 7 setup, the version
[installshield.md](../../../../common/installshield.md) covers, and
`Battlefront.exe` and the documents loose on disc 1
([files.md](formats/files.md#the-cds)).

### What the survey found

- **The container is simple.** A chunk is a 4-byte tag, a 4-byte size and
  its data, padded to 4 bytes, and chunks nest. Every `.lvl`, `.bnk` and
  `.mvs` file was walked from its first top-level chunk to its last
  without an error.
- **Hashed names are FNV-1a**, 32 bits, whatever the capitals. The
  sound files' tags match `SampleBank`, `StreamList`, `Stream`, `Info`,
  `Name`, `NumSamples`, `Frequency`, `Size` and others.
- **Much of the game is data.** 1,519 classes (soldiers, weapons, shots,
  explosions, vehicles, props) are a base class's name and a list of
  properties. They use 52 base classes, so those are the behaviours to
  write.
- **The properties' names are hashed.** Of 796 different hashes, 789 are
  named ([classes.md](formats/classes.md#the-properties-names)). Their
  values are plain text.
- **The menus and mission rules are Lua 4.0 bytecode:** 151 scripts, all
  with one header, whose numbers are 32-bit floats. The program names
  Lua 4.0.1. The scripts call the program by name: 452 functions start
  with `ScriptCB_`, and the missions' have plain names (`AddUnitClass`,
  `SetReinforcementCount`).
- **Textures** are in nine of Direct3D's own formats
  ([textures.md](formats/textures.md)).
- **Shaders** are Direct3D 9 bytecode in `core.lvl`, by 26 kinds: normal,
  bump, specmap, detail, scroll, refraction, terrain, foliage, water,
  ocean, sky, particles, shield and others. The models use seven.
- **Model vertices** come in 12 layouts, packed and unpacked.
- **Sounds** are 16-bit PCM in the bank and IMA ADPCM in the streams
  ([sounds.md](formats/sounds.md)).
- **Films** are Bink `BIKi`, 23 with sound, for which
  [bink.md](../../../../common/video/bink.md) describes Reluva's decoder;
  not yet tried on these.
- **Multiplayer** was for 2 to 32 players over a LAN or GameSpy, says the
  readme.

### The program and its copy protection

`Battlefront.exe` is wrapped by SecuROM *(inferred)*: two sections with
random names (`.kmxjwk`, `.ipff`), the entry point in the first, and
SecuROM's `CmdLineExt` library inside.

- **The game's own code is readable as it is in the file.** `.text` has
  the entropy of ordinary code (6.1 to 6.7 bits a byte in nearly every
  64 KB) and disassembles from its first function.
- **Some calls go through the protection:** about 250 through a table in
  its section and about 100 straight into its sections, by a scan of the
  bytes that may count a few wrongly. What those do has to be worked out
  from the code around them.
- **It isn't bypassed.** The code is read as it lies in the file. The
  program isn't unpacked, patched or run past its check, and no copy with
  the protection removed is used, the rule Midtown Madness 2's
  [REVERSE_ENGINEERING.md](../../../age/games/mm2/REVERSE_ENGINEERING.md#ground-rules)
  sets.

### Sources that may be used

- The game's files, its program as above, and the original running on a
  Windows PC, with recordings.
- Published modding documentation, for the properties' names and meanings.
  What a search found
  ([one site](https://sites.google.com/site/swbf2modtoolsdocumentation))
  is about Battlefront II (2005), so each fact from it is checked against
  this game's files and marked *published*.
- Lua 4.0.1's own source and manual, from lua.org.
- **Not used:** the code of the community's tools and libraries for these
  files, whatever their licences, and any leaked source.

### What Reluva has, and what's missing

| Need | There now | To add |
|---|---|---|
| CD import | ISO 9660, InstallShield 7, three discs in one plan | Nothing |
| Films | Bink, and reading them out of `shell.mvs` | Nothing |
| 3D drawing | `gfx3d.h`: textures, blending, stencil, lights, fixed draw states, and draws of several textures with light and fog of their own | The kinds of shading not drawn yet ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)) |
| Scripts | Lua 4.0.1, and the menus' and missions' functions | Nothing |
| Network | `net.h`, `meeting.h`, `crypto.h` | A session protocol for 32 players |
| World | Terrain, collision, skeletal animation, soldiers and the computer's, vehicles, guns, heroes, weather | What [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) lists |

## Phases

Each phase ends with something that runs, is tested, documented and
committed. `nab1` is the map to begin with: it has the fewest models.

1. **The engine's start** (done): the template (engine `zero`, "Zero"), in
   the family layout with this game as `swbf`; the standard pages; the
   row in the main README's table; the files' facts on
   [their own pages](README.md#this-folder).
2. **The container and the names** (done): the `ucfb` reader, the name
   hash, and `reluva-tool zero` commands that list a file's chunks and
   check every file. A table of property names, each with its source, and
   a command that counts those still unnamed. Gate: every file read, every
   chunk kind counted.
3. **Detection and import** (done): the retail release recognised;
   import from the three discs or their images; `missingParts` where files
   are absent; Verify Game Files. Gate: an import from the discs matches
   the install, file for file.
4. **Pictures, models and maps in the data viewer** (done): textures, fonts,
   text, models with their skeletons and animations, terrain, sky and a
   map's objects in place. Gate: every texture, model and map opens.
5. **Drawing as the game does** (done but for the comparison): the
   additions to `gfx3d.h` as a `common/` branch of their own, with the
   render check; then the materials, terrain, foliage and water. Shadows
   and effects come with the soldiers and weapons that have them, in
   phase 8: a map as it starts has none. Gate: `nab1` flown through,
   compared with the original's picture; there's no picture of the
   original's yet.
6. **Scripts and the menus** (done): Lua, then the functions the menu scripts
   call; the films and the interface's sounds. Gate: from the logos
   through every menu to a map's loading screen, by the game's own
   scripts.
7. **Sound** (done but for hearing it): banks, streams, sound properties,
   3D sound, music and voices, and what a map has to sound by itself. What
   a battle asks for (its music, its triggers, engines) comes with it, in
   phases 8 to 10. Gate: every sample and stream decodes.
8. **A soldier on a map** (done but for the comparison, and hearing it):
   collision, moving, jumping, crouching, prone and rolling, the cameras,
   first-person models, weapons, shots, explosions, damage. Gate: each
   class of each side spawned and fought with on `nab1`.
9. **A battle** (done but for the comparison, and hearing it): the mission
   scripts' functions, command posts, reinforcements, spawning, the HUD and
   map, computer soldiers on the map's own paths and hints. Gate: Instant
   Action on `nab1` won and lost.
10. **Every map** (done but for the comparison, and hearing it): walkers, hovercraft, flyers, turrets, droids, heroes,
    natives, and each map's own features. Gate: every mission script runs
    to a win and a loss.
11. **The whole single-player game** (done but for the comparison, and
    hearing it): both campaigns, Galactic Conquest,
    difficulty, profiles, statistics and saves. Gate: each played to its
    end.
12. **Multiplayer** (done but for the comparison, and playing it over a real
    network): Reluva to Reluva over a LAN and the Internet
    ([multiplayer.md](systems/multiplayer.md)).
13. **The launcher checklist and a playthrough** (a person's part is left):
    every item of the
    [launcher checklist](../../../../launcher-integration.md#checklist) is
    done, or its reason given: Game Controls, pausing, the frame rate, and
    the game-files test. A whole playthrough by a person, compared with the
    original, and a game on two computers are still to do, by the steps in
    [TESTING.md](TESTING.md#a-playthrough-by-hand).

### Risks

- **The computer soldiers and the vehicles are compiled code**, in a
  program of about 2.6 MB with no symbols. They're the largest part of
  the work, and the likeliest to feel different from the original.
- **Property names.** One that no allowed source gives stays a hash, and
  what it does has to be found from the code that reads it.
- **The original has to be seen running,** for timings and feel. The
  retail copy needs its disc and a Windows that still runs its
  protection; without either, more stays in `UNCONFIRMED.md`.
- **Other releases differ.** Patches and the later download editions exist
  and are said to change the balance. Only 1.0 is planned for until
  another is to hand.
- **Drawing is shared code.** What phase 5 adds must leave the other
  engines' pictures as they are.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | One engine, `zero`, in the family layout, with this game as `swbf` | Zero is the modding community's published name for Pandemic's engine, which Battlefront II (2005) is said to use too. No other game's files have been checked, so pages stay in this game's folder |
| December 2026 | Reimplement the game natively, rather than host its program | Hosting would mean running or defeating the copy protection. It would also need Direct3D 9, which the emulator lacks. Scripts, classes, paths and effects are data, so a native engine has much to go on |
| December 2026 | Read the program only as it lies in its file | See [the program](#the-program-and-its-copy-protection) |
| December 2026 | Run the game's own scripts, with no menu or mission rule rewritten in C++ | They hold the original's rules |
| December 2026 | Prefer Lua 4.0.1 itself, in `third_party/`, over an interpreter of our own; its licence is to be checked against the GPL first (done: it's compatible) | The scripts are its bytecode, and the original interpreter gives the original's behaviour |
| December 2026 | Write the shading anew for each of the 26 kinds, with the game's bytecode as the reference | The backend compiles its shaders beforehand |
| December 2026 | Multiplayer is Reluva to Reluva | GameSpy's servers have closed, and the original's protocol isn't documented |
| December 2026 | Every machine works out the whole battle from what everybody does, in the same steps | Only moves are sent, however many soldiers there are, and the engine's sums already come out the same on every system. The price is that who comes late has to work out what they missed |
