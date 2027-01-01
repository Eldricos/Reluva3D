# A game's record

> **Status:** partial · **Code:** `src/engines/windows/records.h`, `records.cpp`, `host.cpp` · **Checked against:** Flight Unlimited's and Unreal Tournament 2003's demos and Quake II's test, run in Reluva

## What it is

A record is all the `windows` engine knows of one release of a game: how
it's recognised, how its program runs, and what the launcher shows of it.
A game needs no code of its own here, only its record. What it needs
beyond the fields below is work for the shared stand-ins, or for an
engine of its own.

## What a record holds

| Field | What it is |
|---|---|
| `gameId`, `name`, `release`, `language` | The game's id, its name as the launcher shows it, the release, its language |
| `files` | The files that must be there, each by its name (with its folders), the MD5 of its first bytes and its size, as `reluva --hash` prints them: detection's table is made from them |
| `program` | Its program, from the game folder: `FLIGHT.EXE`, or `System\UT2003.exe` in a folder of its own |
| `driveLabel` | Drive C:'s volume label |
| `parts` | What the host turns on (below) |
| `windowsVersion` | The release of Windows it's told of, by the `windows_version` setting's id; the player's setting comes first |
| `cpu` | The [processor](../../common/x86/cpu-profiles.md) it's told of, by the `cpu` setting's id, for a game that needs one (SSE, say); the player's setting comes first; empty, none |
| `memoryMb` | Its memory, 64 MB unless set |
| `natives` | The room for native functions, `Cpu::kUsualNatives` (4096) unless set: more moves every native's address, so only for a game whose libraries need it ([the budget](../../common/x86/windows.md#the-budget-of-natives)) |
| `registry` | Values set before it starts, as its installer leaves them: among them, the `InprocServer32` keys of the COM servers it installs (`kXpCalls` finds them) |
| `exitListCall` | Where its exit function calls its list of what to do at exit (below); 0 for none |
| `replacedFunctions` | The program's functions run by host functions, for speed, each by its module, place, length and the MD5 of its bytes as in the file, where those are its bytes ([replaced functions](../../common/x86/replaced-functions.md)); none unless named |
| `icons`, `documents`, `nativeControls`, `nativeControlsNotice`, the restrictions | For the launcher: its icon's files, its readme, whether it sets up its own keys (and, if it does, what they still change), and why Continue Game, manual pause and the frame cap aren't offered |

### Parts

Each is a call a hosting engine makes. Its name in the record is the one
the [compatibility scan](../../common/x86/windows-needs.md) uses, so the
scan's verdict says which a game needs:

