# Evil Under the Sun: the menus and the options

> **Status:** done · **Code:** `src/engines/awe/game/scene_options.cpp`, `src/engines/awe/game/scene_page.cpp` (the sliders' thumbs), `src/engines/awe/games.h` (`OptionsLayout`), `src/engines/awe/euts/euts.cpp` · **Checked against:** the code (`euts.exe` against `motoe.exe`); the menus and the options screen drawn with `awe page-shot` · **Confidence:** from the code unless marked

## Overview

The menus are scenes, as in Orient Express: `menu <name>` (`0x424b80`)
opens `locations\menu.<name>\menu.<name>_01.ac3` and remembers where to
go back to. Their buttons are hotspots with rollover pictures. The save
and load screens are on [saves.md](saves.md); this page has the main and
in-game menus and the options screen.

## How it works

### The main menu

`menu.main_01`, with `eutstheme01.mp3`:

| Button | Runs |
|---|---|
| Play Game | `act`: the new game |
| Load Game | the load screen |
| Options | the options screen |
| Credits | the credits |
| Exit | the quit question |

Its rollovers have the condition `"null"`. Its other hotspots have the
condition `debug`, which is always false (`0x408b70`, as `demo`), so
players never reach them. One of them leads to `menu.main_02`, a
developer's gallery of 25 films.

### The in-game menu

`menu.ingame_01`, with `eutstheme01.mp3`: Resume (`previous scene`, the
Escape key), Save Game, Load Game, Options, and Main Menu
(`yesno quit 1`). Its rollovers have the condition `"0"`.

**Escape** on the main menu asks `yesno quit2 0`. Anywhere else out of
the menus it opens the in-game menu (`0x419f60`):
`fade out, topmenu hide, menu ingame, fade in`. In a menu, a hotspot with
the `VK_ESCAPE` key takes it first. While a conversation is on, Escape
and every other key after the developers' Ctrl lists do nothing
(0x419531 → 0x43e6b0: the talk on, or two more of its states, `+0x22c`
and `+0x2c0`, not traced). So a menu never ends the script that started
the talk, such as act 1's three stories after Poirot's challenge.

The yes/no question's kinds: 0 quits, 1 goes to the main menu, 2 saves
over a slot.

### The options screen

`menu.options_01` holds `PUZZ` `options` (factory `0x437f99`;
constructor `0x42d900`, set up `0x42d9c0`, vtable `0x483cb8`):

| Slot | Address | What |
|---|---|---|
| Update | `0x42dd70` | the dragged thumb |
| Draw | `0x42db70` | the ticks |
| Mouse up | `0x42dc40` | a slider let go |
| Verb | `0x42ddd0` | `action options<n>`, `ok`, `cancel` |
| Condition | `0x42dfc0` | always true |

It finds `check.jpg` and the three `slider.png` in the scene.

**The sliders** (music volume, effects volume, brightness) have values 0
to 10, the thumb at x = 692 + 23 × value. A dragged thumb follows the
mouse less 7, stepping on 11 pixels past a step. Let go:
- the music or effects volume becomes value × 0.1; effects plays
  `soundtest.wav`;
- brightness goes through the gamma ramp (`0x402040`).

All three wait for OK.

**The boxes** are ticked with `check.jpg` drawn at x 938, y 386, 446,
506, 566, 626 and 686. The labels are painted into the background
picture: the draw measures them in font 7 but doesn't draw them.
- Text Captions waits for OK. Off (`Captions`, `[0x491528]`, read at
  `0x42d764`), the dialogue box still shows while choosing, with the
  choices (`0x43e339`, `0x43e388`); only a spoken line is left out
  (`0x43e5a0`).
- 3D Shadows, Animated Effects, Fog, Haze and Clouds, Particle Effects
  and Anti-Aliasing change at once. Anti-Aliasing resets the device
  (`0x401cc0`).

**OK** keeps the volumes, the brightness and the captions. **Cancel**
puts back the volumes, the brightness and the five boxes. Both write the
settings. Escape is Cancel. Enter does nothing: OK's key is `VK_ENTER`,
which matches no key.

### The settings

As Orient Express's. They are read at start (`0x42d6a0`) and written on
OK, Cancel, and each save and load (`0x42d550`), under
`HKCU\Software\DreamCatcher\Agatha Christie\Agatha Christie - Evil Under the Sun\Settings`:

| Value | Default | What |
|---|---|---|
| Music, Sound | 7 | the volumes |
| Gamma | 5 | the brightness |
| Captions, Shadows, Water, Fog, Rain | 1 | the boxes; Water is Animated Effects, Rain is Particle Effects |
| AntiAlias | 0 | 4× if the card has it, else 2× |
| Slot | | written, never read |

**Animated Effects** is the one that differs from Orient Express's. Off,
it stops a video (not a `MOVI`) whose BNKX `effect` is set, as in
Orient Express, and also one whose common field `b68` is set (`0x406694`).
That is 56 videos in 31 scenes: bushes, grass, the pub's sign.

## In Reluva

- The menus and their keys are the shared code, unchanged.
- `GameFlow::keysWaitForTalk`: no game keys during a conversation, as
  in Orient Express (`motoe.exe` 0x416654). Off for And Then There Were
  None, which has `keysWhenIdle` instead
  ([../../attwn/systems/saves.md](../../attwn/systems/saves.md#the-menus)).
- `OptionsLayout` gives this game's screen:
  - `thumbLeft` 692;
  - `thumb` `slider.png`;
  - `tick` `check.jpg` at `boxLabels` 938 and `boxRows`;
  - `labels` false;
  - `freezeB68`, for Animated Effects.
- Reluva keeps the settings in its own folder, as for the other games.

## Sources and checks

- **Reported:** Escape during act 1's first conversation skipped the three
  stories after it in Reluva, and opened the in-game menu behind the
  box; in the original it does nothing.

- **Code read:** `euts.exe` at the addresses above, against `motoe.exe`.
- **Data:** the menu scenes, read with `awe ac2-dump`; the videos with
  `b68` counted over all 355 scenes.
- **Pictures:** drawn with `awe page-shot`: the main and in-game menus,
  and the options screen with its thumbs at 7, 7 and 5 and its ticks in
  the boxes.

## Open questions

None.
