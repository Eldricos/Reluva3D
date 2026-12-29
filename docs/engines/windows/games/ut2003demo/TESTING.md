# Unreal Tournament 2003 Demo: testing

## Automated checks

### Unit tests

The engine's suites in `tests/engines/windows/unit/` take the demo's
record with the others ([Flight Unlimited's testing](../flightunlimiteddemo/TESTING.md#unit-tests)):

| Suite | What it checks |
|---|---|
| `windows.unit.detection` | Each record as a row of detection's table, the launcher's hooks giving what the record says, its processor one Reluva knows |

The calls the demo needed that Windows lacked here are tested where
they're stood in for, as a program calls them:

| Suite | What it checks |
|---|---|
| `common.unit.windows_xp` | `FindWindowEx`, `GetClassInfoEx` with the common controls' classes, `GetProcessWorkingSetSize`, the atoms' UTF-16 forms, `Shell_NotifyIcon`, `SetKeyboardState` and `RegisterHotKey`, each called through a DLL that imports it |
| `common.unit.windows_exports` | `LoadLibraryA` with the path of a DLL `loadProgram` loaded, its extension left off, giving that DLL |
| `common.unit.windows_version` | Those stand-ins add no address to a process whose program doesn't import them |

### The game-files test

Not yet: what a run gives depends on the host's time, as the demo keeps
its own, so it has no record to compare yet.

### What the automated checks don't cover

The demo itself running. That's checked by hand, below.

## A playthrough by hand

With the demo's folder (a copy, or with `-writes`):

```bash
build/reluva-tool windows run <folder> 170 /tmp/ut.ppm -every 20 -writes /tmp/ut-writes -clicks 40:0:0,45:320:332,60:602:458,120:602:458
```

- The intro's logos, then the main menu by about 20 seconds.
- At 40 seconds the pointer goes to the corner; at 45 it's on
  *Instant Action* (the demo's pointer moves 1.25 times the motion)
  and clicks it: the map list, with DM-Antalus chosen.
- At 60 seconds, *Play*: the map loads, with "Press FIRE to start!".
- At 120 seconds, a click joins the match: the weapon, the heads-up
  display, and the bots.
- `/tmp/ut-writes/System/UT2003.log` ends with the match's lines.

`-trace` writes each stand-in called, for finding why it stops.

## Last checked

December 2026: the steps above, on the demo's install unpacked from
`ut2003demo2206.exe`, headless with `reluva-tool windows run`.
