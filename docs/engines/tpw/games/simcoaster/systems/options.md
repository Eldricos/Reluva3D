# SimCoaster: options

> **Status:** partial · **Code:** `src/engines/tpw/options.cpp`, `src/engines/tpw/ui/info_windows.cpp` · **Checked against:** the settings, the string tables, and the second recording · **Confidence:** guessed unless marked

## Overview

"Options" in the game's menu (`UITEXT` 770) opens the Options window
(783), its three tabs Graphics, Sound and Game (784 to 786; "Show
graphics options" and the others, `UIHELPTEXT` 72 to 74). The first
recording opens none of it; the second opens its Graphics and Game tabs
(`ch002` 0:23, `ch006` 3:16, `ch011` 15:04). Its strings give its
settings, and the second recording which of them it shows:

| Tab | Settings |
|---|---|
| Graphics | Rendering: hardware 3D card or software, the video card (787 to 792); Resolution, 512 × 384 to 1600 × 1200 (793 to 799); Graphics Quality, Low, Medium, High (800 to 803) |
| Sound | Sound Effects, Speech, Music, each a Volume (804 to 810); Audio Quality (807, 811) |
| Game | General (812): Advisor, Tooltips, Confirmations, Animate Menus (813 to 816), Show Tip of the Day (68) *(confirmed)*; Game Speed (818); Camera Rotation, Smooth or 90 degree steps (820 to 822); Camera Scrolling, Use Right Mouse Button or Use Push Scroll (823 to 825). "Auto-rotate view when building" (817) and "Right Mouse Button Cancels" (819) aren't shown *(confirmed)* |

The window, at 640 × 480 as the second recording shows it: titled
"Options", its close button at its top right; the three tabs across its
top (155, 52), 88 wide; under them a page, each tab's settings in
framed groups two columns wide, each group's name in a box over its
frame's top left corner. A tick box (`checkbox`: empty, or ticked) by
each setting; a slider in its panel (`slideboxh`), − and + at its ends,
its knob (`!slider`), its value in the black box under it ("101 %",
"1024 x 768", "High"); the tick and the cross at the bottom right.
Graphics: Rendering and Video card over Resolution and Graphics
Quality; Game: General over Game speed, Camera Rotation over Camera
Scrolling *(confirmed)*. The Sound tab isn't shown: Reluva lays out its
Sound Effects, Speech, Music and Audio Quality as Graphics' four
*(guessed)*.

## How it works

`Config.sam` picks a default config by the computer's speed, memory and
video memory (`Config[n]`, "auto-config"), each with its
`DefaultResolution`, `DefaultGameSpeed` ("Percentage game speed at
start": 50, 70 and up), `PlayMusic` and which of `Low.sam`, `Med.sam`
and `Hi.sam` to use; without a match, `Defaults.DefaultConfig`, 1, whose
speed is 70 *(confirmed)*. `sound.sam` gives the sounds' levels
(`DefaultVolume.SFX`, `SPEECH`, `MUSIC`).

What Reluva follows:

- **Game Speed**, from 10 percent, a percent a click of − or +, or
  where its track's clicked, as the recording's slider moves; to 300,
  as its knob sits about a third along at 101 *(inferred)*. A day lasts
  455 seconds over it, as the second recording's dates run
  ([park.md](park.md#time)).
- **The volumes**, 0 to 100 percent in tens, for the sound effects,
  speech and music, from `sound.sam`'s levels.
- **Advisor**: off, he says nothing more ([advisor.md](advisor.md)).
- **Show Tip of the Day**, ticked at first as in the second recording
  (`ch013` 6:23) *(confirmed)*: off, a park opens without its tip
  ([park-windows.md](park-windows.md#tip-of-the-day)).

The rest show as Reluva has them, grey: software rendering on the
primary card, 640 × 480, the high detail textures; tooltips and
confirmations ticked, animated menus not; smooth
camera rotation and push scrolling. The cross, or the close button, puts
back what the window opened with. The options are kept in `options.txt` in the game's save folder, the player's own
for every player, and take effect at once.

## In Reluva

`GameOptions`, `defaultOptions`, `readOptions`, `writeOptions` and
`applyOptions` (`src/engines/tpw/options.cpp`); `OptionsWindow`; the
park's clock in `playPark` at the speed. `reluva-tool tpw window-shot
<game folder> <world folder> <out.png> options` (and `options-sound`,
`options-game`) draws a tab. The unit tests (`tpw.unit.ui`,
`tpw.unit.park`) change the settings and keep them.

## Sources and checks

- **Where the facts come from:** `Config.sam` and its comments,
  `sound.sam`, `UITEXT.str`, `UIHELPTEXT.str`.
- **How it was checked:** `window-shot options` read over.

## Open questions

- How the game's speed maps to its clock; whether 70 is the
  recording's.
- The window's look; whether a player's options are their own.
