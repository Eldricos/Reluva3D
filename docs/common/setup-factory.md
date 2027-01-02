# Setup Factory installers

## What it is

The installers Indigo Rose's Setup Factory 5 made (1999), as far as Reluva
reads them: enough to take the files out of one on any system, without
running it.

## What Reluva supports

`src/common/setup_factory.cpp` (`unpackSetupFactory`) unpacks all the
files an installer holds for its application's folder, checking each one's
CRC. An engine's import copies them with `ImportPlan::File::contents`.

Files that the installer copies from the CD, or puts elsewhere (Windows's
folders), are left out. A list with conditions on its packed files isn't
read, nor are other versions' installers.

## The format

Numbers are little-endian. Packed data is PKWARE's ([dcl.md](dcl.md)).

1. **A Windows program.** What follows starts where its last section ends.
2. **A mark,** the bytes 0xE0 to 0xE7, and a 32-bit count of the
   installer's own files. Each is a name of 16 bytes, its packed size, the
   CRC-32 of it unpacked (as zip's), and the data: `irsetup.exe`, the real
   installer; `irsetup.dat`, what to install; a language's texts; pictures.
3. **The files to install,** one after another, with nothing between
   them. What they are is in `irsetup.dat`.

`irsetup.dat` starts with those files, an MFC archive of `CFileInfo`
objects: a 16-bit count, then for each the class (its name the first
time, two bytes after) and:

| Field | What |
|---|---|
| 4 strings | the author's own path; the file's name; the author's folder; its extension |
| string | where on the CD it is (`%SrcDrv%...`); empty for one in the installer |
| 32 bits | size |
| 38 bytes | attributes, dates and a version |
| string | the folder it goes to (`%AppDir%\Scripts`) |
| 5 bytes, string, 9 bytes | shortcuts: the string is a shortcut's name |
| string, 21 bytes | `None` in all seen |
| 16 bits | how many conditions follow |
| 32 bits, 32 bits, 8 bits | packed size, CRC-32, and 1 if it's stored as it is |
| 36 bytes | not worked out |

A string is a byte of length and its characters. The files on the CD come
after those in the installer.

## Sources and checks

- **Where the facts come from:** worked out from The Crystal Key's
  `Setup.exe` (1,545,144 bytes) and a folder it installed.
- **How it was checked:** all 63 packed files match their CRCs and end
  where the installer does, and every one is byte for byte what the
  installed folder has. `common.unit.archives` unpacks an installer made in
  code, and damaged ones.
- **Confidence:** confirmed on that one installer; inferred for the names
  given to fields.

## Used by

- **`ishell`**: [The Crystal Key's import](../engines/ishell/games/crystalkey/README.md#using-it),
  for the cursors, which its CDs have nowhere else.
- `src/common/install_archive.cpp`: every import, as one of the kinds
  of [install-archives.md](install-archives.md).
