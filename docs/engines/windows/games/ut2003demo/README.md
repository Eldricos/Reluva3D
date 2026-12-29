# Unreal Tournament 2003 Demo

The demo of Unreal Tournament 2003 (Digital Extremes and Epic Games,
distributed by Atari), an arena shooter: its program,
`System\UT2003.exe`, run by the [`windows` engine](../../README.md) on
[Reluva's Windows](../../../../common/x86/windows.md), as
[its record](../../records.md) says. Game id `ut2003demo`, its record in
`src/engines/windows/records.cpp`. It's the first game of 2003 to 2005
Reluva plays (the [expansion plan](../../../../expansion-plan.md)'s
E32).

## Releases

| Release | How it's recognised | Notes |
|---|---|---|
| Demo build 2206, English | The install's `System/UT2003.exe`, `System/Core.dll`, `System/Engine.dll` and `Maps/DM-Antalus.ut2`, by their MD5s and sizes | Its log gives version 2206 and the build of 16 February 2003 *(seen, not traced)* |

The full game and the demo's other builds aren't known to Reluva. Each
would need a record of its own, checked on its own files.

## Where it stands

- **Plays:**
  - its intro (NVIDIA's logo, then Epic's, Digital Extremes' and
    Atari's), drawn by Direct3D 8 at 800×600;
  - the main menu, by the mouse;
  - Instant Action's map list, and a match on DM-Antalus with four bots:
    the player joins with a weapon and its heads-up display, and the
    bots fight back.
- **Not yet:** its sound hasn't been heard, network play hasn't been
  tried, and the other three maps haven't been played
  ([known differences](KNOWN_DIFFERENCES.md)).

Its machine: Windows XP, a Pentium III at the profile's 500 MHz, 512 MB
for the program, and the larger room for native functions. Drive C: is
the demo's folder, named `UT2003DEMO`. It has its threads on host
threads, the era's GDI, the XP era's calls, MSVCR70 and DirectX 8. Its
program's copy of memory (`UT2003.exe+37f0`) runs as a
[host function](../../../../common/x86/replaced-functions.md), where its
bytes are the demo's. Into a match, headless, 150 seconds drew 2,777
and 2,519 frames with it, 2,391 and 2,424 without
(`-own-functions`): between 4% and 16% more, as the runs vary
*(seen, not traced)*.

## Using it

The demo comes as an installer, `ut2003demo2206.exe`. Install it on
Windows, or unpack it with an archiver that reads it, and add the
folder holding `System/`, `Maps/` and `Textures/` in the launcher. Its
readme (`Help/ReadMe-Demo.int.txt`) is under *Documents*. The demo
answers the keyboard as window messages and the mouse through
DirectInput, as on Windows. Its own keys are set in its *Settings*
menu and kept with its saves. It has no settings in Reluva beyond the
machine's (*Game Options*).

The demo moves its pointer by the mouse's motion times its menu's
sensitivity (`MenuMouseSens`, 1.25), not to where the host's pointer
is, so its pointer and the host's part company. That's as on Windows,
where the demo holds the mouse.

When the window is closed, the demo is asked to close, as on Windows,
and stopped after 3 seconds if it hasn't. It saves no game to go back
to, so *Continue Game* isn't offered. Pausing isn't offered either,
since the program keeps its own time. The frame cap stays at the
engine's 60.

## This folder

| Page | What's in it |
|---|---|
| This page | The release, where it stands, how to use it |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva differs from the demo on Windows XP |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out |

## Sources and confidence

- **Sources:**
  - the demo's files: its program and libraries, scanned with
    `reluva-tool windows-needs` (their imports and instruction sets),
    and its readme;
  - the demo run in Reluva, with `reluva-tool windows run` and its
    `-trace`, and the demo's own log (`System/UT2003.log`).
- **Confidence:**
  - what it shows and does: seen, not traced;
  - the parts it needs: from the code (the scans);
  - the processor: published (the readme's least) and from the code
    (Engine.dll's SSE).

How each was found: [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md).
