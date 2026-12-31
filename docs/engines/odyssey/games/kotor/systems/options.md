# Knights of the Old Republic: the options

> **Status:** partial · **Code:** `src/engines/odyssey/kotor/options.h`, `src/engines/odyssey/game/options_menu.h` · **Checked against:** `swkotor.exe` read as a file, and the options' layouts, `difficultyopt.2da`, `texpacks.2da` and `dialog.tlk` of the 1.0 release · **Confidence:** from the code unless marked

## Overview

The Options menu, from the main menu, sets options the program keeps in
`swkotor.ini`: switches, sliders and choices, on screens of their own
(Gameplay, Feedback, Auto-Pause, Graphics, Sound, and Mouse from
Gameplay). Each screen is a layout ([gui.md](../formats/gui.md)):
`optionsmain`, `optgameplay`, `optfeedback`, `optautopause`,
`optgraphics`, `optsound`, `optmouse`, with `optgraphicsadv`,
`optsoundadv`, `optresolution` and `optkeymapping` behind their buttons.

## How it works

### The options and the ini

The program keeps the options in one structure. 0x671a00 writes them,
each as `%d`, to 0x6733ab; 0x673d30 reads them back, a key the file doesn't have
leaving the option as it was. Their defaults are set by 0x673c20, with
Enable Mouse Teleporting To Buttons set to 1 at 0x673d1c.

| Section | Key | Kept as | Default |
|---|---|---|---|
| `[Game Options]` | `Combat Movement` | a switch | 1 |
| | `Reverse Minigame YAxis` | a switch | 0 |
| | `Reverse Mouse Buttons` | a number | 0 |
| | `EnableScreenShot` | a byte | 0 |
| | `AutoSave` | a switch | 1 |
| | `Mouse Look` | a switch | 0 |
| | `Auto Level Up NPCs` | a switch | 0 |
| | `Difficulty Level` | a byte | 1 |
| | `Mouse Sensitivity` | a byte | 44 |
| | `Enable Mouse Teleporting To Buttons` | a number | 1 |
| | `Status Summary`, `Floating Numbers`, `Mini Map`, `Subtitles`, `Tutorial Popups` | switches | 1 |
| | `Hide Unequippable`, `Use Small Fonts`, `Hide InGame GUI` | switches | 0 |
| | `Enable Tooltips` | a switch | 1 *(guessed)* |
| `[Autopause Options]` | `New Target Selected`, `Party Killed`, `Enemy Sighted`, `Mine Sighted` | switches | 1 |
| | `Action Menu`, `End Of Combat Round` | switches | 0 |
| `[Graphics Options]` | `Brightness` | a byte | 57 |
| | `Shadows`, `Soft Shadows`, `Grass`, `Frame Buffer`, `Anisotropy` | numbers | 1 |
| | `Texture Quality`, `Anti Aliasing` | bytes | 0 |
| | `V-Sync` | a number | 0 |
| `[Sound Options]` | `Movie Volume` | a byte | 100 |
| | `Sound Effects Volume`, `Voiceover Volume`, `Music Volume` | bytes | 85 |
| | `EAX` | a number | 3 |
| | `Force Software` | a number | 0 |

A switch is one bit of a set of flags, and takes the number's lowest bit
(0x673ff5 for `AutoSave`): `AutoSave=2` is off. A byte takes the
number's lowest 8 bits. The numbers are read as `atoi` does (0x5e2200).
0x673c20 leaves `Enable Tooltips`' bit as it was; it's taken as 1, as
the shipped file has it *(guessed)*. The shipped file differs from the
defaults in three: `Mouse
Sensitivity=33`, `Soft Shadows=0` and `Texture Quality=2`
*(confirmed)*. `EAX` and `Force Software` aren't the structure's: the
Advanced Sound screen writes them (0x6db8f0) and the sound reads them
(0x5ee741 on), from 3 and 0 (0x5ee617, 0x5ee5eb). The voices' counts
and the keyboard camera's keys are kept elsewhere, not traced.

### The screens

