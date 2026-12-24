# StarCraft: plan

## Goal

The English Windows release (Blizzard Entertainment, 1998), patched to
1.05, installed or from its CD image, imported once and played from its
own files with no CD in a drive: the movies, the menus, the three
campaigns and the tutorial, Enslavers and the other maps, custom games
against the computer, saving and loading, with sound and music, and games
between two players on a local network.

Not in this goal: Brood War (the files here don't have it; phase 8 says
what it would need), Battle.net, whose servers for this version aren't
ours to stand in for, and the map editor, `StarEdit.exe`.

### What the files show

From a first look at the installed folder and the CD's image. Each fact
moves to its own page, with its source, in phase 1.

- **The program** is `StarCraft.exe`, 1,042,432 bytes, file version
  1.12.0.0, linked 8 March 1999; `patch.txt` calls it 1.05. It isn't
  packed or encrypted, and the CD has no copy protection beyond a check
  for the disc. It looks for `Broodat.mpq`, so it knows of Brood War.
- **`storm.dll`** is Blizzard's own library: archives, windows, drawing,
  sound and networking, 275 functions known only by number. The program
  uses 115 of them.
- **The data is in MPQ archives:** `StarDat.mpq` (2931 files),
  `patch_rt.mpq` (56), and one inside the CD's `INSTALL.EXE`, from byte
  0x42000 (892). The patch's come first, then `StarDat.mpq`'s, then the
  CD's. A prototype reads every file whose name is known: 2351, 31
  and 164. The rest have no known name yet, as the archives keep only
  hashes of the names.
- **The CD is needed to play.** Its archive has 31 campaign and tutorial
  maps, 24 Smacker movies (341 MB) and the music (19 WAV files). There is
  no CD audio. The installed folder has none of these.
- **Compression** in the archives is PKWARE's, which `common/dcl` reads
  already, and Huffman and ADPCM for sounds, which Reluva doesn't yet
  have.
- **The game's rules** are partly tables (units, weapons, sprites,
  orders), partly small scripts (`iscript.bin` for animation,
  `aiscript.bin` for the computer player), and for the most part compiled
  code: paths, fighting, orders, triggers and the network's turns.
- **The installer put data made from the CD key** in the folder's
  `StarDat.mpq` (`font\font.ccd`, `.clh`, `.gid`). It belongs to the
  player: it is never printed, logged or put in a test or a page.

### What a trial run showed

A throwaway program ran the untouched `StarCraft.exe` in the x86
emulator, at 640 x 480 in 256 colours. All of this was seen on screen:

- the opening movies, the title, the main menu, a new player's name, the
  campaign and custom game screens;
- a custom game on Challenger: the hatchery picked, a drone started, the
  menu opened, and a save of 137,949 bytes written;
- the Terran campaign's briefing with its moving portrait, and its first
  mission, where the workers mined and one was picked with the mouse.

It drew 100 to 300 frames a second in the menus and games, and about 16 in
the movies. It didn't crash.

Not tried: how it sounds, loading a save, a long game, a mission won, a
network game, or any speed on a slower computer. Some pictures taken
mid-run were black or half drawn; whether that is the trial's way of
taking them or the emulator's isn't known.

It needed these from the shared emulator, none of them a change to the
game:

| What | Why the game needs it |
|---|---|
| `DllMain`'s third argument set for a DLL loaded through imports | `storm.dll` otherwise makes the wrong decryption table, and no archive opens |
| A CD drive's size as 2048-byte sectors with none free, and a `CDFS` volume without Joliet's flag | `storm.dll` checks these before it accepts the disc |
| `FindFirstFileA` to list the installed files where a folder has a saved copy too | After the first save `standard.snp` isn't found, and no game starts, not even alone |
| `CRTDLL.dll` | `storm.dll` is built on it: 20 functions, 16 of them as `MSVCRT.dll`'s |
| About 50 functions of `GDI32`, `USER32`, `KERNEL32`, `ADVAPI32`, `VERSION` and others | Imported; most were never called in the trial, and were stood in for by ones that do nothing |

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): the template (`cmake/NewEngine.cmake`,
   engine `starcraft`, "StarCraft"), in the layout of a one-game engine;
   the standard pages; the rows in the READMEs' tables; the facts above
   on their own pages. The script wants no `docs/engines/starcraft/`
   folder, so this page is moved out of the way while it runs. Detection
   by name, size and hash of `StarCraft.exe`, `storm.dll` and
   `patch_rt.mpq`. `StarDat.mpq` holds the key's data, so its hash
   probably differs from one install to the next *(inferred)*: it is told
   by its size and its header instead.
