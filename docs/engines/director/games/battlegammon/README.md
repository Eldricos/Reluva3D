# Battlegammon

Backgammon on three islands, each piece dying in its own way when it is
hit. Published by Cosmi in 1999 on one CD, for Windows. Game id
`battlegammon`, of [the Director engine](../../README.md).

## Releases

| Release | Recognised by | State |
|---|---|---|
| English, Windows, one CD, build `696CDR061899001` | `Battlegammon.dxr` and `Xtras/Notify.x32` ([files.md](formats/files.md#telling-the-release)) | It can be played to the end; it hasn't been compared with the original |

A copy with other versions of these two files is taken for an unknown
release. The United Kingdom's release installs another game of Cosmi's
([MobyGames](https://www.mobygames.com/game/battlegammon)) *(published)*.
This CD's installer has one too, Meteor, so it may be the same.

## Where it stands

The launcher recognises the game, imports it from its CD and checks its
files. *Start* plays the logos and the opening film to the menu with the
three islands. The menu, the options, the help and the setup page work,
and each island's board opens with its pieces, in 2-D and 3-D and from
both sides. Backgammon is played by the game's own rules, by two people
or against the computer at its three levels, with doubling, undo and
saved games. `reluva-tool` has played whole games on every board in every
view, but no person has yet, and there was no original to compare them
with. Everything in its movies and
casts can be looked at in `reluva-viewer`. Its files are described on the
pages below, and the [plan](PLAN.md) says what comes next.

## Using it

The game is played with the mouse, or a controller
([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#additions-outside-the-game)).
*Continue Game* opens the newest saved game, and *Saved Games...* any of
them. Pause/Break pauses the game, once *Manual Pause* is on in its
settings, and *Maximum FPS* can be from 30 to 240.

Use *Import Game...* and choose the CD, a copy of it, or a folder with its
image (`.iso`, or `.cue` with its `.bin`). The import takes 136 MB, and the
CD isn't needed afterwards. *Add Game...* takes a whole copy of the CD as
it is.

An installed folder has only the manual and an icon
([files.md](formats/files.md#what-an-install-has)), so the launcher asks
for the CD.

A CD copied to a folder has to keep its long file names
(`backGammonAPI.cxt`, not the 8.3 one).

## This folder

| Page | What's in it |
|---|---|
| This page | The game's releases, where it stands |
| [formats/](formats/) | The game's own files: [what is where on the CD](formats/files.md), [the pieces' places](formats/cfg.md), [saved games](formats/bbg.md) |
| [systems/](systems/) | How it plays: [the movies](systems/movies.md), from the logos to the credits, and [the rules](systems/rules.md), in a library |
| [PLAN.md](PLAN.md) | The plan, its risks and decisions |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

Director's own files are described in the engine's folder:
[movies and casts](../../formats/movies.md),
[cast members](../../formats/cast-members.md),
[palettes](../../formats/palettes.md),
[the score](../../formats/score.md) and
[scripts](../../formats/scripts.md).

## Terms

- **Board:** one of the three islands' tables. The files call them
  Gothic (the castle), Canyon and Desert (the wrecked spaceship).
- **View:** 2-D from above, or 3-D from the player's seat.
- **Home zone:** the side of the board, left or right, that the pieces
  are borne off from. The files mark the left one `r`.
- **Stoun:** the game's own word for a piece, in its scripts and library.
- **Gamble:** the manual's word for doubling the stake.

The engine's words (movie, cast, score, ink, Xtra...) are in
[its README](../../README.md#terms).