Each switch's, slider's and choice's label names its option's ini key,
so the screens' controls are taken to set those *(inferred)*: on
Gameplay `CB_INVERTCAM` is Mouse Look, `CB_LEVELUP` Auto Level Up,
`CB_DISABLEMOVE` Combat Movement; on Auto-Pause `CB_TRIGGERS` is New
Target Selected. The sliders' `MAXVALUE` is 100. The difficulty choice
shows `difficultyopt.2da`'s names (Easy, Normal, Difficult, for levels 0
to 2); texture quality is `texpacks.2da`'s row (Low, Medium, High). The
EAX choice's text is 48573 for 0, 48575 for 2, 48576 for 3 and 48574 for
any other (0x6d87b4).

The Feedback screen's `LB_OPTIONS` is filled in code (0x6dbc00): nine
rows, each a switch made from the list's `PROTOITEM`, with a name, a
description and a handler that flips one bit of the game options
(0x6d8f70 to 0x6d94c0); hovering a row puts its description in
`LB_DESC` (0x6daa90). In the jump table's order (0x6dbea8):

| Row | Name | Description | Option |
|---|---|---|---|
| 0 | 42279 Hide Unequippable | 42286 | `Hide Unequippable` |
| 1 | 42280 Tutorial Popups | 42287 | `Tutorial Popups` |
| 2 | 42281 Subtitles | 42288 | `Subtitles` |
| 3 | 42283 Mini Map | 42289 | `Mini Map` |
| 4 | 42285 Floating Numbers | 42291 | `Floating Numbers` |
| 5 | 42450 Status Summary | 42451 | `Status Summary` |
| 6 | 49061 Hide Quick Menu Buttons | 49065 | `Hide InGame GUI` |
| 7 | 49062 Use Small Font | 49066 | `Use Small Fonts` |
| 8 | 49115 Enable Tool Tips | 49114 | `Enable Tooltips` |

The bits are matched to the keys by the reader's masks (0x673d30 on):
1 for Hide Unequippable, 2, 4, 8, 0x10 and 0x20 for the next five, 0x100
for Use Small Fonts, 0x200 for Hide InGame GUI and 0x400 for Enable
Tooltips. Use Small Font's handler also changes the fonts at once
(0x673b20).

The Screen Resolution screen (0x6db04a) lists the display's modes from
Windows' `EnumDisplaySettings`, keeping 32-bit ones of 800 x 600,
1024 x 768, 1280 x 960 and 1600 x 1200 only (0x6db218). A row reads
`%d x %d`, or `%d x %d @ %d Hz` when the mode names a refresh rate
from 60 to 85 (0x6db31d); the mode that's in use is picked. Choosing a
row sets the display's mode at once (0x6d9ff0, by 0x5ea180) and, if it
took, writes `Width`, `Height` and `RefreshRate` under `[Graphics
Options]`; OK and Cancel then close the screen (0x6db620), OK putting
the new size to the 3D view (0x403790) *(from the code)*.

The Advanced Graphics screen (0x6dc0e0) has three choices and three
switches, and Advanced Sound (0x6dca10) a choice and a switch. A
choice's button shows the setting's name, and its arrows step it
*(from the code)*:

| Choice | Values and names | Arrows |
|---|---|---|
| Texture Quality | `texpacks.2da`'s rows, by `strrefname` (0x6d99d0) | one row each way (0x6dad50, 0x6dad90) |
| Anti-Aliasing | 0, 2, 4, 6, 8 samples: 47996, 47997, 47999, 49124, 49125 (0x6d9b20) | the next count the card takes, up or down to 0 (0x6dadd0, 0x6dae90, by 0x44ed20) |
| Anisotropy | 1, 2, 4, 8, 16: 49079 to 49083 (0x6d9c20) | halved down to 1, doubled up to the card's most (0x6daf30, 0x6daf80, by 0x44ec70) |
| EAX | 0 to 3: 48573, 48574, 48575, 48576 (0x6d8790) | one each way, up to 3 or the sound card's most (0x6da510, 0x6da550) |

