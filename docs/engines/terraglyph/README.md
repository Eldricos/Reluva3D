# The TerraGlyph engine

The engine is for TerraGlyph Interactive Studios' Scooby-Doo mystery,
Scooby-Doo! Phantom of the Knight, for Windows. Its id is `terraglyph`,
in `src/engines/terraglyph/`. It's for one game until another of
TerraGlyph's is found to share the program's engine
([DOCUMENTATION_STANDARD.md](../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one)).

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Scooby-Doo! Phantom of the Knight | `phantom` | The Learning Company, 2000 | Windows | English (by `Scooby.exe` and `object.ini`); others by file names, as "unknown release" | Recognised and imported; runs from the logos to the credits, at each level and with each culprit; saves load; in the launcher with its details, Discs Needed, Verify Game Files and Game Controls |

The game is the first of the series that Jinx at the Sphinx belongs to,
but not on the same engine. Jinx's program is built on ImageBuilder
Software's framework, MMFW
([scoobydoo](../scoobydoo/README.md)). This one's names TerraGlyph as its
maker, in its version block ("Scooby PC Mysteries: Phantom of the
Knight", version Gold v1.16, © 2000), and its files are of another kind:
its sounds are in three `.dat` archives, its pictures in one art file, its
rooms' objects in `object.ini`, and its films are Bink's
([systems/game-files.md](systems/game-files.md)).

## Where it stands

The game is recognised and imported from its CD, an image of the CD, or
an install with the CD added. The engine runs its own program in
Reluva's x86 interpreter: its logo films and title, the Guest Book
where a player signs in, the choice of how hard, the opening film, and
the first rooms: the drawbridge, the town, and the castle's hall of
doors, armoury, throne room, dining room, kitchen and its storage room
and the second arena, with Maria's trays, the snack game, Ewan's
questions and Brad's armour done, the Royal Gallery, and through its
mirror to the magic mirror room's cameras, the red ball, the
gardener's crest, the hedge maze and its fountain, the blue ball,
the grease, the rope, the castle balcony, the wizard's skulls and his
game, the maze map and the yellow ball, the ruby, the treasury, the
final clue and the culprit's unmasking: played to its end at the
easiest, middle and hardest levels. A save loads, back to the
room it was made in ([systems/running.md](systems/running.md)). A wrong accusation
has been tried too. Each of the five suspects has been the culprit, and been unmasked. The plan is in [PLAN.md](PLAN.md).

## Using it

*Import Game...* on the game's CD, a copy of the CD, or its image,
optionally with the folder the installer made. The import holds the
whole game, and the CD isn't needed afterwards
([systems/game-files.md](systems/game-files.md#in-reluva)).

`reluva-viewer` shows what the game's files hold, in four pages that Tab
goes through. Rooms shows each room with its objects playing their first
animations, and Objects each object's animations. Sounds lists and plays
the music, effects and voices, and Text shows `object.ini` and the
language file. Each page's keys are at the top of its file in
`pages/`. `reluva-tool terraglyph page` draws a page after given keys.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands, how to use it |
| [PLAN.md](PLAN.md) | The plan, its phases and decisions |
| `formats/` | [art.md](formats/art.md): the art file; [objects.md](formats/objects.md): `object.ini`; [sounds.md](formats/sounds.md): the sound files; [strings.md](formats/strings.md): the language file |
| `systems/` | [game-files.md](systems/game-files.md): where the game's files are, and how a release is told; [running.md](systems/running.md): the program run in the x86 interpreter, and how far it gets |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

| Path | What |
|---|---|
| `terraglyph.cpp` | The `MetaEngine` (name, detection, import, making an `Engine`) and the `Engine` |
| `detection.cpp` | Recognising the game, and planning its import |
| `formats/` | Readers of the game's files: `art.cpp`, the art file; `objects.cpp`, `object.ini`; `sounds.cpp`, the sound files; `strings.cpp`, the language file |
| `pages/` | The data viewer, in `reluva-viewer` only: the rooms, objects, sounds and text |
| `tools/` | `reluva-tool terraglyph` commands (`reluva-tool help terraglyph` lists them) |

## Tests

- `reluva-tests terraglyph` runs its unit tests and its engine test
  (`tests/engines/terraglyph/`).
- Its game-files test, with `RELUVA_PHANTOM` set to an import of the
  game: see [TESTING.md](TESTING.md#the-game-files-test) and
  [docs/DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Art file:** `TGIFILE.ART`, the game's pictures, in one file
  ([systems/game-files.md](systems/game-files.md#the-cd)).
- **CD path:** the folder the program reads its data from: the CD's
  `Scooby` folder, on the first CD drive with `Phantom.CD` at its root
  ([systems/game-files.md](systems/game-files.md#finding-the-cd)).
