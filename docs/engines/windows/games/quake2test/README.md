# Quake II Test

id Software's test release of Quake II, a first-person shooter, made
"to help us uncover architectural problems" before the full game (its
readme): its program, `q2test.exe`, run by the
[`windows` engine](../../README.md) on
[Reluva's Windows](../../../../common/x86/windows.md), as
[its record](../../records.md) says. Game id `quake2test`, its record
in `src/engines/windows/records.cpp`.

## Releases

| Release | How it's recognised | Notes |
|---|---|---|
| Test 3.00, English | `q2test.exe`, `ref_soft.dll`, `gamex86.dll` and `baseq2/pak0.pak`, by their MD5s and sizes | The program's version string is "3.00 x86 Oct 19 1997" *(from the code)* |

The full game, its demo and its patches aren't known to Reluva. Each
would need a record of its own, checked on its own files.

## Where it stands

- **Plays:**
  - its recorded demo (`demos/demo1.dm2`, on the map `demo3`), from the
    start, drawn by its software renderer at 320×240 in a window;
  - its main menu, by Escape;
  - a game started from it (*Game*, then a skill): the player in a
    map, with a weapon and the status bar, and the game's saves
    written.
- **Its OpenGL renderer** (`ref_gl.dll`), where its settings ask for
  it (`vid_ref gl`): the recorded demo at 640×480, on Reluva's
  [OpenGL](../../../../common/x86/opengl.md), and on 3dfx's
  [MiniGL](../../../../common/x86/opengl.md#3dfxs-minigl) where they
  ask for that too (`gl_driver 3dfxgl`).
- **Not yet:** its sound hasn't been heard
  ([known differences](KNOWN_DIFFERENCES.md)).

Its machine: Windows 95, 256 MB for the program, the larger room for
native functions, and a Voodoo Graphics, whose video filter the MiniGL's
frames go through. Drive C: is the test's
folder, named `Q2TEST`. It has the XP era's calls, a network that
reaches only the machine itself
([Winsock](../../../../common/x86/winsock.md#the-machines-own-network)),
and the [performance counter](../../../../common/x86/windows.md#the-performance-counter)
moving every microsecond. Without the network it stops as it starts;
without the counter its loading times out
([how it was worked out](REVERSE_ENGINEERING.md)).

## Using it

The test comes as an archive. Unpack it and add the folder holding
`q2test.exe` and `baseq2/` in the launcher. Its readme (`readme.txt`)
is under *Documents*. The test answers the keyboard and mouse as window
messages, as on Windows. Its own keys are set in its *Key Config* menu
(F4) and kept in `baseq2/config.cfg`, with its saves. Its renderer is set by `vid_ref` and `gl_driver` in
`baseq2/config.cfg`; whether its *Video* menu sets them hasn't been
tried. Beyond the machine's settings, *Game Options* has
the Voodoo's *Glide Board*, *Glide Video Filter* and *MiniGL Drawing*
([the record's Voodoo](../../records.md#a-voodoo)), which apply on the
MiniGL alone.

It saves and loads its own games, from its menus (F2, F3), so *Continue
Game* isn't offered. Pausing isn't offered either, since the program
keeps its own time. The frame cap stays at the engine's 60.

After its recorded demo has played once, it stops with "ERROR:
SV_SendClientMessages: msglen > MAX_MSGLEN" and shows its console. The
readme says as much: "The in-game demo will only play one time and then
end in an error" *(published)*. Escape still opens its menu.

## This folder

| Page | What's in it |
|---|---|
| This page | The release, where it stands, how to use it |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva differs from the test on Windows 95 |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out |

## Sources and confidence

- **Sources:**
  - the test's files: its program and libraries, scanned with
    `reluva-tool windows-needs` and disassembled where it stopped, and
    its `readme.txt` and `legal.txt`;
  - the test run in Reluva, with `reluva-tool windows run`, and its own
    console log (`set logfile 2` in its settings).
- **Confidence:**
  - what it shows and does: seen, not traced;
  - why it needs the network, the counter and the memory: from the
    code, at the addresses on
    [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md);
  - the demo's error at its end: published (the readme) and from the
    code (the pak's bytes after the demo).
