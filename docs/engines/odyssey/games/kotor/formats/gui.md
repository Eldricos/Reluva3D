# Knights of the Old Republic: menu layouts (`.gui`)

> **Status:** partial · **Code:** `src/engines/odyssey/formats/gui.h`, `src/engines/odyssey/gui/painter.h` · **Checked on:** US 1.0, all 84 layouts in `data/gui.bif` · **Confidence:** confirmed in the game's files unless marked

## Overview

A menu's layout is a [GFF](gff.md) of kind `GUI `: a panel, and the
controls on it, each with its place, its border, its look when the
pointer is over it, and its text. The 84 are all in `data/gui.bif`,
type 2047; their pictures and fonts are textures in the interface's pack,
`TexturePacks/swpc_tex_gui.erf` ([tpc.md](tpc.md)).

49 layouts are made for a 640 x 480 window and placed in a bigger one
([Placement](#placement)). Only the main menu, the in-game interface
(`mipc`, `mipc2`, `mi`) and the tooltips have one named for each of the
game's window sizes, by the panel's size:

| Panel | Layouts |
|---|---|
| 640 x 480 | `mainmenu` and the 48 others drawn on the whole window: character creation's, the options', the inventory, the journal, the map, the loading screen... |
| 800 x 600 | `mainmenu8x6`, `mainmenu10x7`, `mainmenu12x9`, `mainmenu16x12`, `mi8x6`, `mipc8x6`, `mipc28x6`, `tooltip8x6` |
| 1024 x 768 | `mipc10x7`, `mipc210x7`, `tooltip10x8` |
| 1280 x 960 | `mipc12x9`, `mipc212x9`, `tooltip12x9` |
| 1600 x 1200 | `mipc16x12`, `mipc216x12`, `tooltip16x12`, and `fade` |
| Smaller | 17 pop-ups and parts: `confirm` (290 x 87 at 174, 210), `dialog`, `barkbubble`, `pause`, `top`, the level-up and party panels... |

The four main menus named for a size are all 800 x 600, and differ in a
pixel or two: `BTN_MOVIES` at 367 or 368, `BTN_WARP` 29 or 24 high.

## Layout

### The panel

The root is the panel, of `CONTROLTYPE` 2: its `TAG` (`TGuiPanel` in
most), its `EXTENT`, its `BORDER`, `COLOR` and `ALPHA` (1 in all 83 that
have one), and `CONTROLS`, the list of its controls in the order they're
drawn. `Obj_Layer` is in 3.

### Controls

Each control's struct has its `CONTROLTYPE`, `ID`, `TAG`, `Obj_Locked`,
`Obj_Parent` (its panel's tag) and `Obj_ParentID`, an `EXTENT` struct of
`LEFT`, `TOP`, `WIDTH` and `HEIGHT`, and what its kind has. The kinds,
counted with the parts of the list boxes:

| Type | Kind | Count | What it has besides |
|---|---|---|---|
| 4 | Label | 1,155 | `BORDER`, `TEXT` |
| 5 | Label with a highlight | 77 | and `HILIGHT` |
| 6 | Button | 711 | `BORDER`, `HILIGHT`, `MOVETO`, `TEXT` |
| 7 | Toggle | 73 | and `SELECTED`, `HILIGHTSELECTED`, `ISSELECTED` (0 in all) |
| 8 | Slider | 7 | `MAXVALUE`, `CURVALUE`, `THUMB` |
| 9 | Scroll bar | 81 | `DIR`, `DRAWMODE` (1 in 2), `MAXVALUE`, `VISIBLEVALUE`, `CURVALUE`, `THUMB` |
| 10 | Progress bar | 75 | `MAXVALUE`, `CURVALUE`, `PROGRESS`, `STARTFROMLEFT` (1 in 11) |
| 11 | List box | 81 | `PROTOITEM`, `SCROLLBAR`, `PADDING`, `LOOPING`, `LEFTSCROLLBAR` |

- **Extents count from the panel's top left:** `confirm`'s OK button is
  at 94, 34, inside a panel at 174, 210 of a 640 x 480 screen.
- **A list box's `PROTOITEM`** is the control each row copies, of type 4
  to 8. The program makes it by a switch on its type at 0x41d087, each
  kind's maker at 0x41a930, 0x41b220, 0x41bd50, 0x41c690 and 0x41b700
  *(from the code)*. `SCROLLBAR` is the list's scroll bar, of type 9.
- **`MOVETO`** names, by `ID`, the control that `UP`, `DOWN`, `LEFT` and
  `RIGHT` move to (-1 for none): 745 have one.

### Borders

`BORDER`, `HILIGHT`, `SELECTED`, `HILIGHTSELECTED` and `PROGRESS` are
structs of the same fields:

| Field | What the files show |
|---|---|
| `CORNER`, `EDGE`, `FILL` | Textures, by resref; "" for none. 274 are named, `border2`, `border1`, `bluefill`, `boxline3`, `boxline4` and `lbl_miarrow` the commonest |
| `FILLSTYLE` | 2 in 3,419, 1 in 8, 0 in 6 |
| `DIMENSION` | The edge's width in pixels: 0 for none in 2,475 of 3,433; 1, 2, 4 or 6 in most of the rest, up to 16 |
| `INNEROFFSET` | 0 but in a few |
| `COLOR` | A tint, `FLOAT[3]` |
| `PULSING` | 1 in 60 |

`THUMB` and `DIR` are a picture drawn whole: `IMAGE`, `ALIGNMENT`,
`DRAWSTYLE`, `FLIPSTYLE` and `ROTATE`. The program reads a border's
fields at 0x415137 to 0x415276 *(from the code)*.

### Scroll bars

A scroll bar (its class's table at 0x7366b8) keeps `MAXVALUE`,
`CURVALUE` and `VISIBLEVALUE` (read at 0x41ba0f to 0x41ba6b, set by
0x417d40, 0x417d70 and 0x417da0); a list sets them as it fills and
scrolls. It's laid out at 0x419050 and drawn at 0x4192c0
*(from the code)*:

- **The arrow** is `DIR`'s picture at its own size, at most half the
  bar long, centred across the bar or as wide as it. It's drawn at the
  top (or left), and flipped at the bottom (or right) (0x419375).
- **The track** between the arrows is drawn with the bar's `BORDER`.
- **The thumb** is `THUMB`'s picture within the track: as long as
  `VISIBLEVALUE / (VISIBLEVALUE + MAXVALUE)` of it, at least 4, and
  `CURVALUE / (MAXVALUE - 1)` of the way along the rest (0x4191b3); with
  `MAXVALUE` of 1 or less, the whole track.
- **`DRAWMODE`** 0 draws the track, the thumb and both arrows; 1 only
  the arrows that can be used, the first while `CURVALUE` is 1 or more,
  the second while `CURVALUE + VISIBLEVALUE` is under `MAXVALUE`, both
  only while `VISIBLEVALUE` is (0x417ce0, 0x417d00).

So `MAXVALUE` is taken as the list's rows, `CURVALUE` the first shown
and `VISIBLEVALUE` how many show, as the arrows' tests read
*(inferred)*.

### Text

`TEXT` is a struct of `FONT`, `TEXT`, `STRREF` (into the talk table),
`ALIGNMENT`, `COLOR` and `PULSING`:

- **The string** is `TEXT`'s, or else `STRREF`'s (4294967295 for none).
- **The program's defaults** where a field is missing: `ALIGNMENT` 9,
  `STRREF` none (0x415e7f), `COLOR` white (0x415df8) *(from the code)*.
- **`ALIGNMENT`** is 9 in 1,292 texts, 18 in 759, 17 in 51, 10 in 42,
  20 in 28, 34 in 11 and 12 in 2. As 1, 2 and 4 are left, centre and
  right, and 8, 16 and 32 top, middle and bottom *(inferred)*: so read,
  every menu's buttons are centred and its titles where the art puts
  them.
- **Colours:** white in 1,218 of the 2,016 texts that give one; the
  light blue of (0, 0.66, 0.98) and its near twins in most of the rest.
- **Fonts:** `dialogfont16x16` in 1,049, `fnt_console` in 825,
  `dialogfont10x10` in 97 and `fnt_d16x16` in 45, the glyph tables in
  their TXI ([txi.md](txi.md#fonts)).

## Behaviour

### The main menu's layout

The main menu takes its layout by the window's width at 0x6775fe
*(from the code)*: `mainmenu8x6` for 800, `mainmenu10x7` for 1024,
`mainmenu12x9` for 1280 and `mainmenu16x12` for 1600; for any other
width an empty name, and then `mainmenu`, the one for 640 x 480. With a
layout of the window's size it sets bit 0x1 of the panel's flags at +0x44
(0x677677) *(seen, not traced)*.

### Placement

0x40a830 gives a panel's box on the window by its flags at +0x44
*(from the code)*:

- **0x8:** its own box centred, moved by half the window's excess over
  its width and height.
- **0x10 and 0x20:** moved right by half the window's width less 640,
  and down by half its height less 480; so a 640 x 480 layout sits in
  the window's middle at its own size, not scaled. 0x30 is set by the
  menus' makers at 0x677283, 0x67bf70 and 0x6ea3ec, 0x8 at 0x67d47b and
  0x67e52c *(seen, not traced)*.
- Both halve towards zero (`cdq`, `sub`, `sar`).

What shows around a 640 x 480 menu in a bigger window isn't traced.

## In Reluva

- `GUILayout` (`src/engines/odyssey/formats/gui.h`) reads a layout's
  panel and controls, each control's border, highlight, selected looks,
  text, thumb, arrows, progress and list parts, with the program's
  defaults.
- `GUIPainter` (`src/engines/odyssey/gui/painter.h`) draws one on the
  CPU into an RGBA32 surface, which goes over the 3D frame as its overlay:
  the panel, then each control in the file's order. A border's fill is
  stretched over the box within its edges, its edges stretched along the
  sides, turned to face out, and its corners turned likewise
  *(guessed)*. A border with no edge or corner named fills the whole box
  whatever its `DIMENSION`, as the Gameplay screen's left arrow, 24 wide
  with a `DIMENSION` of 32, would otherwise show nothing *(inferred)*. A
  control under the pointer is drawn in its `HILIGHT`, a selected toggle
  in its `SELECTED` *(inferred)*; a toggle's border is a square of its
  height at its left, and a slider's thumb is drawn at its own size, its
  middle at the value's share of the width *(guessed)*. A list's scroll
  bar is drawn as above, its values the list's rows, the first shown
  and how many fit; the thumb within the track's edges, where 0x414f50
  isn't traced *(guessed)*. `fnt_d16x16`'s
  TXI gives its glyphs in a 32-column grid, 10 pixels high, while its
  picture holds them 16 to a row at twice that size, so read by the TXI
  it draws fragments; its text is drawn in `dialogfont16x16`, the
  controls' default font (0x416d9e), until how the program draws it is
  traced *(guessed)*. The original draws the conversation screen's
  `fnt_d16x16` mixed case and bold, so this is known to differ there
  *(seen, not traced)*. Text is drawn at the
  font's own size, wrapped at spaces to the box *(guessed)*, placed by
  `ALIGNMENT`, tinted by `COLOR`. Pictures are read as textures are, a
  TPC and else a TGA, and sampled bilinearly *(guessed)*.
  `placePanel` and `mainMenuLayout` are the program's rules above.
- The data viewer's Menus page draws each layout in the window it's made
  for, or one of the game's sizes (W), the control under the pointer
  highlighted and its tag, kind and extent shown.
- `reluva-tool odyssey menus <game folder> [-hash]` reads all 84, looks
  for every picture and font they name and draws each: 278 pictures, of
  which 9 aren't in the game's files, all stand-ins the program fills in
  as it runs (portraits, a save's screenshot, the galaxy map's planets'
  markers), and the 4 fonts. It's the `menus` step of the game-files
  test.
- `odyssey.unit.menus` reads a layout built in code, places panels, and
  draws a button, its highlight and its text in a small install's font,
  and a scroll bar at each end of a list and with `DRAWMODE` 1.

## Sources and checks

- **Where the facts come from:** the files, and `swkotor.exe` read as a
  file (the addresses above); no published description of GUI files was
  used.
- **How it was checked:** a dump of all 84 layouts' trees, counting each
  kind of control, field and value; the main menu, character creation's
  and the options' layouts drawn and looked at. Not yet set beside
  screenshots of the game.

## Open questions

- How a toggle's fill is drawn: `optgraphics`' check boxes give
  `i_checkbox01` as the fill of a 240 x 40 box, which stretched reads as
  a ring, not a box.
- What `FILLSTYLE`, `INNEROFFSET`, `PULSING`, `DRAWSTYLE` and
  `FLIPSTYLE` do, and how a slider's thumb is placed.
- How a list sets its scroll bar's values, and what the second flag
  0x417d40 keeps does to the second arrow's test.
- Which controls the program hides: the main menu's `BTN_WARP` (a
  module warp) and `LBL_NEWCONTENT` are drawn by Reluva.
- What fills a wide window around a 640 x 480 menu; how the main menu's
  800 x 600 layouts fill a window of 1024, 1280 or 1600, scaled or not,
  and whether that's what bit 0x1 does.
