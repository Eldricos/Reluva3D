# Game++: controls

> **Status:** partial · **Code:** `src/engines/gamepp/native_game.cpp`, `src/engines/gamepp/controls.cpp`, `src/engines/gamepp/play_page.cpp`, `src/engines/gamepp/formats/keyboard.cpp` · **Checked on:** Force Commander 1.0 (US), its first tutorial · **Confidence:** from the code

How the mouse and the keys reach the scripts, which decide what they do.

## Overview

The program gives each movement, button and key to the scripts as an
event ([scripts.md](scripts.md#what-an-event-is-given)). The camera, the
orders and the menus are all scripts that answer those.

Which key does what is in a text file of the install,
`Resource/forcecommand/Focom Translation/keyboard.txt`: a line for each of
51 actions, with its number, a tab, and a key's name in angle brackets.

## How it works

**The mouse** is read from DirectInput, in counts of its own. The program
keeps their sum from 0 to 800 across, and from 0 to 600 down; a count is
four points of the flat stages, which are 3200 by 2400 (0x6794f0,
0x6797a0). Its event has (0x59cb40, 0x59cde0):

| Value | Type | What |
|---|---|---|
| 10 | Bool | Whether it moved, rather than a button |
| 20 | Point | Where it is |
| 25 | Size | How far it was pushed past an edge, in points |
| 30 | Size | How far it moved, in counts, whether or not it could |
| 35 | Int | How far the wheel was turned |
| 40, 45, 50 | Int | The left, middle and right button: 0 up, 1 pressed, 2 held, 3 let go |

So the camera turns for as long as the mouse is moved with the right
button held, and the pointer's place doesn't matter to it.

**The keys** give an event when pressed and when let go, and none while
they repeat. The scripts turn a key into an action (`0x398/a`): the first
of the list with that key, or -1 (0x6be420). Names are looked up in a
table of 94 keys (0x83f468). Two have the name `Dot`, the full stop and the
keypad's, and the last of a name counts.

**Keys asked for by themselves.** The scripts don't look up all the actions
that the list has. The four postures (F1 to F4), stop, patrol, unload and
deploy (F5 to F8), the command center and the airfield (Home and End),
destroying what's selected (Delete), going to who spoke last (Space), the
panel (Tab) and the pause menu (Esc) are asked for by Windows' number, so a
change of the list doesn't change them.

**With Ctrl,** a group's key makes the group, the keys that turn the camera
move it sideways, and the default angle's key keeps the angle there is.

**Turned off.** Scripts stop the mouse (`0x39d/a`) and the keyboard
(`0x398/32`) while a mission shows something. Characters typed still come
(0x679fa0).

## In Reluva

`NativeGame` makes the events and keeps the pointer's place. In the window
the pointer is the system's own, until the right button is held: then the
window holds the mouse, for it to turn the camera without an end.

Each action, mouse button and push of the pointer is in the launcher's Game
Controls (`controlActions`). `Controls` finds which are held, by whatever
they're bound to, and gives the game the key that it knows each by: the
list's, or the one the scripts ask for. A key that isn't bound to its action
any more isn't given at all. Left as they are, all the keys are those of the
game but one: F11, which selects the units against aircraft, is the
launcher's own, so P does that.

The commands that change a key for an action (`0x398/f`, `0x398/14`,
`0x398/19`) aren't done; no script uses them.

## Sources and checks

- The program's own code, at the addresses above, and the scripts that use
  the values. The mouse's range is from the running program's memory.
- The first tutorial's eighteen lessons about the camera were played in
  Reluva, by its keys and then by the mouse with one and both buttons. Each
  was taken as done by the tutorial's own script.
- `gamepp.unit.input` has the list, the mouse's event, the actions, both
  turned off, and the launcher's bindings: keys, a chord, the wheel and a
  controller.
- No controller has been tried by hand.

## Open questions

- **How the camera's movement compares with the original's** hasn't been
  measured with the same keys held in both.
