# LEGO Alpha Team: options

> **Status:** done · **Checked against:** the original running in Reluva, each option set by hand · **Confidence:** confirmed unless marked

## Overview

The Options screen from the main menu: screen resolution, brightness and
gamma, the music, voice-over and sound effects volumes, mouse sensitivity
and the advanced options.

## How it works

- Done: the game's options (the Options screen from the main menu),
  checked one by one:
  - Screen resolution: the game changes the display mode itself
    (`SetDisplayMode`); ours draws at the new size (800x600 and
    1024x768x32 checked), and the frames shown follow it. The choice is
    kept in `Game.txt` as `Width`, `Height` and `BPP` (all players
    share it), so a run can start at it: `Width  1024`, `Height  768`,
    `BPP  32` there, and the route's points scaled by 1.6.
    The game sets that mode at its start.
  - The resolutions it offers are the modes DirectDraw lists *(inferred)*:
    the six it lists by default, 640x480 to 1024x768 at 16 and 32 bits,
    are the six the screen offers. It reads a key of its own from
    `Config.txt`, `AllVideoModes` ([camera.md](camera.md)), whose
    meaning isn't known: it may be what lets the screen list more.
  - Screen brightness and gamma: the game sets the display's gamma ramp
    through `IDirectDrawGammaControl`, asked of the primary surface.
    Reluva offers that interface and applies the ramp to each frame
    shown (brightness 50% to 60% lifts the dark parts by about 25
    levels), and `GetCaps` reports `DDCAPS2_PRIMARYGAMMA`.
  - Music, voice-over and sound effects volumes: the game sets its
    sources' gains (`IA3dSource::SetGain`), which ours applies.
  - Mouse sensitivity and the advanced options (textures, lightmaps,
    backdrop, environment animation, shadows) are the game's own
    business: nothing of ours is involved.

## In Reluva

Reluva runs the game's own code, unchanged, in the x86 interpreter ([running.md](running.md)); the options are the game's own. Reluva's stand-ins carry them
out: the display mode and the gamma ramp in its DirectDraw
(`src/emulation/x86/directx/`), the gains in its A3D
(`src/emulation/x86/a3d.cpp`). Gamma and brightness applied to each
frame, and the display modes, are in
[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md).

More resolutions: the game's **Screen Resolutions** setting in Reluva
(`display_modes`), set to *More, to the Desktop's*, has DirectDraw list
the sizes of later monitors too, widescreen among them, up to the
desktop's own ([display modes](../../../../../common/x86/windows.md#display-modes)).
`at-run -moremodes` does the same, to 1920x1200 or to the size given with
`-desktop WIDTHxHEIGHT`.

The mode `Game.txt` keeps is offered with the others, whatever the
setting and the desktop (`GameProcess::load`), if it's 640x480 to
4096x4096 at 16 or 32 bits. DirectDraw refuses a mode it doesn't list,
so without it, one chosen from more would be refused at the game's
start once the setting was turned off or the window was on a smaller
screen. A mode outside those bounds, typed into `Game.txt`, is still
refused; what the game does then hasn't been tried.

The machine the program is told of: the engine's **Processor**,
**Processor Clock (MHz)**, **Windows Version**, **Memory**, **Graphics Card** and **Card's Video Filter** settings
(`cpu`, `cpu_mhz`, `windows_version`, `memory`, `graphics_card`, `card_video_filter`, `voodoo_device` and `sound_card`), for all its games,
which are this one: a
[processor profile](../../../../../common/x86/cpu-profiles.md), the
clock in whole MHz, 1 to 4000, a
[release of Windows](../../../../../common/x86/windows.md#windows-versions),
a [graphics card](../../../../../common/x86/directx.md#the-card) for its Direct3D, with its video filter, a [sound card](../../../../../common/x86/dsound.md#the-card) for its DirectSound and a [memory](../../../../../common/x86/windows.md#memory-under-a-profile),
with which the process has 2 GB rather than its usual 1 GB.
Unset, it's told Reluva's usual: a processor of no profile at 1000 MHz,
Windows XP's numbers and 256 MB. `GameProcess` gives them to the process as it's
made, before anything loads. Its `RDTSC` counts by the process's clock,
so the clock is what `DDCaps::CalcProcSpeed` measures
([camera.md](camera.md#how-it-works)), and below its 250 and 350 million
cycles a second it would recommend less detail *(inferred)*. `at-run
-cpu <id> -mhz <n> -windows <id> -ram <id>` does the same, and `at-sweep` gives
them to each mission's run.

Not tried in the game:

- whether the Options screen lists all the modes more offers;
- how it lays out its screens and its view at sizes it wasn't made for;
- how it plays under any processor, clock or release of Windows but
  Reluva's usual.

## Sources and checks

- **How it was checked:** each option set in the game in Reluva, one by
  one (above). The modes DirectDraw lists with more, and their sizes the
  same through each library, are checked by `common.unit.display_modes`,
  and the mode `Game.txt` keeps offered with them by
  `netimmerse.unit.game_process`; the game with them hasn't been run.
  The machine's settings read back are checked by
  `common.unit.hosted_machine`, and the process told of them by
  `netimmerse.unit.game_process`; the game under them hasn't been run.