2. **The shared emulator's gaps**, as a `common/` branch of its own with
   unit tests on small programs made in code: the table above. Before
   starting, see what `common/x86-xp-era-apis`,
   `common/win9x-graphics-audio` and `engine/legoloco-start` have
   already added, and take it from them. Every other hosted game's tests
   run again, as the first three rows change what all of them see.
3. **Archives and a viewer:** an MPQ reader in `common/` and the Huffman
   and ADPCM decoders in `audio/`, each with a page in `docs/common/` and
   tests on archives made in code. `reluva-tool starcraft` lists and
   extracts, and shows pictures (`.grp`, `.pcx`), terrain, maps
   (`scenario.chk`), the unit tables and strings. Done when every named
   file of the three archives is read, and each format has its page. The
   launcher uses this for the maps' names and the checks on the files;
   the rest is what a later native version, and the docs, stand on.
4. **The game played** from the launcher: the host in the engine, on the
   patterns of `sith/host`; picture, palette, pointer, keyboard, sound
   and music; the CD's archive found in the imported image, so that no
   disc is asked for; the registry's settings and the saves kept under
   the save path. Done when the first mission of each campaign is won,
   saved, loaded, and compared with a recording of the original for its
   speed and its sound.
5. **The launcher's checklist**
   ([launcher-integration.md](../../launcher-integration.md#checklist)):
   import from the CD image, with or without an installed folder;
   missing parts named (the campaigns, music and movies are the CD's);
   titles, icon, options, actions and their keys, Continue Game, pause,
   documents (the readme, the manual's help file); tests that list the
   game wherever every game is listed.
6. **The whole game:** the three campaigns, the tutorial and Enslavers
   played through, a long eight-player custom game, all movies, the
   options that change speed and sound. Each difference is fixed or
   goes in `KNOWN_DIFFERENCES.md`. Speed is measured on the slowest
   computer supported.
7. **Two players on a network:** `standard.snp` offers IPX, a modem and a
   serial cable. IPX carried over the host's network is the one worth
   doing. How it reaches IPX is still to be traced, as it imports no
   network library by name. `battle.snp` stays out of reach, and the
   Battle.net entry says so rather than waiting for an answer.
8. **Brood War** (when its files are supplied): the same program with
   `Broodat.mpq` and the second CD, or a later patch. A new release in
   the detection table and the tests; a new engine isn't expected.

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-24 | The player's own `StarCraft.exe` runs in the x86 emulator, rather than its rules being written anew | Weighed: a native game, and the hosted program. Most of the rules are compiled code, and saves, custom maps and network games all depend on every detail of them, down to the random draws. The trial run already plays. The readers of phase 3 leave a native version open |
| 2026-12-24 | The shared emulator's gaps come before the engine's host | They stop the game at its first archive, at its disc check and at its first match, and three of them are faults that other games could meet |
| 2026-12-24 | One engine for one game, with Brood War as a release of it | The same program runs both |
| 2026-12-24 | No leaked source, and nothing written from it. The game's source disc, found and given back in 2017, was never published by Blizzard | [CONTRIBUTING.md](../../../CONTRIBUTING.md) |
| 2026-12-24 | OpenBW and BWAPI aren't read | OpenBW rebuilds this program's own functions, and its engine's licence isn't clear. The other engines left such projects alone too |
| 2026-12-24 | Published descriptions of the file formats are used for facts, each checked against the game's files: the MoPaQ format's, and the Staredit Network's of `scenario.chk` | They describe formats, and hold no code of the game's |
| 2026-12-24 | The program isn't changed to pass its disc or key checks | With the CD's image imported, the emulator answers the disc check as a real drive does, and the key's data stays the player's own |
