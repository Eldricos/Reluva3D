# Jedi Outcast: the console

> **Status:** done · **Code:** `src/engines/idtech3/client/console_drawer.cpp`, `client/console_state.cpp`, `client/play_page.cpp`, `client/sp_play_page.cpp` · **Checked against:** `jk2mp.exe` 1.02a's console drawing, read in its code; `jk2sp.exe` 1.02a's toggle and version; Reluva's screens · **Confidence:** from the code unless marked

## Overview

The engine's console, its notify lines and the chat line being typed are
drawn by `jk2mp.exe` itself, not by the game's code: with its own
character grid (`gfx/2d/charsgrid_med`), its `console` shader (the
scrolling stars and the title, in `shaders/gfx.shader`) and the `white`
shader. The GPL Jedi Outcast multiplayer source's `cl_console.cpp`,
`cl_scrn.cpp` and `cl_keys.cpp` were read as a guide to the routines'
shape; every size and colour below was found in 1.02a's code.

## How it works

Positions are in the screen's own pixels unless they're said to be in
the 640 x 480 screen the 2D pictures are drawn in.

- **Small characters** (0x40ef40) are 8 by 16 pixels whatever the
  screen's size: the pixel position is scaled by 640 / width and
  480 / height into the 640 x 480 screen (0x81d828, 0x81d82c). The grid
  is 16 by 16 cells of 1/16 of the texture each, a character's code its
  row (high four bits) and column; only each cell's left half (0.03125
  across, 0x4e4390) is drawn. Spaces aren't drawn.
- **Big characters** (the chat line) are 16 by 16 in the 640 x 480 screen,
  from the same half cells, each with a black shadow 2 down and right.
- **Colours** follow `^0`–`^7` (black, red, green, yellow, blue, cyan,
  magenta, white; any other character after `^` but `^` itself picks by
  its low three bits), from white at the start of each print
  (`CL_ConsolePrint`, 0x406040, 0x4060ac); the colour goes on past a
  line's end to the print's next line, and a line wrapped keeps it too.
