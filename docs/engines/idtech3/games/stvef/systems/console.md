# Elite Force: the console

> **Status:** partial · **Code:** `src/engines/idtech3/client/console_drawer.cpp`, `client/console_state.cpp`, `client/play_page.cpp`, `client/sp_play_page.cpp`, `eliteforce/game_info.cpp` · **Checked against:** `stvoyHM.exe` 1.2's and 1.0's console drawing and `stvoy.exe` 1.2's and the Expansion's, read in their code; Reluva's unit test · **Confidence:** from the code unless marked

## Overview

Elite Force's engines draw the console, its notify lines and the chat
line as Quake III's and Jedi Outcast's do, with the same character grid
(`gfx/2d/charsgrid_med`), `console` shader and `white` shader. Most of
it is [Jedi Outcast's console](../../jk2/systems/console.md), which is
the fuller description; this page gives where Elite Force's differs.
Every value below was found in the programs' own code.

## How it works

- **The version** in the console's corner:

  | Program | Version | Where |
  |---|---|---|
  | `stvoyHM.exe` 1.2 | `ST:V HM v1.20` | 0x4c0804, drawn at 0x408866 |
  | `stvoyHM.exe` 1.0 | `ST:V HM v0.28` | |
  | `stvoy.exe` 1.2 | `ST:V EF v1.10` | 0x49384c, drawn at 0x405141 |
  | The Expansion's `stvoy.exe` | `ST:V EF v1.20` | |

  1.0's `stvoy.exe` is wrapped by its copy protection and can't be read.
- **Colours.** The line under the console, the version and the row of
  `^` shown when scrolled back are all yellow, (1, 1, 0) (0x4c9764).
- **No x adjustment.** Each x is the position in pixels as it stands:
  the routine scaling it adds nothing (0x408740), so the text starts at
  8, where Jedi Outcast's starts at 9 at 640 x 480.
- **The background fades** with how far it's open: whenever its
  fraction isn't 1, the `console` shader is drawn with colour (0, 0, 0, fraction x `conAlpha`)
  (0x4087a9). `conAlpha` is a kept setting, 1.6 by default; the
  shader's stage takes its alpha from that colour (`alphaGen vertex`).
  Half open, it's drawn at 0.8.
- **The width** of a printed line is always 78 characters, whatever the
  screen's width (`Con_CheckResize`, 0x40810d), with 420 lines kept. The
  line being typed shows the screen's width / 8 - 2 characters, set as
  the renderer starts (`stvoyHM.exe` 0x40d87d, `stvoy.exe` 0x408981).
- **The chat line** is in small characters (0x4086c2, 0x40acd0):
  `say:` or `say_team:` in white at x 8, then what's typed from the
  fifth (or eleventh) character's place, and the cursor (character 10,
  11 typing over). It shows 55 characters for `say`, 50 for `say_team`,
  and 30 for `messagemode3` and `messagemode4` (telling one player),
  which keep the `say:` prompt (0x407df0 on).
- **Notify lines and chat are drawn over the menus too:** the engine
  draws them after the menus' refresh (`stvoyHM.exe` 0x41231a,
  `stvoy.exe` 0x40a968), not only when no menu has the keys.
- **`con_notifytime`** is 5 seconds in Holomatch, 3 in single player.
  `scr_conspeed` is 3, as Jedi Outcast's.
- **The console key** (`` ` `` or `~`) opens and shuts it alone, in
  both engines; no Shift is needed.
- **Enter** in Holomatch puts `\` before a line typed without `\` or
  `/` out of a match, so it runs as a command (`stvoyHM.exe` 0x40b503);
  in a match such a line is said. Nothing is completed, as Jedi
  Outcast's console does. *(confirmed)*

Printing, wrapping, colours, scrolling back and the line being typed
are as Jedi Outcast's.

## In Reluva

`ConsoleStyle` holds what differs between the games:
`kEliteForceConsole` for Holomatch, `kEliteForceSpConsole` for single
player (only the notify time differs), and `kJediOutcastConsole`. The
versions are `GameInfo::consoleVersion` and `patchConsoleVersions`
(1.0's), `spPatchConsoleVersions` (1.1's program, as 1.2's patch
installs it) and `spExpansionConsoleVersion`. Reluva keeps the last
thousand lines, not 420.

1.0's single player has no version known, so it keeps Reluva's own
console (see [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:** `stvoyHM.exe` 1.2's console routines
  (0x408740, the drawing; 0x408590, the notify lines and chat; 0x4081e0;
  0x40810d, the resize; 0x4087a9, `conAlpha`), its typing widths
  (0x40d87d, 0x407df0 on) and its frame (0x41231a); 1.0's version
  string; `stvoy.exe` 1.2's version (0x49384c, 0x405141), field width
  (0x408981) and frame (0x40a968); the Expansion's version string. The
  GPL Jedi Outcast source as a guide to the routines' shape.
- **How it was checked:** a unit test (`idtech3.unit.input`,
  "console") lays out Elite Force's console a quarter open and its chat
  line, checking the fade, the colours, the places and the widths. Not
  yet seen in Reluva's window nor compared with the original's screens.
