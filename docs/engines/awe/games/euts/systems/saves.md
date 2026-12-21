# Evil Under the Sun: saved games

> **Status:** done · **Code:** `src/engines/awe/formats/savegame.cpp` (shared, `SaveLayout::longAct`), `src/engines/awe/game/scene_saves.cpp` (the screens, shared), `src/engines/awe/game/scene_interface.cpp` (the I key), `src/engines/awe/euts/euts.cpp` · **Checked against:** the code (`euts.exe` against `motoe.exe`); a game saved from act 3 and the load screen drawn with `awe page-shot`; no saved game of the original's yet · **Confidence:** from the code

## Overview

Orient Express's saved games ([../../motoe/systems/saves.md](../../motoe/systems/saves.md)),
named `.ac3`: `Saved.Games\slot%d.ac3` with a `slot%d.bmp` beside it,
and `Saved.Games\quick.ac3`. The writer (`0x413d80`) writes the same
records in the same order as Orient Express's (`motoe.exe` `0x4112f5`
on), with the same types and widths, all but one: `ACTI`, the act's
row.

## How it works

The records, as Orient Express's: `DESC`, `TIME`, `DATE`, `GLBT`,
`GLBW`, `GLBM` (never other than 0: nothing sets it), `TIMR`, `INFO`,
`ACTI`, `CHAR` and `FLLW` if there are, `TAGS`, `TIMS`, `STAT`, `POSI`,
`TALK` (its act the tables' made-up `Ma`, its codes Orient Express's),
`ITEM`. The loader (`0x4147d0`) passes over a record it doesn't know.
The thumbnail is 256×192, 24-bit (`0x4363e0`), and the load screen reads
the first three records alone (`0x414fd0`). The lists are kept and
written as Orient Express's
([../../motoe/systems/saves.md](../../motoe/systems/saves.md#the-lists)).

**`lastscene`** is a text tag here, so it's saved: `scene` and
`gotoscene` set it to the scene's path
(`Locations\Poirot.Flat\Poirot.Flat_05.ac3`) before going, unless the
scene is a menu (`0x40cda2`, the flag at +0x1524), and the condition
reads it, failing if it isn't set (`0x408cf0`). Orient Express's
condition reads the scene left last, which isn't saved (`motoe.exe`
`0x408383`).

`ACTI` (`0x414052`), 4,170 bytes with its tag (Orient Express's 2,634):

| Field | Orient Express | Evil Under the Sun |
|---|---|---|
| PreLoad | 256 characters | 512 |
| Location | 32 | 32 |
| Post Load | 256 | 512 |
| Then | Completion, Event (256 each) | three Completion cells (256 each), no Event |
| Music, weather, time of day | as Orient Express's | the same |
| Last s16 | the train moving | nothing set it: the stack's (`0x414143`); read and dropped (`0x414a7f`) |

The three completion cells are `acts.txt`'s "Completion Condition" and
its two "Cont." columns, which the game joins with `", "` (`0x4251f0`).
Its `acts.txt` has no Train Moving and no Event column.

### The save and load screens

The scenes `menu.save_01` and `menu.load_01` hold `PUZZ` `save` and
`load`. Their objects run Orient Express's code again, nearly
instruction for instruction; only the objects' offsets moved.

| | Save | Load |
|---|---|---|
| Constructor, vtable | `0x435910`, `0x484014` | `0x4256e0`, `0x483b38` |
| Draw | `0x435c80` | `0x425ae0` |
| Mouse down | `0x436100` | `0x425d70` |
| Keys | `0x435fd0` | none |
| Verbs, conditions | `0x436210`, `0x436380` | `0x425e70`, `0x425f50` |
| The rows read again | `0x435ab0` | `0x425910` |

Both use the update `0x4258f0`, the double click's timer.

**Three rows** at tops 63, 287 and 511 (`0x491dcc`, `0x490e78`); each is
clicked in x 703 to 957, 190 high. In each row:
- the thumbnail, `slot<n>.bmp` (256 × 192), at (704, top + 1), at alpha
  255 if the row is picked and 92 if not;
- the name, or "EMPTY", centred on x 624 (`0x435e39`), left of the
  frames over the hat in the background;
- the date from x 708 and the time ending at x 952, at the row's foot;
- in font 7 ("save, load, and options screens"), "selected" for the
  picked row and "grayed out" for the others.

The glow goes over the picked row last, over its thumbnail and text
(`0x435fbc`, `0x425d61`).

**Scrolling** moves three slots. The pick goes to the lowest row with a
save; on the save screen that can be the new slot.

**A double click** is a click on the picked row within a third of a
second of the last click, of the screen opening or of a scroll. It is OK.

**The name** (save only, `0x435fd0`): A–Z (as capitals), 0–9 on either
row of keys, and space, up to 31 characters and 125 pixels. Backspace and
Delete take the last off. A `|` caret blinks every third of a second.

**Saving over a used slot** asks "Overwrite?" (`0x434350("over", 2)`);
Yes runs `action save confirmed`.

**The thumbnail** is the screen as it was when the menu was opened from
the game (Escape, P, S or L), shrunk to 256 × 192 (`0x4363e0`).
The shrink is D3DX's default filter (`0x43642e` passes −1), which
Microsoft documents as the triangle filter with dithering. For a shrink
by 4 a thumbnail pixel weighs 6 × 6 of the screen's: 1, 7, 8, 8, 7, 1
(out of 32) each way, its block of 4 and one pixel past it on each side.
At the picture's edges the pixel past it is the one on the far side
(the filter wraps round). The weighted mean is dithered by an ordered
4 × 4 grid at the thumbnail's pixel: a colour is the mean + (15.5 − g) /
16, cut off, where g is, row by row from the top left,

| | x % 4 = 0 | 1 | 2 | 3 |
|---|---|---|---|---|
| y % 4 = 0 | 0 | 8 | 2 | 10 |
| 1 | 12 | 4 | 14 | 6 |
| 2 | 3 | 11 | 1 | 9 |
| 3 | 15 | 7 | 13 | 5 |

This was fitted to the game, not read from D3DX's code, against a
lossless screenshot and the save the game made of it: outside Poirot,
who moved between the two, 137,451 of 137,493 values come out the same.
The other 42 are values that land exactly on a level's edge, which the
game takes one level down; it does the sums in floating point, which
rounds a third of such values down and the rest not.

**A row's words.** The load screen reads each slot's first three records
as they come, without testing their tags (`0x414fd0`), into strings that
start empty. EMPTY is written only on a row past the saves, counted by
their files (`0x435de8`, Orient Express's `0x434cf4`). So a slot among
them that can't be read shows no name, date or time.

**Loading** with no saves: OK is off. The screens play no sounds of their
own, only their buttons', and set no tags. Each save or load also writes
the settings to the registry ([menus.md](menus.md)).

**Keys in the game** (`0x419669`), only outside the menus: P opens the
in-game menu, S the save screen and L the load screen, but not with Ctrl
held (`0x4196ae`), where Ctrl and S, T, A or C flip the developers'
lists ([developers.md](developers.md)). I opens the inventory, F2 saves to `quick.ac3` and
F3 loads it (`0x4197f0`), Ctrl or not. Escape opens the in-game menu
before the Ctrl test (`0x4195a7`). Orient Express has no Ctrl test before
its P, S and L (`motoe.exe` `0x4167e1`).

## In Reluva

`SaveLayout::longAct` reads and writes `ACTI` so, its last s16 written
as 0; the rest is Orient Express's layout.

The screens are the shared `scene_saves.cpp`, at `SlotLayout`'s
defaults. Made to match this game's code, for every game, since Orient
Express's is the same:
- the glow drawn last;
- the keypad's digits typed in a name;
- a double click timed from the last click, the opening or a scroll;
- F3 and I taken only outside the menus, so I can be typed in a name;
- P, S and L not taken with Ctrl held (`GameFlow::lettersWithoutCtrl`),
  for this game alone. The three completion cells
are the act's row's ([acts.md](acts.md)), saved and restored with it.

A save is read and written with the layout of the game whose extension
it has (`awe save-check`). The visits Reluva writes hold the act's number
alone, as the game's do (`visitAct`, [acts.md](acts.md)). The lists are
in the game's order, spelt as given; `GameFlow::lastSceneTag` keeps
`lastscene` as a text tag.

## Sources and checks

- **A slot that can't be read:** `awe page-shot`'s load screen with slot 0
  a save of the game's, slot 1 four bytes of junk and nothing after: slot
  1 blank, the row after it EMPTY. Reluva had written EMPTY on slot 1.

- **A save made by the game** (`slot0.ac3`, "START", act 1 in Poirot's
  flat, with its picture): `awe save-check` read it and wrote it back
  byte for byte (18,046 bytes). `awe page-shot ... savedir:<folder>
  start:save:slot0` loaded it: Poirot at his desk, as its picture. F2
  then wrote the same records, the same size, and since the lists are
  kept in order, byte for byte the same lists (`save-check -v` on both).
  Before, the names came back in lower case and in their names' order.
- **A save made by Reluva from a new game** (the route's first 60
  actions): its visit tags in the order the scenes were entered, spelt
  as the files are (`Poirot.Flat_01.ac3`, `Poirot.Flat_Cutshot02.ac3`,
  `Poirot.Flat_Cutshot01.ac3`, as the game's own save has them), and
  `lastscene` the path of the scene left last. Before, Reluva's visits held `01a`, so `beenthere` failed
  in a loaded game.
- **A save made by Reluva, loaded by the game:** the route's first 701
  actions played (`awe game-run -play <route> -savegame`, to act 3 in the
  hotel's upstairs hallway), then saved again from Reluva's save screen
  for its picture. The game showed it on its load screen, loaded it, and
  went from place to place with no trouble seen.

- **The thumbnail's filter:** a PNG screenshot of the game in the
  hotel's upstairs hallway (1024 × 768) and `slot2.bmp`, saved at once
  after it. A 12 × 12 kernel fitted to them by least squares came out
  1, 7, 8, 8, 7, 1 by itself each way (within 0.03 of 32nds). With it,
  each of the grid's 16 places has one offset that gives the save,
  (15.5 − g) / 16. Wrapping at the edges makes every edge pixel match;
  holding the edge pixel, mirroring it or leaving it out matches under
  13%. Then only Poirot, who moved, and the 42 values exactly on a
  level's edge differ. The original's first save, read alone, shows the
  same grid. Reluva's `shrinkForSave` was run on the same screenshot:
  the same 137,451 values, the same 42 one level up.

- **Ctrl:** `awe page-shot` in act 3: `ctrl+s` and `ctrl+p` leave the
  game as it was, `s` opens the save screen and `esc` the in-game menu;
  Orient Express's `ctrl+s` opens its save screen.
- **Pictures:** `awe page-shot` in act 3: S, a click on the first row,
  "POIROT" typed, OK. That wrote `slot0.ac3` and a 147,510-byte
  `slot0.bmp`, and went back to Poirot's flat. Then L showed the slot
  with its picture, its name, its date and its time.

- `euts.exe`'s and `motoe.exe`'s writers compared write by write (sizes
  and counts).
- `tests/engines/awe/unit/euts.cpp`: an `ACTI` written and read back,
  1,536 bytes longer than Orient Express's.

## Open questions

- **The thumbnail's values on a level's edge.** Which of them the game
  takes one level down needs D3DX's floating-point steps, from the code
  under `0x44509e`; about one value in 10,000 differs.