- **The width** is the screen's width / 8 - 2 characters. A printed line
  wraps where a word (counted from each character to the next space, at
  most a line's width) would reach the edge, or at the edge itself.
  Because the count starts again at each character, the rest of a cut
  word that no longer fits moves down as well.
- **Each x** is the original's 640 / width added to the position in
  pixels, then rounded down: at 640 x 480 the text starts at 9.

The console (0x406400, `Con_DrawSolidConsole` in the GPL source) slides
at `scr_conspeed` (3) screens a second to half the screen open, or shut.
Open to a fraction *f*:

- the `console` shader over the 640 x 480 screen from the top down to
  *f* x 480 - 2 (nothing if that's under 1);
- a 2-high line under it in (0.509, 0.609, 0.847) (0x406477), the
  `white` shader;
- the version, `JK2MP: v1.02a` (0x4ef690), in the line's colour, ending
  at the screen's right edge, 24 pixels above the console's foot
  (*f* x height pixels);
- the lines printed, the newest 48 pixels above the foot and the rest
  above it, 16 apart; scrolled back, a row of red `^` every four
  characters takes the newest line's place;
- while it has the keys, `]` and the line being typed 32 pixels above
  the foot, as many characters of it shown from its scroll as the
  screen's width over 8, less 2 (98 at 800 x 600; set as the renderer
  starts, jk2sp.exe 0x4093f0, jk2mp.exe 0x40c366; 78 only before),
  *(confirmed)*, and the cursor
  (character 10, or 11 while typing over; blinking every 256 ms).

**Scrolling back** (0x4067f0 on, from `Console_Key`, 0x408d6c on) is by
the lines as wrapped: Page Up two back (no further than the oldest
kept), Page Down two on, Ctrl+Home to the oldest, Ctrl+End to the
newest. A line printed moves the view along only when it's at the
newest (`Con_Linefeed`, 0x405fe4), so scrolled back it stays on the
lines it shows; opening the console and Enter leave it where it is.
`clear` empties it and goes to the newest (0x405bd0).

**The line being typed** (1.02a's `Field_KeyDownEvent` 0x408710 and
`Field_CharEvent` 0x408840, the older Quake III ones) keeps a scroll,
the first character shown, moved a character at a time: on one as a
character typed or Right takes the cursor past the shown width, back
one as Left or Backspace takes it before the scroll. Home and End move
only the cursor; Ctrl+A goes to the start (scroll 0), Ctrl+E to the end
(scroll the length less the width); Ctrl+C clears the line, Ctrl+V and
Shift+Insert paste, Insert flips typing over. These control letters
come as characters (^A, ^E, ^C, ^V; Backspace as ^H), as Windows sends
them. Pasting (`Field_Paste`, 0x4086c0) takes the clipboard's text in
the Windows code page (`CF_TEXT`, 0x442550) to its first `\n`, `\r` or
`\b` (0x08), leading ones skipped (`strtok`), and types each byte as a
character: one past ASCII is a negative `char` there, under 32, so it's
dropped, and a control letter does as its key. `jk2sp.exe` has the
same. As it's drawn
(`Field_Draw`, 0x4084c0), its end counted as a character, all of it is
shown if it fits; else from the scroll, which is pulled back, and kept,
where the line ends before the shown width does. At most 255 characters.
History brings back a line as it was left, its cursor and scroll too.
The chat line is the same field, 30 characters wide (25 for team chat).

Shut, during a match:

- **notify lines:** the last four lines printed within `con_notifytime`
  (3) seconds, from the top of the screen, 16 apart;
- **the chat line** below them: `say:` (or `say_team:`) in big
  characters at x 8, then what's typed from the fifth (or eleventh)
  character's place, at most 30 (or 25) characters shown, and its
  cursor.

Neither is drawn while a menu has the keys (the game's menus, or the
client game's own).

### The console key

Multiplayer's engine opens the console only with Shift held: the
console key alone, while the console is shut, does what it's bound to
instead (1.02a, `~` or `` ` ``, 0x4099dc). While it's open the key alone
shuts it. 1.03 and 1.04 have the key under Escape as `CONSOLE`, whatever
character it gives (scan code 0x29), opening the console the same way,
but alone it does nothing: it's never bound or sent to the menus
(0x409cc2, 0x409cd2; [syscalls.md](syscalls.md), Patches). Typing,
`` ` `` and `~` are never typed into the line (0x409a00).

### Enter

Multiplayer's console (jk2mp.exe 0x408e3f on) makes the line typed into
a command or chat as Enter is pressed, then keeps it in the history as
it was made:

- **Out of a match** (the client's state isn't active: the menus, a
  level loading), a line without `\` or `/` first gets `\` put before
  it, so it's always a command. *(confirmed)*
- **In a match**, the line's first word, less a `\` or `/`, is matched
  against every command and setting by its start, ignoring case
  (0x408960; commands 0x427aa0, then settings 0x42a840, each name
  through 0x408ad0). One match: the line becomes `\`, the name, and
  the rest of the line as typed (a space after the name if it's alone).
  More: `\` and as much as they all start with, the rest after it; that
  line is printed after `]`, then each name, four spaces in (0x408b80).
  None: the line stays as it is. *(confirmed)*
- The line is printed after `]` (0x408e97); one starting `\` or `/`
  runs as a command, without it; anything else is said
  (`cmd say <line>`, 0x408ebe). *(confirmed)*

So `use_sentry` typed in a match runs the command, `devmap ffa_bespin`
typed in the menus loads the level, and `hello` in a match is said. A
word that starts several names runs what they share (`use_s` runs
`use_se`, an unknown command). The engine's own commands are the ones
its `cmdlist` gives (180 in 1.02a), with its renderer's (`screenshot`,
`r_we`, `imagelist`... added 0x47f77c on) and the client game's; a
name added twice is the first's (`Cmd_AddCommand: %s already defined`).
Elite Force's engine puts the `\` before a line out of a match the same
way (stvoyHM.exe 0x40b503) but completes nothing
([../../stvef/systems/console.md](../../stvef/systems/console.md)).

### Generic commands

Twenty of the engine's commands do nothing themselves but mark the
player's next command with their number, the command's byte 0x17, for
the server game (each handler sets 0x8f0184 and 0x8f0188, as use_sentry's
at 0x406b10; the command taken once at 0x4076de): `sv_saberswitch` 1,
`engage_duel` 2, `force_heal` 3, `force_speed` 4, `force_throw` 5,
`force_pull` 6, `force_distract` 7, `force_rage` 8, `force_protect` 9,
`force_absorb` 10, `force_healother` 11, `force_forcepowerother` 12,
`force_seeing` 13, `use_seeker` 14, `use_field` 15, `use_bacta` 16,
`use_electrobinoculars` 17, `zoom` 18, `use_sentry` 19,
`saberAttackCycle` 20 (added 0x408343 to 0x40847f). 1.04's numbers are
the same (use_sentry's handler at 0x406ff0). *(confirmed)* The default
config binds some (`KP_5 use_sentry`, `b use_bacta`). Sent to the server
game instead, as `unknown cmd use_sentry` shows, they do nothing.

### Single player

`jk2sp.exe` draws its console the same way, with the same character
grid and shaders, its version `JK2: v1.02a` (0x4d56b4). Its default
config binds `` ` `` and `~` to `toggleconsole` (0x405200), which flips
the console's key catcher, clears the line typed and the notify lines;
the game isn't paused under it. Every line typed is a command, a
leading `/` or `\` left out.

### A setting's name typed

In both engines (`Cvar_Command`, jk2sp.exe 0x4167c0, jk2mp.exe's print
at 0x42aef0), after the engine's own commands and before the menus' and
the game's, a line starting with a setting's name shows it alone:
`"name" is:"value^7" default:"default^7"`, then `latched: "value"` when
one waits for the next level. With an argument it's set to the first
argument (the rest left out), or with `!` first toggled: 1 if it was 0,
else 0. Setting refuses a read-only setting ("is read only.") and an
Init one ("is write protected."), and says a latched one "will be
changed upon restarting." *(confirmed)*. Single player's `version` is
`JK2: v1.02a win-x86 Mar  4 2002` (read only, server info, 0x415826;
1.03's program `JK2: v1.03 win-x86 May  3 2002`).

## In Reluva

`ConsoleState` keeps what both Play pages share: the lines printed (the
last thousand, each print stream keeping its unfinished line), the
notify lines (the last four), the line being typed with its history and
how far it's dropped down. `consolePictures` lays the console out as the 640 x 480 pictures above,
and the Play page draws them after everything else in the frame, so a
screenshot keeps them as the original's do. `ConsoleStyle` holds what
Elite Force's draws differently
([../../stvef/systems/console.md](../../stvef/systems/console.md)).

The single-player Play page has the console too: what the game, the
client game and the menus print, and Reluva's own messages (a save,
a load, a command's error); the console key opens it over the game or
the menus, Esc or the key shuts it, and each line typed runs as the
page's commands do (`map`, `save`, `load`, `echo`, `clear`... and the
game's own). Drawn as jk2sp.exe's for Jedi Outcast
(`GameInfo::spConsoleVersion`), as stvoy.exe's for Elite Force. Seen
running in Reluva's window: dropped down over the main menu and over
`kejim_post`, where `god` gets the game's answer.

Lines are kept as printed and wrapped as they're drawn; a line carried
past a print's newline starts with its colour, and one continued from
an earlier print goes back to white, so they're drawn in the original's
colours. Scrolling counts the rows each line wraps to at the console's
width.

The multiplayer Play page opens the console with Shift and the console
key, as above, over the in-game menu too; Elite Force's opens it with
the key alone, as its engine does. The Menu page has the same console
(`PageContext::console`, one for both pages, as the original has one)
over the menus: each line is a command there, run as the menus' own are
(`map`, `devmap`, `connect`, `demo`, `quit`...), with settings, `bind`
and `clear`; anything else is an `Unknown command`, as the original
says with no server to pass it to (0x40a7a6).

Enter makes the line as above (`jk2::completeCommand`, with the engine's
names in `jk2::engineCommands`). The generic commands set the next
command's `genericCommand` (`jk2::genericCommand`), sent once.

Pasting reads the system's clipboard (`System::clipboardText`) as
above.

Differences: a ^V in the clipboard's text is dropped; the original's
paste would paste again within itself, without end.

## Sources and checks

- **Where the facts come from:** `jk2mp.exe` 1.02a: the console routine at
  0x406400 (the background, the line's colour, the version and the rows'
  places), the small character routine at 0x40ef40 (its sizes and the
  half cells), the version string at 0x4ef690, the printing
  (0x406040), the line feed (0x405fe4), the scrolling (0x4067f0 to
  0x40686a) and its keys (0x408d6c on), `clear` (0x405bd0), the typing
  field's keys, characters and drawing (0x408710, 0x408840, 0x4084c0);
  the shaders and the grid from `assets0.pk3`. The GPL Jedi Outcast
  multiplayer source as a guide to the routines, *(published)* for the
  big characters and the chat line's widths, which weren't traced in
  1.02a's code.
- **How it was checked:** a unit test (`idtech3.unit.input`, "console")
  lays out the console half open and shut and checks the places, sizes,
  colours and the grid's cells, and the wrapping; another ("console
  state") the scrolling by wrapped rows and its keys, the colours carried
  and reset, the field's scroll, Ctrl+A and typing over; in the Play page the
  console, notify lines and chat line were seen drawn this way and kept
  in screenshots (November 2026). Not yet compared with the original's
  screens. Another ("console completion") checks the generic commands'
  numbers and the completion's three cases. In Reluva's window (December
  2026): the console dropped over the main menu and the in-game menu,
  `devmap ffa_bespin` typed there without `/` loading the level, and
  `use_sentry` typed in the match after `give all` putting a sentry
  down (its `startup.wav` heard, the gun seen).
