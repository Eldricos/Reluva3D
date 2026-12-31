# Parker Brothers Classic Card Games: the files

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

From an image of the English CD and an install made from it. The files
were read with `od`, `strings` and short Python scripts.

## The CD

Label `PBCLASSIC`, one data track, no CD audio; the image is 464,691,200
bytes, MD5 `856c56de32fb8c93b4dac9563e6db2dd`, mastered 13 March 1999. It
has long names (Joliet) beside the 8.3 ones.

| Path | What |
|---|---|
| `Ace Smacks/` | 20 Smacker movies, 340,147,404 bytes |
| `Wav/` | 6 tracks of music, 67,254,828 bytes: PCM, 16-bit, stereo, 22,050 Hz |
| `Classic.pal` | 0 bytes. The program knows its CD by it |
| `Card/` | An InstallShield 5 setup: the card games' own files |
| `Shared/` | Another: what the card and the board games share |
| `SETUP.EXE`, `setup.ins`... | A third, which runs the other two |
| `Autorun.exe`, `Data/` | The autorun window and its pictures |
| `ReadmeCard.txt` | The readme, "Modified 3-13-99" |
| `DIRECTX/` | Microsoft's DirectX setup |

The movies. ClassicIntro is the two companies' logos, and the two
`Intro` ones Ace's welcome. The rest are each one game's, by their names
its tutorial; the board games' are here too:

| Card games | Size | Board games | Size |
|---|---|---|---|
| `Cards_Intro_final.smk` | 8,149,860 | `Board_Intro_final.smk` | 8,446,212 |
| `CribbageFinished.smk` | 21,907,404 | `BackgammonFinal.smk` | 36,722,036 |
| `FreeParkingFinal.smk` | 14,733,272 | `Checkers_Final.smk` | 13,992,128 |
| `Gin_Final.smk` | 20,431,176 | `Chess_Final.smk` | 33,967,308 |
| `Hearts_Final.smk` | 20,431,384 | `Connect4Final.smk` | 3,927,928 |
| `MilleBorneFinal.smk` | 14,422,924 | `Dominoes_Final.smk` | 18,774,528 |
| `RackoFinished.smk` | 9,780,848 | `Parcheesi_Final.smk` | 14,991,376 |
| `Rook_Final.smk` | 30,450,380 | `Pente_Final.smk` | 4,828,012 |
| `Solitaire_Final.smk` | 17,948,516 | | |
| `Spades_Final.smk` | 32,363,304 | | |

`ClassicIntro.smk` (11,336,420) and `Mix_AceTALK01.smk` (2,542,388) are
neither's.

## The install

329 files, 78,138,332 bytes, in `C:\Classic` or wherever the player chose.

| Folder | Files | Bytes | What |
|---|---|---|---|
| `Anim/` | 131 | 36,995,561 | The characters' animations ([obj.md](../formats/obj.md)) |
| `Data/` | 22 | 10,225 | Texts, and the palette ([col.md](../formats/col.md)) |
| `Fonts/` | 18 | 176,629 | 9 fonts: a `.spr` of letters and a `.fnt` |
| `Menu/` | 67 | 30,070,740 | The menus ([mnu.md](../formats/mnu.md)) and their pictures |
| `Sounds/` | 2 | 2,116,624 | The effects ([ds.md](../formats/ds.md)) |
| `Wav/` | 81 | 5,471,446 | The characters' voices: Microsoft ADPCM, one channel, 22,050 Hz. One name has a space: `V3 .wav` |
| The top | 8 | | Below |

| File | Size | MD5 |
|---|---|---|
| `ClassicCard.exe` | 1,823,744 | `0efda4de9de6041dadf020dcef5764c5` |
| `SMACKW32.DLL` | 98,304 | `5b82d819705c60f368333562f86f0179` |
| `Data/Classic.col` | 776 | `9216869d0f5ddc97f4bc5e3702ed40b1` |
| `Sounds/classic.ds` | 1,698,824 | `e21b4e3cb21c85577293cbe8a36e70b3` |
| `Sounds/classic.dwd` | 417,800 | `a1a19e1bd062ed14f574653ab6e26302` |
| `Menu/ClassicCard.mnu` | 1,004 | `88d785ab08b6781ac5798629bf79847f` |
| `Data/ClassicCards.eng` | 402 | `bbd92c8882a182cb757a772d00b9ee6f` |
| `ReadmeCard.txt` | 11,088 | `0016681c3f8c5a5bea1481457025bd14` |

