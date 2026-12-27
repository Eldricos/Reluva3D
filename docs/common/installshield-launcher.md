# InstallShield launchers

## What it is

The `setup.exe` of an InstallShield 11 Windows Installer setup, built as
one file to download: a Windows program with the setup's files after its
sections (its settings, its translations, the Windows Installer engine's
own setups, and the database, `.msi`), each obscured.
`src/common/installshield_launcher.cpp` (`readInstallShieldLauncher`,
`extractInstallShieldLauncherFile`) lists them and takes one out. Nothing
of the program is run or read but its section table. Not InstallShield's
cabinets ([installshield.md](installshield.md)), nor its `.Z` archives
([installshield-z.md](installshield-z.md)).

## What Reluva supports

- **Listing** the files: their names, sizes and where they are, checked to
  lie inside the launcher.
- **Taking one out** whole into memory, its obscuring undone.
- **Refused:** a file that isn't a Windows program, a program with nothing
  after its sections or something else there, a list cut short or past
  the file's end, an empty name or one filling its field, and a file
  stored with flags other than 6 (the only kind seen).
- **Not read:** what the other flags mean, and the launcher's own
  settings (`Setup.ini` is one of the files; what it says is left to the
  engine). Nothing is written.

## The format

Numbers are little-endian. What follows the program starts where its
sections end: the largest of each section's place in the file plus its
size there (the PE section table).

| Offset | Size | What |
|---|---|---|
| 0 | 14 | `InstallShield` and a 0 |
| 14 | 2 | The number of files |
| 16 | 30 | 0 |
| 46 | | The files, each an entry and then its bytes |

**An entry** is 312 bytes: the file's name (260 bytes, ended by a 0), its
flags (4), 0 (4), its size (4), then 40 bytes of 0. Its bytes follow it,
and the next entry follows them; the last file ends at the launcher's end.

**The obscuring** of a file stored with flags 6: byte *i* of the file is
the stored byte with its two halves (nibbles) swapped, XORed with
*key*[(*i* mod 1,024) mod *n*], where the key is the file's name (*n*
bytes, as stored) with each byte XORed with `EC CA 79 F8` in turn
(byte *k* with the (*k* mod 4)th). So the key runs over the name again
every *n* bytes, and starts again from its first byte every 1,024.

## Sources and checks

- **Where the facts come from:** the data alone, nothing published nor
  anyone else's account or code, and the program not taken apart: Star
  Trek: Legacy's two patches (`STL_patch_v1.1.exe`, `STLegacyv1.2.exe`,
  8 files each). The layout was read off the bytes after the program.
  The obscuring was found from a file known whole: the DVD's own
  `0x0409.ini`, the same file by its MD5 as each patch's first, gave the
  key for that name, and the files' first bytes as their kinds begin
  (`MZ` for a program, `D0 CF 11 E0` for a database or a transform,
  `[` for a settings file) gave the others; the four bytes are the key less the names. The
  1,024-byte runs show as the key starting again in the long files.
- **How it was checked:** all 16 files of the two patches come out
  whole, by MD5 against copies of them taken out otherwise; the databases open
  ([msi.md](msi.md)) and their cabinets unpack to the files their
  setups install, each with the MD5 its `MsiFileHash` table gives.
  `common.unit.installshield_launcher` reads launchers built by the test
  (`tests/support/installshield_launcher_writer.h`): files longer than
  1,024 bytes, an empty one, names of other lengths, a program of
  another size; and refuses the cases above, and survives damaged
  copies.
- **Confidence:** confirmed, on the two patches. What the header's zeros,
  the entry's other fields and other flags mean is unknown; other
  InstallShield versions may differ *(guessed)*.

## Used by

- Star Trek: Legacy's patches, applied as the game is imported
  ([game-files.md](../engines/stlegacy/systems/game-files.md#patches)).