| Part | The scan's name | What it turns on |
|---|---|---|
| `kHostThreads` | `useHostThreads()` | Threads, each on a host thread, and the run that ends as the program ends the process |
| `kEraGdi` | `useEraGdi()` | The era's GDI and palette calls |
| `kXpCalls` | `provideXpCalls()` | The calls of the later releases, and the settings files' |
| `kMsvcr70`, `kMsvcr71`, `kMsvcr80`, `kMsvcp60`, `kMsvcp71` | `addMsvcr70()`, `addMsvcr71()`, `addMsvcr80()`, `loadMsvcp60()`, `loadMsvcp71()` (with `addMsvcr71()`) | The later C and C++ runtimes |
| `kDirectX8` | `Machine::directX8` | DirectX 8's Direct3D, DirectInput and DirectSound |
| `kA3d` | `Machine::a3d` | A sound card with A3D |
| `kDirectMusic`, `kDirectShow` | `Machine::directMusicMixer`, `Machine::directShowMixer` | DirectMusic, and DirectShow's films |
| `kPalettized` | `DirectX::offerPalettized()` | The 8-bit display modes, listed first |
| `kUnicodeWindows` | `useUnicodeWindows()` | Windows and their messages in UTF-16, with the XP-era calls |
| `kRaiseFaults` | `raiseFaults()` | The program's own faults, and its `INT n`, raised for its handlers, as on Windows ([exceptions](../../common/x86/exceptions.md#the-programs-own-faults)) |
| `kLocalNetwork` | `LocalSockets` | Winsock with a network that reaches only the machine itself, where it would otherwise have none ([Winsock](../../common/x86/winsock.md#the-machines-own-network)) |
| `kVoodooOpenGl` | `Machine::voodooOpenGl` | Reluva's [MiniGL](../../common/x86/opengl.md#3dfxs-minigl) in place of the game's own `3dfxgl.dll`, and a Voodoo with Glide: a Voodoo Graphics unless the player's *Glide Board* names another ([below](#a-voodoo)) |
| `kFineCounter` | `useFineCounter()` | The performance counter moving every microsecond, not every millisecond ([windows.md](../../common/x86/windows.md#the-performance-counter)) |

The scan can't say a game needs `kVoodooOpenGl`: it sees a library the
game loads by name, not that it's 3dfx's. The scan names `Winsock` where a program imports it, not which network
it needs: a program that won't start without one needs `kLocalNetwork`,
which a run shows. Nor can it say a program needs `kFineCounter`, whose
need is in how the program uses the counter's answers. It can't find
`kPalettized` either: it's a choice the program makes among the
modes it's offered, not an import. A game of 8-bit colour offered only
16- and 32-bit modes, as DirectX offers by default, takes one of those.
Flight Unlimited's demo then draws its 8-bit pixels into it, at half the
width and in the wrong colours *(seen, not traced)*.

The MSVCRT stand-in and the media libraries are always there, as every
hosting engine has them.

### A Voodoo

A record with `kVoodooOpenGl` gets *Glide Board*, *Glide Video
Filter* and *MiniGL Drawing* among its game's options
(`settings::kGlideBoard`, `glide_video_filter`, two of the
[player's overrides](../../common/graphics/glide.md#the-players-overrides),
and `minigl_drawing`). A board the setting doesn't name rightly leaves
the Voodoo Graphics. The MiniGL draws by Direct3D's pixel code unless
`minigl_drawing` is `glide`, when the board's own pipeline draws what
it can ([drawn by the Voodoo's pipeline](../../common/x86/opengl.md#drawn-by-the-voodoos-pipeline));
Glide's other options aren't offered. The Voodoo's Glide is there for a game that calls it itself;
its natives don't fit the usual room, so such a record also sets
`natives` to `Cpu::kMostNatives`.

### The exit list's guard

Some programs' runtimes keep a list of what to do at exit, run by their
exit function, and a fixed count of entries. Flight Unlimited's demo
calls exit again while that list runs (its last entry empties the
window's messages with a WM_QUIT of its own, whose message loop calls
exit on finding it). The list then runs a second time, calling through
its empty entries *(from the code)*. On Windows 95, address 0 can't be
read, so the original would fail there too, at quitting, after the
screens of the full game *(inferred)*.

`exitListCall` names the exit function's `CALL [list]`. The host checks
that it's one (`FF 15`) and puts a native in its place. The first call
goes on into the list. A second, made while the list runs, ends the
program there, with the exit code the function has, as ExitProcess
would. A record whose address isn't such a call is refused, naming it.

## Sources and checks

- **Where the facts come from:**
  - the fields: what the hosting engines already set for their games
    ([LEGO Island](../legoisland/systems/running.md), LEGO Alpha Team,
    Jedi Knight), gathered here;
  - the parts: the scan's own list;
  - the palette and the exit list: Flight Unlimited's demo, run in
    Reluva and its code read with `reluva-tool pe-disasm`
    ([its notes](games/flightunlimiteddemo/REVERSE_ENGINEERING.md)).
- **Confidence:**
  - the fields and parts: from the code, as Reluva's own;
  - the demo's 8-bit modes: seen, not traced;
  - its exit list: from the code;
  - how Windows 95 would end it: inferred.
- **Tests:**
  - `windows.unit.detection`: each record is a row of the table, under
    an id of its own, its program among its files, and the launcher's
    hooks give what it says;
  - `windows.unit.host`: a program made in the test writes `C:\OUT.TXT`
    into the saves and ends itself, with and without host threads; an
    exit function whose list calls it again ends, guarded, and runs out
    of stack unguarded; and a guard at an address that isn't such a
    call is refused.
