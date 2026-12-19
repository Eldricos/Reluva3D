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
the first three records alone (`0x414fd0`).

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
by 4 each of a block's 16 pixels counts the same, and the sum is
dithered by an ordered 4 × 4 grid at the thumbnail's pixel: a colour is
(the block's sum + 15 − g) / 16, cut off, where g is, row by row from
the top left,

| | x % 4 = 0 | 1 | 2 | 3 |
|---|---|---|---|---|
| y % 4 = 0 | 0 | 8 | 2 | 10 |
| 1 | 12 | 4 | 14 | 6 |
| 2 | 3 | 11 | 1 | 9 |
| 3 | 15 | 7 | 13 | 5 |

So a block whose mean is a whole level keeps it, and a fraction f comes
out one level up at f × 16 of the grid's 16 places. This was fitted to
the game, not read from D3DX's code: a full-size screenshot and the save
the game made of it (the 1024 × 768 screen came through lossy-compressed,
so each pixel is only within about a level). Its error by the place in
the grid fits this grid at 0.98, and the original's first save, measured
from its own picture alone, at 0.97. Against the screen it beats a
rounded mean and rules out a mean cut off (that would sit half a level
low; the save is within 0.1 of the exact mean).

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
alone, as the game's do (`visitAct`, [acts.md](acts.md)). It writes the
lists' names in lower case and in their names' order
([../KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## Sources and checks

- **A slot that can't be read:** `awe page-shot`'s load screen with slot 0
  a save of the game's, slot 1 four bytes of junk and nothing after: slot
  1 blank, the row after it EMPTY. Reluva had written EMPTY on slot 1.

- **A save made by the game** (`slot0.ac3`, "START", act 1 in Poirot's
  flat, with its picture): `awe save-check` read it and wrote it back
  byte for byte (18,046 bytes). `awe page-shot ... savedir:<folder>
  start:save:slot0` loaded it: Poirot at his desk, as its picture. F2
  then wrote the same records, the same size; only the names' case and
  order differ. Before, Reluva's visits held `01a`, so `beenthere` failed
  in a loaded game.
- **A save made by Reluva, loaded by the game:** the route's first 701
  actions played (`awe game-run -play <route> -savegame`, to act 3 in the
  hotel's upstairs hallway), then saved again from Reluva's save screen
  for its picture. The game showed it on its load screen, loaded it, and
  went from place to place with no trouble seen.

- **The thumbnail's dither:** a screenshot of the game in the hotel's
  upstairs hallway (1024 × 768, sent lossy-compressed) and `slot2.bmp`,
  saved at once after it. Shrunk by 4 they line up with no shift (each
  pixel within 1.2 levels on average; one pixel off, 3.8 or more). Each
  of the grid's 16 places was fitted for the offset that best gives the
  save; the 16 offsets fit the grid at 0.98.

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

- **The thumbnail's dither, exactly.** The grid above is fitted to a
  lossy screen; a lossless one (a PNG straight from the game) with its
  save would show whether every pixel comes out as it says.
