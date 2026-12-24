# StarCraft: controls

> **Status:** done · **Code:** `src/engines/starcraft/host/controls.cpp` · **Checked against:** English 1.05 and 1.00 · **Confidence:** confirmed

## Overview

The game has no screen to change its keys. Reluva lists them in the
launcher's *Game Controls*, where each can be moved to another key, a mouse
button or a controller, which the game never supported.

## How it works

The keys are the game's own, by the *Keyboard Shortcuts* page of its
`Readme.hlp`, and by the texts of its help screen (`rez\help_txt.tbl`) and
tips (`rez\tips.tbl`).

| Heading | What's in it |
|---|---|
| Pointer | The pointer, selecting (left button), orders (right button), Escape; Shift to queue orders, Ctrl to select all of a kind, Alt for a unit's group |
| Map | The arrows, Space, Ctrl+C, Tab and Shift+Tab, and the places kept with Shift+F2 to F4 |
| Commands | A letter each: what it does depends on what's selected. Every letter but X has a command, by `rez\stat_txt.tbl`. Move, Stop, Attack, Patrol and Hold Position are named, as nearly every unit has them |
| Groups | 1 to 0, and Ctrl with each to assign it |
| Game | The menus, speed, music, sounds, messages and leaving |

`=` and `-` change the speed; Shift with `=`, and the keypad's, don't.
*(confirmed)*

### When a key is a command

A letter is also typed: in a name, a message, or a menu, where it picks an
entry. The program says which it is in three places: *(confirmed)*

| What | 1.05 | 1.00 |
|---|---|---|
| A mission is on (4 bytes, not 0) | `0x650cdc` | `0x633ebc` |
| How many of its windows are open (a byte) | `0x65017c` | `0x633364` |
| To whom a message is being typed (a byte; 0 when none is) | `0x69f7f0` | `0x67fed8` |

They were found by comparing the program's memory in a menu, a briefing, a
mission, its menu, its save screen and a message, and after leaving; and by
the code that writes them.

## In Reluva

- **A control as the game has it** isn't touched: its key goes to the game
  as it is.
- **A control bound to something else** presses the game's own key for as
  long as that's held, for 60 ms at least. The modifiers the game sees with
  it are the control's: `Ctrl+G` bound to Attack doesn't give Ctrl+A. Shift
  held with a letter stays, as it queues the order.
- **A key a control was moved from** does nothing, unless another control
  has it.
- **Only in play:** in a menu, or while something is typed, keys and mouse
  buttons are the game's as they are. A controller moves the pointer,
  clicks and presses Escape everywhere. In a release it doesn't know,
  `GameProcess::takesCommands` never says it's in play, so only that works.
- **A controller**, unless bound otherwise: the left stick moves the
  pointer and the right one scrolls; A selects, B gives an order, X attacks
  and Y is Escape; the shoulders are Shift and Ctrl; the pad picks groups 1
  to 4; Start opens the menu and Back goes to the last message.

## Sources and checks

- **How it was checked:** `starcraft.unit.controls`; and with
  `reluva-tool starcraft play -set binding.groups.assign1=key:Z` and others,
  in 1.05: a group assigned and picked, the map scrolled and the menu opened
  by other keys, and the old ones dead; in both releases, the menu opened
  by another key, and the letters moved still typed in the save screen.

## Open questions

- A real controller: not tried.
- With the box that tells of a victory up, `GameProcess::takesCommands`
  still says it's in play, so a moved key is a command there and not the
  box's. Which count says that box is open isn't known.
