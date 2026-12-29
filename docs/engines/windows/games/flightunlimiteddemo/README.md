# Flight Unlimited Demo

The Windows 95 demo of Flight Unlimited (Looking Glass Technologies,
1996), a flight simulator of aerobatics: its program, `FLIGHT.EXE`, run
by the [`windows` engine](../../README.md) on
[Reluva's Windows](../../../../common/x86/windows.md), as
[its record](../../records.md) says. Game id `flightunlimiteddemo`, its
record in `src/engines/windows/records.cpp`.

## Releases

| Release | How it's recognised | Notes |
|---|---|---|
| Windows 95 demo, English | The install's `FLIGHT.EXE`, `GENPILE/DEMO.RES` and `ENGPILE/STRINGS.RES`, by their MD5s and sizes | Its installer names it "Flight Unlimited for Windows95 Demo", version 1.0 (`SETUP.INS`) *(seen, not traced)* |

The full game isn't known to Reluva. Its program is built for the full
game's files as well as the demo's *(seen, not traced)*. It would need
a record of its own, checked on its own files.

## Where it stands

- **Plays:**
  - the start-up notice;
  - the office in 8-bit colour, at 640×480 and then 1024×768;
  - the tour of the office through its stations, by the mouse (the
    whiteboard, the panel of hoops, the globe, the fusebox);
  - Escape leaving the tour;
  - quitting by the office's exit, through the two screens of the full
    game, with the program ending itself. Its pilot's logs
    (`LOGS/PILOT000.LOG`, `PILOTCUR.LOG`) are written to the saves.
- **Not yet:** the lessons and flying haven't been reached, nor its
  sound heard ([known differences](KNOWN_DIFFERENCES.md)).

Its machine: Windows 95, a Pentium at its default clock, 64 MB. Drive C:
is the game's folder, named `FLIGHT`. It has its threads on host
threads, the era's GDI, the settings files' calls and DirectX's 8-bit
modes.

## Using it

Add the demo's folder in the launcher, as its installer left it, with
`GENPILE/` and `ENGPILE/` beside `FLIGHT.EXE`. Its readme
(`README.TXT`) is under *Documents*. The demo answers the mouse and the
keyboard as on Windows, and a joystick as DirectInput's. Its own keys
are in its readme. It has no settings in Reluva beyond the machine's
(*Game Options*).

When the window is closed, the demo is asked to close, as on Windows,
and stopped after 3 seconds if it hasn't. It saves no game to go back
to, so *Continue Game* isn't offered. Pausing isn't offered either,
since the program keeps its own time. The frame cap stays at the
engine's 60.

## This folder

| Page | What's in it |
|---|---|
| This page | The release, where it stands, how to use it |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva differs from the demo on Windows 95 |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out |

## Sources and confidence

- **Sources:**
  - the demo's files: its program, read with `reluva-tool pe-disasm`
    and `windows-needs`, and its `README.TXT` and `SETUP.INS`;
  - the demo run in Reluva, with `reluva-tool windows run`.
- **Confidence:**
  - what it shows and does: seen, not traced;
  - the parts it needs: from the code (the scan) and seen, not traced
    (the 8-bit modes);
  - its exit list: from the code ([records.md](../../records.md#the-exit-lists-guard)).

How each was found: [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md).
