# G.H.O.S.T. Hunters: The Haunting of Majesty Manor

A game of finding hidden objects by Aisle 5 Games, published by eGames in
2007 on one CD for Windows. The player searches a haunted house's rooms
against the clock over 15 days, clearing its suspects one by one. Game id
`majestymanor`, for [the Torque Game Builder engine](../../README.md).

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, Windows, one CD (eGames) | `GHOST Hunters.exe` and `ghost_hunter/main.cs.dso` | Its rooms can be searched; no sound |

Their sizes are in [setup.md](formats/setup.md#the-releases-files). A
folder with other versions of these two files is taken for an unknown
release.

## Where it stands

The launcher recognises it, imports it from its CD and checks its files.
It plays from the logos into the rooms, where things can be found and
hints asked for, but without sound. What comes after the first rooms
hasn't been tried. What's known of its
files and how it works is in the pages here, and what comes next in
[PLAN.md](PLAN.md).

## Using it

Use *Import Game...* and choose one of these, or a folder holding it:

- the CD, or a copy of it;
- its image (`.iso`, or `.cue` with its `.bin`);
- an installed copy.

The game is unpacked from the CD's `setup.exe`, which isn't run, and the
CD isn't needed afterwards. The import takes 89 MB. An installed copy can
also be added as it is, with *Add Game...*.

## This folder

| Page | What's in it |
|---|---|
| This page | The game's releases, where it stands, how to add it |
| [formats/](formats/) | The game's own files, a page each: [the CD](formats/setup.md), [scripts](formats/dso.md), [pictures](formats/xpng.md), [fonts](formats/uft.md), [the particle effect](formats/eff.md), [saves](formats/xav.md) |
| [systems/](systems/) | How it plays: [starting, pausing and its files](systems/startup.md), [scripts](systems/scripts.md), [the interface](systems/interface.md), [rooms](systems/rooms.md), [sound](systems/sound.md) |
| [PLAN.md](PLAN.md) | The plan, its risks and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

The engine's words are in [its README](../../README.md#terms).

- **Clutter:** the things in a room that can be on the player's list.
- **Orbs:** the drifting lights, the game's only particle effect.
- **Set:** the rooms of one of the game's days.
