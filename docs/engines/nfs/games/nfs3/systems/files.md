# Need for Speed III: how the game names its files

> **Status:** partial · **Code:** `src/emulation/x86/win32_files.cpp`, `src/engines/nfs/host/game_host.cpp` · **Confidence:** Reluva's own (its host's functions), not traced in the game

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
host file: the drive's folder, each part matched ignoring case, or the
written copy where there is one. Nearly everything below goes through
it. `mapPath`, which the 16-bit-era functions use, is `hostPath` too.

### The inventory

| What it does | Functions | How it reaches files now | What the content system needs |
|---|---|---|---|
| Opens a name | `CreateFileA`, `_lopen`, `OpenFile` | `hostPath`: the written copy, else the drive's file; writing copies it first. `OpenFile` goes through `mapPath` | The profile's view of C: (P5.4); a copy made from what the profile shows, not the install's (P5.5) |
| Works on a handle | `ReadFile`, `WriteFile`, `SetFilePointer`, `GetFileSize`, `GetFileTime`, `GetFileType`, `SetEndOfFile`, `FlushFileBuffers`, `GetOverlappedResult`, `_lread`, `_llseek`, `_lclose`, `_hread`, `_hwrite` | The file the open chose; `GetFileTime` and `SetEndOfFile` look the name up again | Nothing more once the open is right, but the two that look the name up again (P5.4) |
| Lists a folder | `FindFirstFileA`, `FindNextFileA`, `FindClose` | The written folder and the drive's, each name once | Every layer of the profile, each name once, a deleted name left out (P5.4) |
| Reads about a name | `GetFileAttributesA`, `SetFileAttributesA` (does nothing), `GetFileVersionInfoA`, `GetFileVersionInfoSizeA` | `hostPath` | The profile's view (P5.4) |
| Changes files | `DeleteFileA`, `MoveFileA`, `CreateDirectoryA`, `RemoveDirectoryA` | Only the written folder is changed. Deleting an install file fails, and it stays; a move copies the file out and leaves the install's in place | A deletion or move hides the name in the profile's view, inside its save folder only (P5.5) |
| Maps a file | `CreateFileMappingA`, `MapViewOfFile`, `MapViewOfFileEx`, `UnmapViewOfFile`, `OpenFileMappingA` (finds none) | A copy of an open handle's bytes | Nothing more: it follows the open |
| Names and folders | `GetCurrentDirectoryA`, `SetCurrentDirectoryA`, `GetFullPathNameA`, `GetWindowsDirectoryA`, `GetSystemDirectoryA`, `GetModuleFileNameA`, `GetModuleFileNameW` | Names only; `SetCurrentDirectoryA` checks the folder is there | `SetCurrentDirectoryA` sees the profile's folders (P5.4) |
| Drives and the CD | `GetLogicalDrives`, `GetLogicalDriveStringsA`, `GetDriveTypeA`, `GetVolumeInformationA`, `GetDiskFreeSpaceA`, `SetErrorMode` | The drives as added | Unchanged: the CD stays the CD (P5.5) |
| Code | `LoadLibraryA`, `GetProcAddress`, `GetModuleHandleA`, `FreeLibrary`, `LoadModule`, `WinExec`, `CreateProcessA`, `ShellExecuteA` | `LoadLibraryA` reads a DLL from the install alone (`ownPath`); the last four run nothing | Code from the install and its official layers only, a mod's never without review (P5.5) |

Names that look like files but touch none: `CompareFileTime`,
`FileTimeToLocalFileTime`, `FileTimeToSystemTime`, `FindResourceA` (the
module's own resources, in memory), `GetProfileStringA` (WIN.INI, which
holds nothing), `GetVersion`, `GetVersionExA`, `VerQueryValueA`,
`FindWindowA`, `DisableThreadLibraryCalls`.

### Outside the program's functions

Reluva reads some of the game's files itself:

- **The program**, `nfs3.exe`, from the install (or the file the Play
  page was given), before it runs.
- **Glide's texture files** (`gu3dfLoad`, with `renderer=glide`) by the
  program's own names, through `hostPath`: the profile's view (P5.4).
- **`glidedll=`**, a renderer from outside the install the player
  names, as code (P5.5 keeps it outside any profile).
- **The registry**, in memory: it names the renderer DLL from Reluva's
  own settings, never from a file.
- **The Play page** finds the CD (`findFolders`: `cdpath=`, the install,
  a copy beside it). The data viewer's pages read the install itself;
  they are not the game played and stay outside the profile.
- `-netlog`, a tool's option, writes where it's told.

### The CD and the language

- The game reads the CD's files on D:, which is a CD drive with its
  label. A profile's mods are layers of the install, C:; whether a mod
  may also replace the CD's music or movies is P5.4's to settle, and
  until then D: stays as it is.
- The game's language is the install's: it reads the text of its own
  language (`FeData/text/text.eng` in the English release,
  [tracks.md](../formats/tracks.md)). Nothing in Reluva chooses it. A
  mod that brings other text files changes only what the profile
  shows, as for any file.

### Threads

Two of the game's threads read files ([threads.md](threads.md)), and
the host runs the game's threads on threads of its own, so the routing
P5.4 adds must answer from more than one thread at once.

## In Reluva

The audit is done; the routing it calls for is P5.4's and P5.5's. What
it found that Reluva's Windows did wrong, and where each stands:

| Gap | Found | Now |
|---|---|---|
| `OpenFile` asked to write on the CD wrote the CD's folder: only `CreateFileA` checked for a read-only drive | December 2026 | Fixed: `mapPath` gives no file for a write on a CD drive, whichever function asks |
| `LoadLibraryA` read a DLL through `hostPath`, so one the game had written to its save folder would have been loaded as code | December 2026 | Fixed: `Win32Process::ownPath`, the drive's own files only |
| Deleting or moving an install file leaves it in place, and a deletion fails | — | P5.5 |
| `OpenFile` for writing a file with no written copy yet fails: it doesn't copy the install's first, as `CreateFileA` does | — | P5.5 |
| A written copy is made from the install's file | — | Under a profile, from what the profile shows (P5.5) |

## Sources and checks

- **How it was worked out:** the functions the host provides, listed by
  `Win32Process::providedNames` for a `GameHost` set up as for
  Need for Speed III, each read in `win32_files.cpp`, `win32.cpp`,
  `win32_system.cpp` and `game_host.cpp`.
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
