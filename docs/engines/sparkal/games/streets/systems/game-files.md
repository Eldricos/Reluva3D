# Streets of SimCity: the game's files

> **Status:** partial · **Code:** `src/engines/sparkal/detection.cpp`, `src/engines/sparkal/sparkal.cpp` · **Checked against:** the English CD and an install made from it, compared file by file; the program's strings · **Confidence:** confirmed unless marked

## Overview

Where the game's files are, which of them it reads, and how the
release is told apart: a small install on the hard disk, and the CD,
which holds everything the install does and the rest of the game's data.

## How it works

### The install and the CD

The installer copies the CD's `exe\` folder to the install's top, and
six of its data folders, whole or in part, under lower case names; it
adds its own log, `DeIsL1.isu`, for the uninstaller (scrambled, not
read). Every other installed file is byte for byte the CD's.

| CD folder | Install | What |
|---|---|---|
| `exe\` | the top, all 12 files | `Streets.exe`, the game; `SMACKW32.DLL`, Smacker's player; SCURK (`WINSCURK.EXE`, `SCURKUSA.DLL`, `TILES.DB`, `SCURK.HLP`, `SVERSION.INF`, its credits); `RaceEdit.exe`, the course editor; `DEFAULT.SC2`; the readme |
| `Cities\` | `cities\`, all 53 | The cities, SimCity 2000's `.sc2` files |
| `Games\` | `games\`, all 45 | Cars (`New Cars\`, `Stock Cars\`, `Used Cars\`), their skins (`Skins\`), the careers (`Careers\`) |
| `scenarios\` | `scenarios\`, all 36 | The five careers' missions (`Doofus\`, `Galahad\`, `Granny\`, `Movie\`, `Race\`) |
| `Weapons\` | `weapons\`, all 10 | The weapons |
| `SOUND\` | `sound\`, 317 of 489 | Sound effects and engines; the radio (`RADIO\`) stays on the CD |
| `BMP\` | `bmp\`, 2 of 284 | Pictures for the menus, the dashboard and the wheel; the two skies are installed |
| `GEO\` | CD only | `SIM3D1.MAX` to `SIM3D3.MAX`: the 3D models |
| `SMK\` | CD only | The movies, Smacker files |
| `FONTS\` | CD only | Bitmap fonts (`.DEF` with `.BMP`), and `Hatten.ttf` |
| `HELP\` | CD only | `ENGLISH\STREETS.HLP` |
| `X\` | CD only | `ups\gotpack.smk`, `ups\wave.smk` |

The CD's other folders and files aren't the game's: its installer
(`SETUP.EXE`, `setup\`), DirectX 5 (`DX5\`, `DSETUP*.DLL`), its autorun
menu (`automenu.exe`, `ardata\`, `dxdt\`), 3dfx's and Microsoft's
drivers (`shared\`), and other firms' programs (`acrowin\`, `ereg\`,
`gateway\`, `edocs\`, `Ip.exe`, `video.avi`). The menus in `dxdt\`,
`ereg\` and `gateway\` are copies of the autorun menu's program, their
pictures and sounds the `.DAP` and `.DAW` files
([formats/menu-files.md](../formats/menu-files.md)).

### What the program reads

`Streets.exe` names the folders it reads in a table at `0x69044c` to
`0x690500`: `games\skins\`, `games\stock cars\`, `games\used cars\`,
`games\new cars\`, `help\`, `tweak\`, `X\`, `fonts\`, `geo\`, `bmp\`,
`cities\career\`, `cities\`, `sound\radio\`, `sound\people\`,
`sound\` and `smk\`; and elsewhere `Scenarios\%s\%s` (`0x5e763c`),
`weapons\` (`0x5e9128`), `x\ups\wave.smk` (`0x5e7134`), `SIM3D1.MAX`
(`0x5e9388`) and `intro.smk` (`0x5e7760`). Every one of the CD's data
folders is among them; `tweak\`, `cities\career\` and `sound\people\`
are on neither the CD nor the install *(from the code)*.

### Where the game looks

It reads part of its data from the install and part from the CD, and
when it can't find the CD it asks for it: "Please insert the Streets of
SimCity CD-ROM or select 'Cancel' to quit Streets of SimCity", in its
string table, in each of its languages. It imports
`GetLogicalDriveStringsA` and `GetDriveTypeA`, and run in the emulator
it lists the drives, asks each one's type and opens `smk\intro.smk` on
the CD-ROM drive *(seen, not traced)*; it then reads what only the CD
has (the dashboards' pictures, `bmp\dash\`) from there, and the rest
from its own folder ([hosting.md](hosting.md#its-start-up-as-run)).
Where it keeps the install's folder isn't known yet.

Run, it also looks for files that neither the CD nor the install has,
and goes on without them: `tweak\sim3d.twk`, again and again;
`sound\English\dis094.wav` to `dis105.wav`, in its folder and on the
CD, which has no `sound\English\` (all 489 of its sound files are
imported); and in a drive `bmp\dash0.bmp` to `dash6.bmp`,
`seatwin2.bmp`, `flap0.bmp` and `flap1.bmp`, the dashboard drawn from
the car's own pictures in `bmp\dash\` *(seen, not traced)*. What the
missing ones would have held isn't known.

### Telling releases apart

The copy these pages were written from has one program, the same file
on the CD and in the install. Its version resource says 1.0
(`FileVersion`), Maxis, "Streets of SimCity"; it was linked on 22
October 1997. The CD's readme is the "Classic Readme Information",
"Last Minute Info: October 21, 1997", which suggests a later reissue
with the first release's program *(inferred)*. The program holds its
text in several languages, chosen with `-l` (the readme); the CD's
speech and help are in English.

| File | Size | MD5 of the whole file |
|---|---|---|
| `Streets.exe` | 3,400,192 | `df473d94fb4d6741628d58c251224c02` |
| `GEO\SIM3D1.MAX` | 677,739 | `6146b0f9b51be4230daf8c947d9a7fdb` |
| `GEO\SIM3D2.MAX` | 900,659 | `031496558ca1803766d85aeb84eb61e3` |
| `GEO\SIM3D3.MAX` | 1,057,436 | `5e75307aed0ea4173cfef108db7307fd` |

## In Reluva

### Recognising it

The English 1.0 release is recognised by `Streets.exe` (its size, and
the MD5 of its first 5,000 bytes), in `kVariants` in
`src/engines/sparkal/detection.cpp`; any other release by the program's
name, as an unknown release. A folder is played from only with the CD's
models and opening movie beside the program, as an import leaves them
(`missingCd`): an install alone is the game, but the launcher's *Discs
Needed* says the CD is wanted, and offers to import the game with it.
The CD as it is (its program in `exe\`) is offered for importing.

### Verify Game Files

For English 1.0, Verify Game Files checks each of the 870 files the
game reads by its size, and the program by its hash too
(`releaseFiles`, `src/engines/sparkal/release_files.cpp`, from the CD's
files as an import lays them out): the program, Smacker's player, and
every data folder but `cities/` and `games/`, which hold the player's
own cities and careers. For another release it checks the files the
game can't start without by their names. Either way the three model
files are opened, so a damaged one is named. No official patch or
expansion is known (Wikipedia names none); SimStreetsX, a player's
patch of 2019, isn't one Reluva takes.

### Importing it

*Import Game...* (and `reluva-tool import`) makes one folder that is an
install with every data folder of the CD's beside it, so the game needs
no CD to run:

| Taken from | Copied to |
|---|---|
| An install | Where it is, all but the installer's log |
| The CD's `exe\` | The top, as the installer copies it |
| The CD's data folders | By the names the program gives them, in lower case (`bmp/`, `cities/`, `fonts/`, `games/`, `geo/`, `help/`, `scenarios/`, `smk/`, `sound/`, `weapons/`, `x/`); what's inside as the CD spells it |

A source may be the CD (or a copy of it), an install, or a folder with
both side by side; *Add CD or Installed Game...* adds the other. Where
both have a file (in any case), the install's is copied, as it may be
the player's own: their careers, their cities. The import's notes say
what's still missing: the program, the CD's data, or any of its models
or its opening movie; and when the files aren't a release in
`kVariants`, that it may not run as it should.

The CD imported alone, and the CD with the install, each give the same
978 files, 450 MB, byte for byte the CD's.

What the game is told of the folder, as its install and as its CD, is
for when it runs: nothing runs yet.

## Sources and checks

- **Where the facts come from:** listings of the CD and of an install
  made from it, compared by each file's MD5; `Streets.exe`'s strings,
  version resource, header and import table; the CD's readme.
- **How it was checked:** `sparkal.unit.detection` checks the table's
  fallback, Discs Needed and Verify Game Files on a made-up install;
  `sparkal.unit.import` the import from a CD, from an
  install with the CD added, from both side by side, and what's
  missing; the release's own entry, and imports of the CD and of the CD
  with the install, every file of each the CD's, on the copy above,
  and the game-data test's `release` step Verify Game Files on it.

## Open questions

- Which file the game looks for on the CD, and where it keeps the
  install's folder: to be found by logging its calls, when it runs.
- Other releases' files (other languages, other printings of the CD),
  to add them to `kVariants`.
