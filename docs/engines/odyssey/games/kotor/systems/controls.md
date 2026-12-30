# Knights of the Old Republic: the controls

> **Status:** partial · **Code:** `src/engines/odyssey/kotor/controls.h` · **Checked against:** `keymap.2da`, `bindablekeys.2da` and `dialog.tlk` of the 1.0 release, and `swkotor.exe` read as a file · **Confidence:** confirmed in the game's files unless marked

## Overview

The game's actions and their default keys are rows of `keymap.2da`; the
names of the keys it can give them are rows of `bindablekeys.2da`. A key
the player changes in Options → Controls is kept in `swkotor.ini`'s
`[Keymapping]` section, one line an action. Reluva reads and writes that
section, and will keep it in step with the launcher's Game Controls.

## How it works

### keymap.2da

84 rows. Each row is an action:

| Column | What it holds |
|---|---|
| `disabled` | 1: the action isn't used (the four arrows' moves, the F1 to F6 menus, the action menu's keys) |
| `actionstrref`, `descstrref` | `dialog.tlk`'s label and description for it |
| `language0` | its default key, as a key code (below) |
| `character` | the key's name, for people: `Q`, `CAPTLOCK`, `LeftCTRL` |
| `page`, `sortpos` | the controls menu's page (0 movement, 1 the game, 2 the mini-games) and its place there |
| `name` | its name in the program: `SelectPrev`, `Freelook` |
| `remappable` | 1: the menu lets the player change it |
| `forcedisplay` | 1 for Escape's and Pause's actions, shown though not remappable *(inferred)* |
| `icpc`, `icminigame`, `icpcgui`, `icdialog`, `icfreelook`, `icmovie` | where it works: in play, in a mini-game, in a menu, in a conversation, in free look, in a film |
| `repeatable`, `repeatwait`, `repeatrate` | whether a key held repeats it, after how long and how often, in milliseconds *(inferred)* |

The rows are `action200` to `action264`, then seven pairs `action280a` and
`action280b` to `action286a` and `action286b`: each pair an axis, such as
forward and back. 44 rows are remappable and not disabled.

### Key codes

A key code is a key's row in `bindablekeys.2da` plus 6: `KEYBOARD_RETURN`
(row 0) is 6, `KEYBOARD_Q` (row 61) is 67, `KEYBOARD_PAUSE` (row 84) is
90 *(inferred: every default in `keymap.2da` is so, its key named in its
`character` column)*. What 0 to 5 are isn't known; the mouse's buttons,
perhaps *(guessed)*. `bindablekeys.2da` names each key in `dialog.tlk`
and marks which may be bound: Enter, the arrows, Shift, Escape and Pause
may not.

### [Keymapping]

As it starts (0x5eba80), the program goes over rows 200 to 264
(0x5ebb65, 0x5ebfb0), then 280 to 286 with A and B (0x5ebfbc, 0x5ec4da).
For each row not disabled it reads `[Keymapping]`'s `Action<number>`, or
`Action<number>A` and `B` for a pair (0x5ebd2a, 0x74628c, 0x73fbf8), as a
number (0x5e2200), and gives the action that key. With none, it takes the
row's `language0` and writes it there (0x5ebf31 to 0x5ebf88, `%d` at
0x7356e8). So after the game's first start the section holds every key.
The ini is read and written by the program's own code (0x5e72e0,
0x5e7720), not Windows'.

An ini key whose code is already taken is left out (0x5ebe86); by what
it's taken isn't traced, as the defaults give some keys to two actions
(Q to Select Previous and to Previous Menu).

## In Reluva

- `controlTable()` lists the 44 actions with Reluva's names for the
  launcher, their labels from `dialog.tlk` in Title Case, and where they
  work: `play` (`icpc`), `minigame`, or `menus` for the two that work only
  in a menu. The game-files test's `menus` step checks it against
  `keymap.2da`.
- `controlKeys()` reads the keys as the program does: `[Keymapping]`'s,
  else the table's.
- `withIniValue()` sets one ini line, keeping every other byte, and
  `ControlsBindingAdapter` gives the launcher the actions' keys and sets
  them: one key an action, written only while the file is as read. How
  the program itself rewrites the file isn't traced; Reluva's way is its
  own.
- **The launcher's Game Controls:** *Synced*, decided here, as the game's
  menu and `[Keymapping]` hold one key an action that the launcher can
  name, but three: Print Screen, Caps Lock and Pause. Free Look's Caps
  Lock shows as no key in Game Controls, and can't be given back from
  there; an action can't be given a mouse button or a controller's from
  Game Controls while synced. Play reads its keys from `swkotor.ini`, as
  [the Key Mapping screen](#the-key-mapping-screen) keeps them, not from
  Game Controls, so Game Controls
  stays off until it does, and the engine says it hasn't been reviewed.

### The Key Mapping screen

Gameplay's Key Mapping opens `optkeymapping`: the actions of one page
at a time in `LST_EventList`, each row its label, a colon and its key's
name (the layout's prototype row reads `Forward: W`); Movement, Game and
Mini Games choose the page (`keymap.2da`'s `filter` 0 to 2, in its
`sortpos` order); Default, Cancel and OK. A row chosen opens
`optkeyentry`, the box that takes the next key pressed. Its title,
action, description and the action's key are set by the program; the
strings it has for them are 48142 "Key Mapping", 48015 "Key", 48144
"None Set" (used at 0x6e748b), 48145 "Invalid Key" and 48146 "Key
already used".

- `KeyMapping` (`game/key_mapping.h`) is the screen. A row chosen awaits
  a key; a key `bindablekeys.2da` doesn't mark bindable is refused with
  "Invalid Key", and one already held by an action of the same context
  with "Key already used"; Escape or the box's Cancel leaves the key as
  it was. OK keeps the screen's keys, Cancel or Escape the ones there
  were, Default sets the table's. `withControlKeys()` writes the
  changed ones into `[Keymapping]` as the Options menu closes, with the
  options.
- `eventKey()` gives Reluva's key events the game's codes; Caps Lock,
  Print Screen and Pause have none, as Reluva's events don't name them.
- **What's guessed:** which keys are refused and when, the box's texts
  in its labels, Escape, and the screen centred as a 640 x 480 one.

## Sources and checks

- **Where the facts come from:** the 1.0 release's `keymap.2da`,
  `bindablekeys.2da` and `dialog.tlk`, and `swkotor.exe` read as a file
  at the addresses above.
- **How it was checked:** the table against `keymap.2da` in the
  game-files test; the ini's reading and writing and the adapter in
  `odyssey.unit.menus`, with Reluva's key events' codes and the keys'
  writing; the screen and its box drawn with `reluva-tool odyssey
  mainmenu ... options click:...` and looked at. Not yet checked against the game's own
  `[Keymapping]` after changing a key in its menu.

## Open questions

- What the Key Mapping box says, and when the program refuses a key.
- What the codes 0 to 5 are, and whether the menu takes a mouse button.
- What makes an ini key's code taken, so that it's left out.
- Whether the game finds `[Keymapping]`'s keys with their case as
  written; it writes them as `Action204` and `Action280A`.