The rest of the top folder is the installer's: `PBUninst.exe` and
`ToggleDirectDraw.exe` (each an InstallShield setup packed into one
program; the second turns `UseDirDraw` on and off), `CardUninst.isu`,
`SharedUninst.isu`, and a web shortcut to the MSN Gaming Zone.

These are the MD5s of whole files. `reluva --hash`, which reads the first
5,000 bytes, gives `ClassicCard.exe`
`0ae9bf242f9675bba28dadab2ecae212`.

### The text files

- **`.eng`:** the game's texts, one to a line, in the order the program
  counts them, ended by a line of `~`. `Racko.eng` and `Solitaire.eng`
  hold only a note that there's no text.
- **`Data/charsound.dat`:** which sound a character makes with each
  expression, as `character,expression,sound`. `#` starts a comment, and
  `~` ends it. The sounds' numbers would be the entries of
  [classic.ds](../formats/ds.md), not checked.
- **`Data/Credits.dat`:** the credits, with colours marked as `^C251*`.
- **`.fnt`:** the font's `.spr` file, then one line, `r 32 168 0 135
  A-Z`, the same in all nine, then `done`: characters 32 to 168 are
  pictures 0 to 135, perhaps.

### What the game writes

In the trial: `Player_Card9.dat` (72 bytes with one player) beside the
program, and `saved games/tom.sol` for Solitaire saved by a player named
tom. Neither's layout has been looked at.

## The cabinets

InstallShield 5's, its header inside each `data1.cab` and no `data1.hdr`.
`Card/data1.cab` is 8,288,968 bytes and `Shared/data1.cab` 31,009,000;
the one at the CD's root holds none of the game.

What a trial reader needed, for a `data1.cab` whose version is
`0x01000004`. Reluva's own reader
([installshield.md](../../../../../common/installshield.md)) knows
version 7's.

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | `ISc(` |
| 0x04 | 4 | The version, `0x01000004` |
| 0x0c | 4 | Where the descriptor starts: 0x200 |
| 0x10 | 4 | Its size |

From the descriptor's start:

| Offset | Size | Field |
|---|---|---|
| 0x0c | 4 | Where the file table starts |
| 0x1c | 4 | How many folders |
| 0x28 | 4 | How many files |

The file table starts with an offset of 4 bytes for each folder and then
each file, from the table's own start: a folder's leads to its name, and
a file's to its entry, 0x3a bytes:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | Where its name is, from the table's start |
| 0x04 | 4 | Its folder's number |
| 0x08 | 2 | Flags: 4 for packed, 8 for one that isn't there |
| 0x0a | 4 | Its size |
| 0x0e | 4 | Its size packed |
| 0x26 | 4 | Where its data starts in the cabinet |
| 0x2a | 16 | Its MD5, unpacked |

A packed file is blocks, each a 2-byte length and that much raw deflate.

All 331 files came out at their right size: 326 are the install's, byte
for byte. The other five are Windows' own, which the setup puts in its
folders: `Msvcrt.dll`, `wing32.dll`, `WING.DLL`, `WINGDE.DLL` and
`WINGDIB.DRV`. The install's other three files are the two `.isu` logs
and `PBUninst.exe`, which is on the CD as it is.

## What the setup writes to the registry

Read as strings from the three `setup.ins`, not seen done:

- `HKEY_LOCAL_MACHINE\SOFTWARE\Hasbro Interactive\Classic` and
  `...\ClassicCard`, each with `INSTALLPATH`.
- `HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\DirectPlay\Applications`, an
  entry a game, with the ids
  `{7E2CA103-AEEA-11d2-8A1C-004033A32958}` to
  `{7E2CA110-AEEA-11d2-8A1C-004033A32958}` and
  `{E6BF0D21-B52A-11d2-8A1C-004033A32958}`.

The program's own settings are in [program.md](program.md#its-settings).
