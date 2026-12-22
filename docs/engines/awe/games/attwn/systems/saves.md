# And Then There Were None: saved games

> **Status:** done · **Code:** `src/engines/awe/formats/savegame.cpp` (shared), `src/engines/awe/games.h` (`GameSaves`), `src/engines/awe/attwn/attwn.cpp` (this game's) · **Checked against:** the code (`ac.exe`) · **Confidence:** from the code

## Overview

The save file is Orient Express's
([../../motoe/systems/saves.md](../../motoe/systems/saves.md)) with its
text a byte a character and three records fewer; the save and load
screens are Orient Express's laid out otherwise, and the menus are scenes
in `Interface/Scenes`.

## How it works

### The files

`Saved Games\slot<N>.ac1` with a `slot<N>.bmp` beside it (`0x41e917`,
`0x41ebb4`); `Saved Games\quick.ac1`, F2's, loaded by F3 (`0x4170d8`,
`0x4170ea`); and `Saved Games\last.ac1`. The install has none.

`last.ac1` is written by the verb `savelast` (`0x40cdf9`), as F2's save
is (`0x412e60`) but with nothing shown; the condition `lastgame`
(`0x40a56d`) holds while it's there (`0x413700`: in `Saved Games`, or in
the shared documents folder). Nothing loads it, and the load screen
passes over a save whose description is `last` (`0x40564c`). No script
of the install uses either word: it's left from something not finished.

### The records

The writer (`0x412e9f`) writes, in this order:

