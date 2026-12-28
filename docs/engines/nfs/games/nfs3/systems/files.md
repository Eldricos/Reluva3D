# Need for Speed III: how the game names its files

> **Status:** done · **Code:** `src/emulation/x86/win32_files.cpp`, `src/engines/nfs/host/game_host.cpp` · **Confidence:** Reluva's own (its host's functions), not traced in the game

## Overview

Every way Need for Speed III's own program can reach a file in Reluva,
as the content system needs it: what mod profiles must route (P5.4),
contain (P5.5) and never let through
([content-system.md](../../../../../common/content-system.md), Phase 5).
Audited in December 2026 from Reluva's stand-ins for Windows, since the
game reaches files only through them, and from what earlier work
recorded of the game: the imports ([first-survey.md](../research/first-survey.md)),
its threads ([threads.md](threads.md)) and its saves
([PLAN.md](../PLAN.md), Saves).

**The game reaches files only through functions Reluva provides.** Its
C runtime is Watcom's, linked into `nfs3.exe`, so `fopen` and the rest
call KERNEL32. Its DLLs (THRASH and iSND, [first-survey.md](../research/first-survey.md))
call only DirectDraw and DirectSound. An import Reluva doesn't provide
is bound to a stub that ends the run; nothing is loaded from disk for
it. `nfs.unit.files` keeps the list below complete: every function the
host provides whose name has to do with files must be in it.

## How it works

### The drives

`GameHost` gives the program two drives (`Win32Process::addDrive`):

- **C:** is the install folder. What the game writes goes to a folder
  of its own, `<save folder>/game` (`Drive::writable`): a file is copied
  there at its first write, and read from there afterwards. Under a mod
  profile that save folder is already the profile's
  (`GameTarget::savePath`, Phase 3).
- **D:** is the CD's folder, read-only, with the CD's label and serial
  (`Drive::type` 5). The game reads its music (`GameData/Audio/pc`)
  and movies (`FeData/movies`) there.

`Win32Process::hostPath(name, forWriting)` turns a Windows name into a
host file: the written copy where there is one, else the highest of a
mod profile's folders that has it (`Drive::layers`, P5.4), else the
drive's own, each part matched ignoring case; a name the game deleted
or moved away is not there (P5.5). Nearly everything below goes
through it. `mapPath`, which the 16-bit-era functions use, is
`hostPath` too, and makes the written copy before a write.

### The inventory

| What it does | Functions | How it reaches files now | What the content system needs |
|---|---|---|---|
| Opens a name | `CreateFileA`, `_lopen`, `OpenFile`, `GetPrivateProfileStringA` (reads an INI file) | `hostPath`: the written copy, else the drive's file; writing copies it first. `OpenFile` and `GetPrivateProfileStringA` go through `mapPath` | Done (P5.4, P5.5): the profile's view of C:, and a written copy made from what it shows, `OpenFile`'s too |
| Works on a handle | `ReadFile`, `WriteFile`, `SetFilePointer`, `GetFileSize`, `GetFileTime`, `GetFileType`, `SetEndOfFile`, `FlushFileBuffers`, `GetOverlappedResult`, `_lread`, `_llseek`, `_lclose`, `_hread`, `_hwrite` | The file the open chose; `GetFileTime` and `SetEndOfFile` look the name up again | Done (P5.4): the open was right, and the two that look the name up again use the same view |
| Lists a folder | `FindFirstFileA`, `FindNextFileA`, `FindClose` | The written folder and the drive's, each name once | Done (P5.4): the written folder, the profile's folders from the highest, then the drive's, each name once (`folderEntries`), spelled as the one it comes from has it; a deleted name left out (P5.5) |
| Reads about a name | `GetFileAttributesA`, `SetFileAttributesA` (does nothing), `GetFileVersionInfoA`, `GetFileVersionInfoSizeA` | `hostPath` | Done (P5.4): the profile's view |
| Changes files | `DeleteFileA`, `MoveFileA`, `CreateDirectoryA`, `RemoveDirectoryA` | Only the written folder is changed: a deletion or move of a file or folder the install or a mod has hides its name, recorded in the save folder | Done (P5.5): hidden in the profile's view only, from one run to the next; the install and mods stay |
| Maps a file | `CreateFileMappingA`, `MapViewOfFile`, `MapViewOfFileEx`, `FlushViewOfFile`, `UnmapViewOfFile`, `OpenFileMappingA` (finds none) | A copy of an open handle's bytes; a view mapped for writing is written back to that handle's file, which the open made the written copy | Done (P5.5): it follows the open, so it is the profile's file |
| Names and folders | `GetCurrentDirectoryA`, `SetCurrentDirectoryA`, `GetFullPathNameA`, `GetWindowsDirectoryA`, `GetSystemDirectoryA`, `GetModuleFileNameA`, `GetModuleFileNameW`, `GetShortPathNameA`, `GetTempPathA` (`C:\WINDOWS\TEMP`), `SHGetFolderPathA` (SHELL32's and SHFOLDER's), `SHGetPathFromIDListA` | Names only; `SetCurrentDirectoryA` and `GetShortPathNameA` check the name is there, and `SHGetFolderPathA` makes a folder it's asked to in the written folder | Done (P5.4): `SetCurrentDirectoryA` finds a folder only a mod has |
| Drives and the CD | `GetLogicalDrives`, `GetLogicalDriveStringsA`, `GetDriveTypeA`, `GetVolumeInformationA`, `GetDiskFreeSpaceA`, `SetErrorMode` | The drives as added | Done (P5.4): the CD stays the CD, never changed or layered |
| Code | `LoadLibraryA`, `GetProcAddress`, `GetModuleHandleA`, `FreeLibrary`, `LoadModule`, `WinExec`, `CreateProcessA`, `ShellExecuteA` | `LoadLibraryA` reads a DLL from the install alone (`ownPath`), never one the game wrote or deleted; the last four run nothing | Done (P5.5): code from the install only. The games have no official layers, and a mod's DLL is never loaded. A mod's patch to the program is reviewed at the start and applied in memory after the load (P6.7), never to the file |

