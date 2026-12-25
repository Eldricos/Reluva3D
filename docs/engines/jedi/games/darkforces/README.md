# Star Wars: Dark Forces

Game id `darkforces`, on the [Jedi engine](../../README.md); made and
published by LucasArts in 1995, for DOS. Its code is in
`src/engines/jedi/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, 1.0: the CD, and the digital edition | `DARK.EXE`'s size and MD5, and `DARK.GOB`'s size (`kVariants`, `src/engines/jedi/detection.cpp`) | Recognised by its published sizes; no copy at hand yet ([UNCONFIRMED.md](UNCONFIRMED.md#inferred)) |
| Anything else with the program and the four archives: another language, a copy with changed levels | Their names (`kFallback`): "unknown release" | One copy with changed levels recognised |

Signatures, for detection:

| File | MD5 (first 5000 bytes) | Size |
|---|---|---|
| `DARK.EXE` | `46b40a891c8b0860ccf1dd70679d2ee9` | 1172219 |
| `DARK.GOB` | Not known: any | 14244049 |

Verify Game Files compares all 50 files with the MD5s of the whole files
in the digital edition's listing. `DARK.GOB`'s there is
`4ea874b38b1272db67b6e04401bd4274`. How the releases differ, and where the
listing is, is in
[game-files.md](systems/game-files.md#telling-the-releases-apart).

## Where it stands

- The launcher finds the game, shows its details and checks its files.
- Starting it only says it can't be played yet. The way there, in phases,
  is in [PLAN.md](PLAN.md).

## Using it

**Add Game...** with the folder holding `DARK.EXE`, `DARK.GOB` and the
`LFD` folder: a *Full* install, the CD's `DARK` folder, or the digital
edition's folder.

- **A *Standard* install** isn't found: it leaves the levels, among other
  files, on the CD. Add the CD's `DARK` folder, or a copy of it.
- **Files you've added** change nothing. An opening with the demo's scene
  put back (a `CUTSCENE.LST` beside the program, and `LFD/GEARUP.LFD`) is
  found like one without, and neither file is ever asked for
  ([game-files.md](systems/game-files.md#the-opening-and-a-loose-cutscenelst)).
- **Changed levels** make it an "(unknown release)": found, but not a
  release Reluva is checked against.
- **Verify Game Files** compares every file of the release it knows, whole.
  Of any other it checks that each is there and begins as its kind does,
  so an archive cut short isn't noticed there.
- **Manual and Documents** offers the digital edition's `Manual.pdf`, and
  `README.TXT`, where they are.
- **The icon** is one the launcher draws, as a DOS program has none.

## This folder

| Page | What's in it |
|---|---|
| This page | The releases, where it stands, how to use it |
| [PLAN.md](PLAN.md) | The phases, what each must show, and the decisions |
| [systems/game-files.md](systems/game-files.md) | The game's files, telling its releases apart, and how the program finds a file |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Terms

- **LFD:** the archives of the cut scenes, the menus and the briefings
  (`.LFD`).
- **INF:** a level's machinery (its lifts, doors and switches), in a text
  file of its own (`.INF`).
- **iMUSE:** LucasArts' music system, which changes the tune with the
  action; `IMUSE.EXE` sets up the sound card for it.
