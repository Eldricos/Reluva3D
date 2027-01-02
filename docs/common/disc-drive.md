# Drives from disc images

## What it is

A drive whose files are a disc image's, for the emulated machines' file
layers, which work on this machine's files: `DiscDrive`, in
`src/common/disc_drive.cpp`. It lays the disc's folders out in a folder
of its own, each file there at its size but empty, and reads a file's
bytes off the image the first time the machine opens it. A game runs
from its CD's image without the CD copied out first.

## What Reluva supports

- **Images:** those [the ISO 9660 reader](cd-images.md) opens: a cue
  sheet's first data track, or an .iso. Names are the primary volume's
  (8.3, for DOS) or Joliet's long ones (for Windows), as the drive asks.
- **Windows' drives:** `Win32Process::Drive::disc`, the drive's `root`
  its `folder()`, a CD (type 5). The `windows` engine's `HostSetup::disc`
  makes D: so, laid out in the saves' `discs/D`; `reluva-tool windows
  run ... -disc image` gives one.
- **DOS's drives:** the machine's `discs` setting names a CD drive's
  image, as for MSCDEX's sectors and audio; where `drives` has no folder
  for that letter, the drive's files are the image's, laid out in
  `discCache`, or the writes' `discs`, a folder for each drive. Without
  either the drive has MSCDEX's sectors only, as a folder-less disc did.
- **Listing before reading:** a folder's listing gives each file's
  size before any is read, so a program that checks its CD's files by
  their sizes finds them.
- **Its own folder only:** it lays a disc out in `files` under the folder
  it's given, beside `reluva-disc.txt`, and empties it for the next disc;
  it refuses a folder that holds anything else.

Not done:

- **Reads in pieces:** a file is read whole when it's first opened, not
  as the program reads it: a large film is copied out at once.
- **Kept between runs:** the layout is made afresh each time, and what
  was read before is read again.
- **The files' dates and attributes:** they're those of the copies made,
  not the disc's records.
- **Empty folders**, and a disc's files over several extents, as the
  reader leaves them out.
- **Room:** each file is made at its size. On a file system with sparse
  files (Linux's, macOS's) that takes no room until it's read; on
  Windows' NTFS it is reserved *(inferred)*.

## How it works

`open` reads the image's file system, makes the folder, and for each file
makes its folders and the file, set to its size (`resize_file`). Each
file is known by its path under the folder. `fetch(host)` is called by
the file layers with the host path a program's path was mapped to,
before the file is opened, read or copied to be written: for one of the
disc's files not read yet, it writes the file's bytes from the image over
it, 64 KB at a time, under a lock, so any thread may call it; any other
path it leaves alone. Windows' `hostPath` and DOS's `Drives::map` call
it for a drive with a disc.

## Sources and checks

- **Confidence:** Reluva's own layer, on the ISO 9660 reader.
- `common.unit.drives`:
  - `disc layout`: each file at its size and unread; read once, whole
    and right, over more than one piece; a path not on the disc left
    alone; laid out afresh when opened again; a folder of other files
    refused, and left as it was.
  - `disc drive`: a Windows program's D: from the image: a CD
    (`GetDriveTypeA`), listed by `FindFirstFileA` at its size before it's
    read, opened and read whole by `CreateFileA` and `ReadFile`, and not
    written to.
- `common.unit.dos_machine`'s `disc files`: a DOS program opens and reads
  a file on D:, a drive given only its image, through interrupt 21h;
  MSCDEX has the disc too.

## Used by

- `src/emulation/x86/win32_files.cpp`: Windows' drives.
- `src/emulation/dos/drives.cpp` and `machine.cpp`: DOS's drives.
- `src/engines/windows/host.cpp`: the `windows` engine's D:.