| Tag | Data | Orient Express |
|---|---|---|
| `DESC`, `TIME`, `DATE` | c[32] each (`"%02d:%02d"`, `"%02d-%02d-%02d"`) | w[32] |
| `GLBT` | s16, the time of day (`word[0x485f10]`) | the same |
| `GLBW` | s16, the weather (`word[0x485f12]`) | the same |
| | | `GLBM`, the train's moving: none here |
| `TIMR` | f32, the timer's seconds (`[0x485f2c]`, [script.md](script.md#words-only-this-game-has)) | u32, always 0 |
| `INFO` | c[32] location, c[256] scene, s16 act number, s16 act letter | w[] |
| | | `ACTI`, the act's row: none here |
| `CHAR`, `FLLW` | 3 f32 position, 3 f32 rotation, when there's a player or follower | the same |
| `TAGS` | n, then each c[64] name and s16 value | w[64] |
| | | `TIMS`, the timers: none here |
| `STAT` | n, then each c[64] name and c[256] value | w[] |
| `POSI` | n, then each c[64] scene, c[64] model, 3 f32, 3 f32 | w[] |
| `TALK` | n, then each c[32] name, c[32] act, s32 part, s32 thread, s16 status, s32 nest | w[] |
| `ITEM` | s16 (the inventory's `+0xb6`), n, then each c[32] name and three s16 (`+0x8f0`, `+0x8f2`, `+0x8f4`) | w[32], state, slot and page |

Text is Windows-1252 in buffers as many characters long as Orient
Express's. A `TALK` record's thread is coded as this game's loader codes
it ([dialogue.md](dialogue.md#the-codes)): thread `1` is 0x1a, where
Orient Express's is 0x60.

### The menus

The main menu is the scene `mainmenu01` (`Locations/Mainmenu`): New Game
(`fade out, act`, its event having run `reset`), Load Game (`menu
load`), Options, Credits and Exit (`yesno quit2 0`). `menu <name>` shows
`interface\scenes\<name>.ac1` (`0x403990`): `ingame` (Resume, Save,
Load, Options, Main Menu), `save`, `load`, `options`. Escape opens
`menu ingame`, or at the main menu asks `quit2` (`0x416f0c`); there are
no P, S or L keys.

The keys wait for the game to be free (`0x416ee3`): they go nowhere
unless it would take a click (`0x416a80`: no fade, no locked script,
which a chapter's title card is, no conversation) or a conversation is
on. In a conversation Escape opens no menu; at a choice it ends the
conversation if the part has a goodbye thread (`0x416f15`: the thread
`3` among the part's, `0x432ce0`), the box sliding away without it said
(`0x4330d0`). F2 and F3 still save and load there. Orient Express's and
Evil Under the Sun's take no keys in a conversation at all. Checked
against the game: Escape during a title card and during a line does
nothing, and at a choice that offers a goodbye it closes the box
without the goodbye said.

### The yes/no box

`yesno <text> <value>` asks as Orient Express's does
([../../motoe/systems/saves.md](../../motoe/systems/saves.md#the-yesno-box)),
over the same `interface\mainmenuwin.tga` centred, but drawn in its own
font and colours, not `fonts.txt`'s (it opens at `0x42a730`, is drawn
by `0x42a9a0`, hit by `0x42ad10`, keyed by `0x42a570`):

- The question in font 8 (`innswfte.ttf` at 24) and `0xffd2aa6e`, centred
  across, its foot at y = 280.
- Yes and No at y = 310, in `0xfff2e7bd` while the mouse is over one,
  else `0xffd2aa6e`. With m the wider of the two, Yes is centred in m
  pixels ending at x = 370, No in m pixels starting at x = 430. Each is
  clicked within its own box, edges included.
- The mouse coming onto one plays `sound\interface\mouseover1.wav`; a
  click, and Enter, play `sound\interface\click4.wav`. Enter and Escape
  answer yes and no.

What yes does (`0x42a910`): 0 `fade out, quit`; 1 `fade out, reset,
scene mainmenu01`; 2 `action save confirmed, fade out, previous, fade
in`. The same box has two more ways of being drawn (a line typed under
the question with a blinking picture beside it, and an OK alone), which
no script uses.

### The save and load screens

Their scenes' `PUZZ save` and `PUZZ load` make the screen as Orient
Express's do; its rows are drawn otherwise, the same on both (the
load screen's `0x41eca0`, clicks `0x41ef80`; the save screen's
`0x42b840`):

| | And Then There Were None | Orient Express |
|---|---|---|
| Rows' tops | 57, 222, 389 | 63, 287, 511 |
| Rows' height; clicks across | 150; x 521 to 721 | 190; x 703 to 957 |
| Thumbnail | x 522, a pixel down; alpha 92 unless picked | x 704 |
| Name | centred on x 404, in the row's middle | x 624 |
| Date; time | x 526; ending at x 716, at the row's foot | x 708; 952 |
| Font, colours | font 7 (Industrial, `innswfte.ttf`, 18); white picked, `0xff808080` the rest | `fonts.txt`'s |
| An empty row | `EMPTY` (`0x41ed4a`) | `interface.txt`'s `empty` |
| The glow | `Interface\Scenes\Cutouts\glow.tga` on the picked row | the menu's |

The thumbnail is 200 by 150 (`0x42bfff`: a texture of that size, the
screen copied into it and saved as `slot<N>.bmp`), where Orient
Express's is 256 by 192: it fills the row's 150 pixels and 200 of its
clicks' width. `SlotLayout::thumbnailSize`. The copy is D3DX's default
filter (`0x42c02e` passes −1), as Evil Under the Sun's: a 6 by 6
weighted mean for each pixel, dithered by an ordered grid
([../../euts/systems/saves.md](../../euts/systems/saves.md#the-save-and-load-screens)).

## In Reluva

`SaveLayout` (`formats/savegame.h`) says whether text is narrow and which
of `GLBM`, `ACTI` and `TIMS` there are; `GameSaves` in the per-game table
has it, the files' extension and the screens' rows (`SlotLayout`). A
save without `ACTI` takes the act's row from the chapter tables when
it's loaded. `GameFlow` has the menus' scene names, the main menu's
place and whether the letter keys open menus. `GameFlow::keysWhenIdle`
holds the keys back while the scene page can't take a click
(`canAct`), and in a conversation passes Escape to
`DialogueManager::escape`. `GameFlow::tagsToEnd` puts a number tag set
again at the end of its list, as `ac.exe` does (`0x412660`; the lists:
[../../motoe/systems/saves.md](../../motoe/systems/saves.md#the-lists)).

The items' states are mapped to and from this game's
([inventory.md](inventory.md#in-a-saved-game)). `GameSaves::last` names
the save `savelast` writes and `lastgame` asks of; the scene page keeps
whether it's there. `SaveLayout::shortCodes` writes a `TALK` record's
thread and nest in this game's codes and reads them back into Orient
Express's, which Reluva's dialogue uses for both games: a number n as
n + 0x19 against n + 0x5f, a nest's digit less `A`. Single letters are
the same in both. This game's codes can't tell thread `z` from `0`
(both 0x19), but no table of the install has a thread `z`.

## Sources and checks

- **Where the facts come from:** `ac.exe`'s writer (`0x412e9f`), found
  by its file name and its record tags, and the paths' strings.
- **How it's checked:** `awe.unit.attwn` writes a save in this layout,
  its threads `1` and `c` and nest `0` as this game's codes, and reads
  it back. In the Scenes page: the main menu, New Game into 1A's
  movie, Escape to the in-game menu in 1B, a save made and named, the
  load screen listing it with its picture, and it loaded from the main
  menu back to the entry hall.
- **A save made by the game** (`slot0.ac1`, "TEST", 1D in the parlour
  at night, 47,428 bytes, with its picture and a screenshot of the
  moment): `awe save-check` read it and wrote it back byte for byte.
  `awe page-shot ... start:save:slot0` loaded it, then F2 saved it
  again: every record the same as the game's. The bytes still differ
  in the name, date, time and timer, in what follows a name's end in
  its fixed field (the game leaves its memory's leftovers there, `cd`
  for the most part, Reluva zeros), and in the player's height
  (−0.000016 in the game's, 0 in Reluva's). Before, the items used up
  came back in slot 0 (below).
- **What it showed:** the game's positions hold the parlour's two
  characters twice, under `parlor01.ac1`, from when it was left for the
  save screen, and under `save.ac1`, the save screen's own scene, at the
  same places. Reluva keeps such entries through a load, but doesn't
  make the second itself; no scene reads it.
- **The thumbnail** against the screenshot, shrunk by the filter found
  on Evil Under the Sun ([../../euts/systems/saves.md](../../euts/systems/saves.md#the-save-and-load-screens)):
  where nothing moved between the two, 99.3 to 99.96% of the values the
  same and the rest one level off; the rain on the windows, the
  characters' idles and the pointer differ.
- **A save with no player record**, made by Reluva in 1C's kitchen, a
  click before the dinner, loaded in the game: Narracott was drawn, but
  vanished at the click's `walk`; the dinner's first half played, and
  the click for the second half hung the game. The player record is not
  optional to it, so `awe game-run -savegame` loads the characters and
  its saves have one. Made so, the same save played through the whole
  dinner and on into 1D in the game.
