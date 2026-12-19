# The Mystery of the Mummy: the special items

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/items.cpp`, `src/engines/phoenixvr/game/inventory.cpp`, `src/engines/phoenixvr/game/game.cpp` · **Checked against:** game.exe's code; the scripts; the original run under emulation · **Confidence:** confirmed unless marked

## Overview

Most things Holmes carries are used on the room, by the scripts
([inventory.md](inventory.md)). A few are put to each other in the
inventory instead, by the program: level 3's two torches and its oil
lamp, level 2's parcel and level 4's bag. Each of these has a callback
of its own, which runs when it's clicked with the item in the hand put to
it, or, for the bag and the parcel, with nothing in the hand.

## How it works

### When a callback runs

An item gets its callback by its name when it's made (0x41f23c), shown
or not:

| Item | Level | Callback | What it takes |
|---|---|---|---|
| `I_BAG` | 4 | 0x41ffa0 | anything, or nothing |
| `WINE_STICK`, `WINE_STICK2` | 3 | 0x41f6a0, 0x41fb20 | the rag, the whisky, the matches |
| `ST_LAMP` | 3 | 0x420160 | the oil, `ST_BOTTLE` |
| `I_PACKAGE` | 2 | 0x4250b0, an item of its own kind | nothing in the hand |
| `I_AXE` | 5 | 0x4205f0 | `I_ROPE` |
| `I_LAMP`, `I_LAMP1` | 1 and 5, 5 | 0x420700 | the other |

A click on a cell with an item had (state 1, [inventory.md](inventory.md))
runs its callback first if it has one and its +0x20 isn't 0 (0x423260):
the bag's is 2, every other's 1, and 2 works as 1. A callback can say
that it took the click (bit 1), and that the item clicked goes (bit 2,
as `Remove_Item`). If it took the click, or the hand changed, that's
all; otherwise the click goes on as any click does (0x421a2e), which on
another item's cell does nothing. So the item in the hand wrong, nothing
happens.

Over an item with a callback the idle pointer is 4, the hand with the
wrench (0x423220, [pointers.md](pointers.md)), the item in the hand or
not; over the parcel only with nothing in the hand (0x425070). An item
has a second callback (+0x68), which nothing in this game sets or calls.

When a callback makes a thing anew, the item clicked is renamed, its
picture by its new name, and its old name is added again, used up and
not shown (0x41ee40 with 4): the scripts see the old one's variable 3,
and an `Add_Item` of it does nothing. The new name's variable isn't set.
The item in the hand is used once (0x421150) and the hand emptied. The
click runs the callback (the item's vtable +4, 0x423260) and then draws
the item clicked again (0x421a56), so by its new name at once.

### The torches

Each stick takes three things in turn, matched as a part of the item's
name, with its case (`WINE_RAG2`, level 3's second rag, does as
`WINE_RAG`):

| Step | Takes | The first becomes | The second becomes | Its frame |
|---|---|---|---|---|
| 1 | `WINE_RAG` | `WINE_TORCH1` | `WINE_TORCH2` | 0 |
| 2 | `WINE_BOTTLWISK` | `WINE_TORCH3` | `WINE_TORCH4` | 0 |
| 3 | `W_MATCHES` | `WINE_TORCH5` | `WINE_TORCH6` | 11 |

(0x406660, 0x4067a0.) Each is "Torch", line 54 of `items.txt`; frame 11
is the last of the flame's, which the level loads for `WINE_TORCH5` and
6. The whisky has two uses and the matches three, so they come back to
their cells after a stick. While the other torch is made, a stick takes
nothing until the warning has been given (0x41f727): one torch burns at
a time, the second made in its last two minutes.

The third step lights it (0x41f852): the other torch, if it burns, is
put out and used up; the gauge is shown on `BOMB_TORCH`, set to 0, for
1200 seconds (engine +0x528), its event −2, its warp `warp_c_dead.vr`,
with the torches' callback ([timers.md](timers.md#the-gauge)), without
the capsule's turning in; `TORCH_LIGHTED` is set to 1, which the wall's
hot spot wants before it lets Holmes through. The torch lit has no
callback left.

The gauge's callback (0x40cbe0), each frame it moves:

- with no torch lit and the gauge hidden, −1;
- past 1080 seconds, once in a game, the warning, in red for 10 seconds:
  "You've got two minutes to build second torch and complete the enigma.
  Hurry up!!" (the game's own texts, 0x47cbe0, row 18);
- with `ST_HOT_LAMP` among the items shown, each torch burning put out
  and used up, and the gauge hidden;
- else past 1200 seconds, the torch lit last put out, the gauge hidden,
  and 2: the gauge goes to its warp, level 3's death.

The gauge counts its seconds as it does
([timers.md](timers.md#the-gauge)), a little ahead of the time. The
torches' state (engine +0x520: each lit, the warning, each put out, the
time, each stick's steps and its name now) is never reset, and a saved
game keeps it, read back at once ([save.md](../formats/save.md)).

### The oil lamp

`ST_BOTTLE` put to `ST_LAMP` (0x420160): the bottle used up, the lamp
renamed `ST_HOT_LAMP`, `ST_LAMP` 3. The gauge is hidden and neither
torch lit; every part of the torches among the items shown is used up
(the six torches, both sticks, both rags, the whisky's two uses), and the
matches are left with one use, for the fire's puzzle.

### The parcel

Level 2's `I_PACKAGE` is an item of a kind of its own (0x424c10), holding
`I_RIBBON` (line 30) and `I_MOSAIC1` to `I_MOSAIC4` (29). Clicked with
nothing in the hand (0x4250b0), each is added, shown, the parcel used up,
and message 33 shown: "this package is for Elisabeth Montcalfe! ...".
A saved game writes it as the third kind, with its contents.

### The bag

Level 4's `I_BAG` clicked, whatever is in the hand (0x41ffa0), gives
`I_NOTE_BAG`, "Letter" (65), and has no callback after. The letter
clicked (0x420040) is read: `TEXT_TREASURE_BAG` 1, `L_POS` set to
`L_TREASURE_BAG`'s value, the letters shown (panel 8,
[menus.md](menus.md)), message 6 shown, and the letter gone.

The bag's and the parcel's messages are shown as `Display_Message`'s
are, but with no voice, no note in the notebook and no time of their own
(0x40c7e0). Each frame takes the message shown away once the time the
last `Display_Message` set is past, and sets that time to 0 (0x40b2f6,
0x40b33c): so an item's message goes when what's left of that time runs
out, and with none left stays until another takes its place, or the
inventory's or the letters' panel is taken away
([messages.md](messages.md#the-frame-and-the-text)).

### The axe and the lamps

`I_ROPE` put to `I_AXE` (its name in any case) makes `I_AXE1`; `I_LAMP`
and `I_LAMP1` put to each other make `I_LAMP2`. Level 5 needs both: the
axe and the rope for its machine, the lamp made whole and then lit at
the book (`I_LAMP3`). Level 1's `I_LAMP` is the oil flask, and only
shows the wrench.

## In Reluva

`src/engines/phoenixvr/game/inventory.cpp` gives each item its callback
by its name, keeps its frame, and saves the callbacks as the addresses
game.exe saves, so the files are the same; read, an address known is
put back, as the game puts its own back by the name. `src/engines/phoenixvr/game/items.cpp`
has the callbacks and the torches' gauge callback, and
`src/engines/phoenixvr/game/game.cpp` runs them on a click in the
inventory, as above.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-special-items));
  the scripts of levels 1 to 4; `items.txt`.
- **How it was checked:** the unit tests (`phoenixvr.unit.inventory`,
  `phoenixvr.unit.game`): a torch made step by step by clicks in the
  inventory, its names, frame, line and variables; the second stick
  refused; the warning and the gauge's warp at the end; the oil lamp
  ending it all; the parcel opened; the bag's letter taken out and read;
  the callbacks saved and read back. In the original, run in Reluva's
  x86 emulator: level 3's torches burning out, level 2's parcel and
  level 3's oil lamp, each with the same screens and saves as Reluva's
  ([research/running.md](../research/running.md)); level 4's bag not
  run there.

## Open questions


None.