Names that look like files but touch none: `CompareFileTime`,
`FileTimeToDosDateTime`, `FileTimeToLocalFileTime`, `FileTimeToSystemTime`, `FindResourceA` (the
module's own resources, in memory), `GetProfileStringA` (WIN.INI, which
holds nothing), `GetVersion`, `GetVersionExA`, `VerQueryValueA`,
`FindWindowA`, `DisableThreadLibraryCalls`, `GlobalFindAtomA`.

### Outside the program's functions

Reluva reads some of the game's files itself:

- **The program**, `nfs3.exe`, from the install (or the file the Play
  page was given), before it runs.
- **Glide's texture files** (`gu3dfLoad`, with `renderer=glide`) by the
  program's own names, through `hostPath`: the profile's view.
- **`glidedll=`**, a renderer from outside the install the player
  names, as code: Reluva's own setting, never from a profile or the
  game's files.
- **The registry**, in memory: it names the renderer DLL from Reluva's
  own settings, never from a file.
- **The Play page** finds the CD (`findFolders`: `cdpath=`, the install,
  a copy beside it). The data viewer's pages read the install itself;
  they are not the game played and stay outside the profile.
- `-netlog`, a tool's option, writes where it's told.

### The CD and the language

- The game reads the CD's files on D:, which is a CD drive with its
  label. A profile's mods are layers of both drives, the install's C:
  and the CD's D: (`game_host.cpp`), since Need for Speed II SE, which
  shares the host, reads some of its own files from the CD alone
  (P7.3a). The CD's label and serial are the drive's, not a file's, so
  a mod doesn't change how the game finds or checks its CD; whether
  this game reads a mod's music or movies over the CD's isn't measured.
- The game's language is the install's: it reads the text of its own
  language (`FeData/text/text.eng` in the English release,
  [tracks.md](../formats/tracks.md)). Nothing in Reluva chooses it. A
  mod that brings other text files changes only what the profile
  shows, as for any file.

### Threads

Two of the game's threads read files ([threads.md](threads.md)), and
the host runs the game's threads on threads of its own, so the routing
must answer from more than one thread at once. It does: the layers are
set before the game starts and only read after, finding a file changes
nothing, and the names deleted are kept behind a lock of their own
(`Win32Process::_deletedMutex`).

## In Reluva

The audit is done: P5.4 routes the reads and P5.5 the changes. What it
found that Reluva's Windows did wrong, and where each stands:

| Gap | Found | Now |
|---|---|---|
| `OpenFile` asked to write on the CD wrote the CD's folder: only `CreateFileA` checked for a read-only drive | December 2026 | Fixed: `mapPath` gives no file for a write on a CD drive, whichever function asks |
| `LoadLibraryA` read a DLL through `hostPath`, so one the game had written to its save folder would have been loaded as code | December 2026 | Fixed: `Win32Process::ownPath`, the drive's own files only |
| Deleting or moving an install file leaves it in place, and a deletion fails | December 2026 | Fixed (P5.5): the name is hidden, the file kept |
| `OpenFile` for writing a file with no written copy yet fails: it doesn't copy the install's first, as `CreateFileA` does | December 2026 | Fixed (P5.5): `mapPath` makes the copy |
| `MoveFileA` replaced a file that was there, and `RemoveDirectoryA` removed a folder with files in it | December 2026 | Fixed (P5.5): both fail, as on Windows |
| A written copy is made from the install's file | — | Fixed (P5.4): from what the profile shows |

## Sources and checks

- **How it was worked out:** the functions the host provides, listed by
  `Win32Process::providedNames` for a `GameHost` set up as for
  Need for Speed III, each read in `win32_files.cpp`, `win32.cpp`,
  `win32_system.cpp` and `game_host.cpp`.
- **How the routing is checked:** `nfs.unit.content`, the game's view
  read through its own functions: a profile's files over the install,
  listings, attributes, a mod's folder, writes copied from the mod's
  file, the adapter obligations; deletions and moves of a mod's and
  the install's files and folders, the record of them unseen and kept
  for the profile's next run alone, `OpenFile` and mappings.
- **How it was checked:** `nfs.unit.files`: the inventory against what
  the host provides, both ways; the CD unchanged through `CreateFileA`,
  `OpenFile`, `DeleteFileA`, `MoveFileA` and `CreateDirectoryA`; a DLL
  in the save folder never read as code.

## Open questions

- **Which of these the game calls.** No list of what `nfs3.exe`
  imports, or of the files it opens, was kept. A run with `-log` and
  the host's `fileOpened` lines would say, and would show whether it
  ever deletes, moves or maps a file.
- **The CD's own check.** Whether the game tells its CD by the label,
  a file, or only by the drive type hasn't been looked at.
