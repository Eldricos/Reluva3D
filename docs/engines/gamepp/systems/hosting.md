# Game++: running the original program

> **Status:** not started · **Code:** none yet · **Checked against:** `focom.exe`'s imports and the interfaces it asks for, read, not run · **Confidence:** from the code unless marked

## Overview

`focom.exe` run in Reluva's [x86 emulator](../../../common/x86/README.md)
is to be what the native engine is checked against ([PLAN.md](../PLAN.md)).
This is what it needs that the emulator hasn't got.

## How it works

| Library | State |
|---|---|
| DirectDraw 7, Direct3D 7, DirectInput, DirectSound | There |
| `mss32.dll` (Miles), the game's own | Not tried; the copy [Ultimate Yahtzee](../../yahtzee/README.md) came with runs as it is |
| `Smush.dll`, the game's own | Its start-up runs *(confirmed)*; it plays through DirectSound |
| KERNEL32, USER32, GDI32, SHELL32 | 11 functions missing of 119: seven that list a process's memory and modules, `CharNextA`, `CharPrevA`, `SetParent`, `ShellExecuteA` |
| MSVCP60 | 18 names missing of 82, most of them strings' and file streams' |
| DirectPlay | `IDirectPlay4A` and `IDirectPlayLobby3A` missing: the emulator has [DirectPlay 3](../../../common/x86/dplay.md). For multiplayer only |

Nothing of it has been run yet, so more may turn up.

## In Reluva

Not started: it's the plan's [third phase](../PLAN.md).

## Sources and checks

- **Where the facts come from:** `reluva-tool media-needs`,
  `reluva-tool pe-info`, and the names the emulator's source provides.
- **How it was checked:** each import looked for by name; `Smush.dll`
  loaded with `reluva-tool x86-run`.
- **Confidence:** from the code; confirmed where marked.
