# StarCraft: plan

## Goal

The English Windows release (Blizzard Entertainment, 1998), patched to
1.05, installed and with its CD image, imported once and played from its
own files with no CD in a drive: the movies, the menus, the three
campaigns and the tutorial, Enslavers and the other maps, custom games
against the computer, saving and loading, with sound and music, and games
between two players on a local network.

Not in this goal: Brood War (the files here don't have it; phase 8 says
what it would need), Battle.net, whose servers for this version aren't
ours to stand in for, and the map editor, `StarEdit.exe`.

What the files hold is in [formats/files.md](formats/files.md), and how
the program ran in a trial, with what it needed, in
[systems/program.md](systems/program.md).

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, in the layout of a one-game
   engine; the standard pages; the facts above on their own pages; and the
   1.05 release recognised.
2. **The shared emulator's gaps** (next), as a `common/` branch of its own
   with unit tests on small programs made in code: [what the program
   needs](systems/program.md#what-it-needs-of-windows). Before starting, see
   what `common/x86-xp-era-apis`, `common/win9x-graphics-audio` and
   `engine/legoloco-start` have already added, and take it from them. Every
   other hosted game's tests run again, as three of the changes alter what
   all of them see.
3. **Archives and a viewer:** an MPQ reader in `common/` and the Huffman and
   ADPCM decoders in `audio/`, each with a page in `docs/common/` and tests
   on archives made in code. `reluva-tool starcraft` lists and extracts, and
   shows pictures (`.grp`, `.pcx`), terrain, maps (`scenario.chk`), the unit
   tables and strings. Done when every named file of the three archives is
   read, and each format has its page. The launcher uses this for the maps'
   names and the checks on the files; the rest is what a later native
   version, and the docs, stand on.
4. **The game played** from the launcher: the host in the engine, on the
   patterns of `sith/host`; picture, palette, pointer, keyboard, sound and
   music; the CD's archive found in the imported image, so that no disc is
   asked for; the registry's settings and the saves kept under the save
   path. Done when the first mission of each campaign is won, saved, loaded,
   and compared with a recording of the original for its speed and its
   sound.
5. **The launcher's checklist**
   ([launcher-integration.md](../../launcher-integration.md#checklist)):
   import from the CD image and an installed folder. The CD alone holds
   version 1.00, so an import without an install needs that one recognised
   and tried too; missing parts named (the campaigns, music and movies are
   the CD's); titles, icon, options, actions and their keys, Continue Game,
   pause, documents (the readme, the manual's help file); tests that list
   the game wherever every game is listed.
6. **The whole game:** the three campaigns, the tutorial and Enslavers
   played through, a long eight-player custom game, all movies, the options
   that change speed and sound. Each difference is fixed or goes in
   `KNOWN_DIFFERENCES.md`. Speed is measured on the slowest computer
   supported.
7. **Two players on a network:** `standard.snp` offers IPX, a modem and a
   serial cable. IPX carried over the host's network is the one worth doing.
   How it reaches IPX is still to be traced, as it imports no network
   library by name. `battle.snp` stays out of reach, and the Battle.net
   entry says so rather than waiting for an answer.
8. **Brood War** (when its files are supplied): the same program with
   `Broodat.mpq` and the second CD, or a later patch. A new release in the
   detection table and the tests; a new engine isn't expected.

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