The switches are Frame Buffer Effects, Soft Shadows and V-Sync, and
Force Software (0x6da5b0). OK (`BTN_BACK`) keeps the screen's options
and Cancel puts back those there were (0x6db7a1); Default sets the
program's defaults (0x6db7e0, by 0x673750). Each control's description
(47957, 47953, 47969, 47971, 47965, 47961; 48577, 48578) is set as the
screen is made (0x6dc3de, 0x6dcc0b), for `LB_DESC`.

## In Reluva

- `GameOptions` (`kotor/options.h`) reads the options as the program
  does and writes those that differ from the file, every other byte
  kept ([controls.md](controls.md#in-reluva)'s `withIniValue`). Writing
  only the changed lines is Reluva's own; the program's writer rewrites
  each key.
- `OptionsMenu` (`game/options_menu.h`) opens from the main menu's
  Options, with the Options, Gameplay, Feedback, Auto-Pause, Graphics,
  Sound, Mouse, Screen Resolution, Advanced Graphics and Advanced
  Sound screens. A switch turns as it's clicked, a slider follows the
  pointer while it's held, the difficulty's arrows step it held to 0 to
  2, Default sets the screen's options to the program's defaults, and
  Close goes back. Gameplay's Key Mapping opens the Key Mapping screen
  ([controls.md](controls.md#the-key-mapping-screen)), whose keys are
  written with the options. Feedback's list toggles its nine
  options, shows the last hovered one's description, and Default
  resets them. Screen Resolution lists the four sizes, the window's
  own picked; a row or OK chooses one and goes back to Graphics.
  The Advanced screens' choices step through their values, OK keeps
  what they've set and Cancel or Escape puts back what there was.
- A size chosen is written as `Width` and `Height` when the menu
  closes and takes effect at the next start, the window being made
  only then (Reluva's: the program changes the mode at once). The
  sizes are those the program keeps, whatever the display offers, and
  no refresh rate is shown or written.
- **What's guessed:** a screen centred in the window as a 640 x 480 one,
  over the main menu's 3D view in place of its layout; Escape as Close;
  the options written into `swkotor.ini` as the menu closes; a switch's
  box a square of its height at its left, its text over the rest; a
  slider's thumb at its own size, its middle at the value; the
  Feedback list scrolled a row a wheel's notch or an arrow's click, its
  scroll bar drawn as [gui.md](../formats/gui.md#scroll-bars) says; the Screen Resolution window drawn over the Graphics
  screen, its rows lit as the Feedback rows are; the Advanced screens'
  choices stopping at the most they name, 8 samples, 16 times and EAX
  3, Reluva knowing nothing of the cards; and their descriptions not
  shown yet.
- Most options are kept but not yet used: the volumes, brightness and
  the rest come in with what they change. Tutorial Popups and Subtitles
  are used, the second when an area opens
  ([conversations.md](conversations.md#subtitles)).
- `odyssey.unit.menus` checks the defaults, the reading of switches and
  bytes, the ranges and the writing. `odyssey.gamedata.menus` clicks
  through the menu: Feedback's Tutorial Popups turned off, 1024 x 768
  chosen on Screen Resolution, and Advanced Graphics' anti-aliasing
  stepped up, cancelled, and stepped up and kept.

## Sources and checks

- **Where the facts come from:** `swkotor.exe` read as a file, at the
  addresses above, and the options' layouts and tables.
- **How it was checked:** the screens drawn and clicked with
  `reluva-tool odyssey mainmenu ... options click:<x>,<y>`, and looked
  at; not yet set beside the original's.

## Open questions

- Where the program centres the options' screens, and whether the main
  menu's layout stays under them.
- What a switch looks like: a box at its left, or its picture over its
  whole width.
- Whether the sliders' 0 to 100 are the options' own values, as
  `Movie Volume=100` suggests.
- Enable Tooltips' default, which 0x673c20 doesn't set.
- When the program writes the options: as each screen closes, or as the
  menu does.
- How far Anti Aliasing and Anisotropy go in the ini: the menu's go to
  8 and 16, the most the cards could take.
- Whether a control hovered shows its description in `LB_DESC` on
  every screen, as Feedback's rows do.
