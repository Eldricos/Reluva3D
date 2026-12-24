# The Star Wars: Starfighter engine

Meant to run Star Wars: Starfighter, LucasArts' space and air combat game,
by hosting its retail program. Only planned so far: there's no engine yet.
Engine id `starfighter`, a single-game engine.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Star Wars: Starfighter | `starfighter` | LucasArts, 2002 | Windows | None yet; English (US) 1.0 studied | Planned |

The program calls its engine Europa, and its files name the studio
Secret Level for the Windows version. Its sequel, Jedi Starfighter,
came out on consoles only, so no second game is planned
([PLAN.md](PLAN.md#decisions)).

## Where it stands

Nothing can be played, and Reluva doesn't recognise the game. The retail
program has been run in the x86 emulator by a trial outside the
repository, as far as flying the first mission:
[PLAN.md](PLAN.md#the-gate) has what was seen, what wasn't, and the phases
from here.

### The install and the CD

One CD, `SFTR_CD1`, mastered in January 2002; its image is one track of
MODE2/2352. An InstallShield 6 cabinet (`data1.hdr`) holds the game, but
`EUROPA.EXE` lies loose on the disc, and is the installed one byte for
byte.

| File | What it is |
|---|---|
| `Game/Europa.exe` | The game, 1,376,256 bytes, MD5 `29ee434af169cfce1026a765c8f30a4b` |
| `Game/LEC*.dll` | The engine's libraries: objects, resources, 3D, missions, AI, renderers, sound, input |
| `Game/resource.pak`, `common.pak`, `english.pak` | Models, pictures, scripts, missions, text ([formats/pak.md](formats/pak.md)) |
| `Game/Streams/` | Music and cut scene sound (WAV), dialogue (MP3), movies (Bink) |
| `Starfighter.exe`, `Mapper.exe` | The launcher and the controller setup, neither needed to run the game |

No CD check or protection was found in the program's strings and sections,
and the trial ran with no CD, so there seems to be none *(inferred)*.
More is in [research/first-survey.md](research/first-survey.md).

## Using it

Not yet possible.

## This folder

| Page | What's in it |
|---|---|
| This page | The game, where the engine stands |
| [PLAN.md](PLAN.md) | How the game will be brought to Reluva, and the trial behind the choice |
| [formats/pak.md](formats/pak.md) | The packfiles, and what's in them |
| [research/](research/README.md) | Working notes: the first survey |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

## Code

None yet. [PLAN.md](PLAN.md#phases) says what comes first.

## Tests

None yet: [TESTING.md](TESTING.md).

## Terms

- **Class library:** a DLL the engine loads by name from the registry, as
  a renderer or a sound driver, instead of importing it.
- **Packfile:** an archive of the game's, `.pak` or `.pmdl`
  ([formats/pak.md](formats/pak.md)).
