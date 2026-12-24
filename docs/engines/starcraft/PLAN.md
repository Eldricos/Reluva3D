# StarCraft: plan

## Goal

The English Windows release (Blizzard Entertainment, 1998), patched to
1.05, installed and with its CD image, imported once and played from its
own files with no CD in a drive: the movies, the menus, the three
campaigns and the tutorial, Enslavers and the other maps, custom games
against the computer, saving and loading, with sound and music, and games
between two players on a local network. The same for Brood War (1998),
installed over it.

Not in this goal: Battle.net, whose servers for this version aren't ours to
stand in for, and the map editor, `StarEdit.exe`.

What the files hold is in [formats/files.md](formats/files.md), and how
the program ran in a trial, with what it needed, in
[systems/program.md](systems/program.md).

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, in the layout of a one-game
   engine; the standard pages; the facts above on their own pages; and the
   1.05 release recognised.
2. **The shared emulator's gaps** (done): [what the program
   needs](systems/program.md#what-it-needs-of-windows), with unit tests. The
   hosted games' tests that need their files are still to be run on it, by
   someone who has them: a search in a folder with written files, and the
   size of a CD, now answer differently for every game on drives.
3. **Archives and their files** (done): an MPQ reader with the sounds'
   packings, both in `src/common/` ([mpq.md](../../common/mpq.md)), and
   readers for pictures, terrain, maps, tables and texts, each with its
   page in [formats/](formats/). `reluva-tool starcraft` lists, extracts and
   shows them. Every file whose name is known is read, and Verify Game Files
   uses the readers. The launcher has nowhere to show maps' names, so they
   wait for phase 5.
4. **The game played** (done, but for a check by hand): the
   [host](systems/program.md#in-reluva), and the import from an install and
   the CD or its image. Each campaign's first mission was won with the
   game's own cheat, and saves were loaded. The speed is
   [a recording's](systems/program.md#beside-a-recording). Still to do, by a
   person: a mission won by playing it.
5. **The launcher's checklist** (done)
   ([launcher-integration.md](../../launcher-integration.md#checklist)):
   version 1.00 recognised; the CD alone explained, and the install added to
   it; the [controls](systems/controls.md) and a controller; the documents.
   Continue Game isn't offered: a save belongs to a player, picked in the
   game's own menus. Still to do by hand: a real controller.
6. **The whole game** (part done): every mission of the campaigns and
   Enslavers starts, a long eight-player game keeps its speed, and the
   options work ([program.md](systems/program.md#what-was-seen-to-work)).
   Still to do, by a person: the campaigns played through, each difference
   fixed or put in `KNOWN_DIFFERENCES.md`, and the speed on the slowest
   computer supported.
7. **Players on a network** (done, but for a check by hand): IPX carried
   over the machine's network ([network.md](systems/network.md)), on the
   emulator's own Winsock. The modem and the cable are left out. Battle.net
   can't be reached, and choosing it doesn't wait for an answer. Still to
   do by hand: two real computers.
8. **Brood War** (done, but for playing it through by hand): the same program
   with `BrooDat.mpq` and a second CD. Versions 1.05 and 1.04 recognised, the
   import taking either CD or both, and every mission of its three campaigns
   started.

## Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-24 | The player's own `StarCraft.exe` runs in the x86 emulator, rather than its rules being written anew | Weighed: a native game, and the hosted program. Most of the rules are compiled code, and saves, custom maps and network games all depend on every detail of them, down to the random draws. The trial run already plays. The readers of phase 3 leave a native version open |
| 2026-12-24 | The shared emulator's gaps come before the engine's host | They stop the game at its first archive, at its disc check and at its first match, and three of them are faults that other games could meet |
| 2026-12-24 | The game is let onto the network for IPX alone | `battle.snp` would call on the addresses Battle.net had in 1998, which may be anyone's now, and could tell them of the player's CD key |
| 2026-12-24 | One engine for one game, with Brood War as a release of it | The same program runs both |
| 2026-12-24 | No leaked source, and nothing written from it. The game's source disc, found and given back in 2017, was never published by Blizzard | [CONTRIBUTING.md](../../../CONTRIBUTING.md) |
| 2026-12-24 | OpenBW and BWAPI aren't read | OpenBW rebuilds this program's own functions, and its engine's licence isn't clear. The other engines left such projects alone too |
| 2026-12-24 | Published descriptions of the file formats are used for facts, each checked against the game's files: the MoPaQ format's, and the Staredit Network's of `scenario.chk` | They describe formats, and hold no code of the game's |
| 2026-12-24 | The program isn't changed to pass its disc or key checks | With the CD's image imported, the emulator answers the disc check as a real drive does, and the key's data stays the player's own |
| 2026-12-24 | The CD alone isn't imported | The game stops without the data its installer makes from the CD key. Making it here would get round the key check, so the game's own installer has to have been run |
