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
each as `%d`; 0x673d30 reads them back, a key the file doesn't have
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
| `[Autopause Options]` | `New Target Selected`, `Party Killed`, `Enemy Sighted`, `Mine Sighted` | switches | 1 |
| | `Action Menu`, `End Of Combat Round` | switches | 0 |
| `[Graphics Options]` | `Brightness` | a byte | 57 |
| | `Shadows`, `Soft Shadows`, `Grass`, `Frame Buffer`, `Anisotropy` | numbers | 1 |
| | `Texture Quality`, `Anti Aliasing` | bytes | 0 |
| | `V-Sync` | a number | 0 |
| `[Sound Options]` | `Movie Volume` | a byte | 100 |
| | `Sound Effects Volume`, `Voiceover Volume`, `Music Volume` | bytes | 85 |

A switch is one bit of a set of flags, and takes the number's lowest bit
(0x673ff5 for `AutoSave`): `AutoSave=2` is off. A byte takes the
number's lowest 8 bits. The numbers are read as `atoi` does (0x5e2200).
The shipped file differs from the defaults in three: `Mouse
Sensitivity=33`, `Soft Shadows=0` and `Texture Quality=2`
*(confirmed)*. The sound's other keys (`EAX`, `Force Software`, the
voices' counts) and the keyboard camera's are kept elsewhere, not
traced.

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

## In Reluva

- `GameOptions` (`kotor/options.h`) reads the options as the program
  does and writes those that differ from the file, every other byte
  kept ([controls.md](controls.md#in-reluva)'s `withIniValue`). Writing
  only the changed lines is Reluva's own; the program's writer rewrites
  each key.
- `OptionsMenu` (`game/options_menu.h`) opens from the main menu's
  Options, with the Options, Gameplay, Auto-Pause, Graphics, Sound and
  Mouse screens. A switch turns as it's clicked, a slider follows the
  pointer while it's held, the difficulty's arrows step it held to 0 to
  2, Default sets the screen's options to the program's defaults, and
  Close goes back. Gameplay's Key Mapping opens the Key Mapping screen
  ([controls.md](controls.md#the-key-mapping-screen)), whose keys are
  written with the options. Feedback, Screen Resolution and the
  Advanced screens' buttons do nothing yet.
- **What's guessed:** a screen centred in the window as a 640 x 480 one,
  over the main menu's 3D view in place of its layout; Escape as Close;
  the options written into `swkotor.ini` as the menu closes; a switch's
  box a square of its height at its left; a slider's thumb at its own
  size, its middle at the value.
- The options are kept but not yet used: the volumes, brightness and
  the rest come in with what they change.
- `odyssey.unit.menus` checks the defaults, the reading of switches and
  bytes, the ranges and the writing.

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
- The Feedback screen's list: which options it lists, from where.
- When the program writes the options: as each screen closes, or as the
  menu does.
- How far Anti Aliasing and Anisotropy go.
