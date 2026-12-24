# Ultimate Yahtzee: how it was worked out

## Ground rules

Use data and binaries from a legally owned copy, observations of the
running original, and public documentation as references. Reluva's code
is written independently. See [CONTRIBUTING.md](../../../CONTRIBUTING.md).

## Sources

The supplied Windows install and loose CD tree have identical English
game executables. The CD tree also supplies separate French and German
executables. Launcher detection uses the fingerprint of each executable
and checks for the shared DLLs and the edition's title data.

| Source | Executable | Bytes | MD5 of first 5,000 bytes |
|---|---|---:|---|
| English install and disc | `YAHTZEE.EXE` | 317,952 | `c4cab322e8dacd2d8acb72b669fb1fd2` |
| French disc | `FYAHTZEE.EXE` | 319,488 | `dd0b0aece35b591e9187af5050e4ea44` |
| German disc | `DYAHTZEE.EXE` | 320,512 | `730d9ea3cf6a27666bddba27cf3538cc` |

The disc README describes the Windows 95 and Windows 3.1 installations,
256-colour and 16-bit display modes, and the computer opponents. The
publisher and year are recorded on the reproduced [1996 OEM
packaging](https://elisoftware.org/wiki/Ultimate_Yahtzee_%28PC%2C_CD-ROM%29_Hasbro_Interactive_-_1996_USA%2C_Canada_Release_%28OEM%29).
The exact pressing of the supplied media is unverified.

The English copy was installed from a data CD reconstructed from the
supplied `Disc` tree. A Windows 95 VM provided the recordings and
runtime checks in [TESTING.md](TESTING.md#last-checked).

## Methods

- **File identity.** Compared the English install and disc executables
  byte for byte. Compared names and sizes for `SCRIPTS`, `WAVES`,
  `ENGLISH` and `TEXTURES` in both trees.
- **From the code.** The PE headers and import tables identify i386
  Windows GUI executables. All three import `RWX20.DLL`,
  `MFC40.DLL`, `MSVCRT40.DLL`, `MSS32.DLL` and `SMACKW32.DLL`.
  The English executable imports RenderWare and Smacker by ordinal,
  plus Miles Red Book audio calls and Win32 private-profile reads and
  writes. See [UNCONFIRMED.md](UNCONFIRMED.md) for runtime follow-up.
- **File samples.** The opening `YAHTZEE.SMK` has an `SMK2` header at
  offset zero and dimensions of 320 by 240. `CLASSIC.RWX` begins with
  a RenderWare script header. `ECLASS8.RLE` and `ECLASS16.RLE` start
  with the same little-endian dimensions, 640 by 480, and use 8- and
  16-bit pixel formats. The [RLE format](formats/rle.md) describes the
  palettes, complete frames and delta records.
  The disc's `SETUP/DATA.Z` starts with bytes `13 5d 65 8c`. The archive
  and its companions use a member catalog and PKWARE DCL streams.
  [InstallShield .Z archives](../../common/installshield-z.md)

- **Original game running.** Recorded startup and a full Classic match.
  Used Windows Toolhelp32 to sample loaded modules and QEMU ATAPI sector
  reads to identify disc data accessed. Compared the Windows INI before
  and after changing an option, and repeated startup with the tray empty.
- **Hosted renderer calls.** Recorded transfers among the retail game,
  RenderWare core, display drivers and host stand-ins. The load map
  resolves relative addresses against each binary. [RenderWare calls](systems/renderware.md)

## The tools

| Command | What it does |
|---|---|
| `reluva-tool yahtzee files <game folder>` | Lists files and sizes in a game folder |
| `reluva-tool yahtzee play-files <game folder> [en\|fr\|de]` | Prints the digests of the files fair play checks |
| `reluva-tool yahtzee renderware-trace` | Records guest renderer transfers from startup through exit |
| `reluva --hash <files...>` | Prints signatures for the launcher detection table |
| `objdump -p <file>` | Lists PE headers and imported DLLs and functions |

## Working files not included

Retail files, recordings, raw RenderWare and ATAPI traces, and INI
copies live outside the repository. The [reference checklist](TESTING.md#a-playthrough-by-hand)
describes how to repeat the checks.
