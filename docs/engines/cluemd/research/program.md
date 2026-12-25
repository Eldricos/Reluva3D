# Clue: Master Detective: the programs

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

## How they're made

- `EGACLUE.EXE`, `CGACLUE.EXE` and `TDYCLUE.EXE` were compiled with Lattice C 3
  ("LC 3.00" in each) and packed with Microsoft's EXEPACK. They share nearly
  all their code, and differ in how they draw *(inferred)*.
- `EGACLUE.EXE` unpacked is 112,160 bytes with 1,297 relocations. It starts at
  0000:0000.
- About 56 KB of it is code, in some 270 functions. About 15 KB of that is
  the C library, the drawing and a small copy of GEM's menus and alerts
  *(inferred)*. The game itself is about 41 KB.
- `CLUE.EXE` is another program, by Microsoft's C, and isn't packed.

They're packed with the shorter of EXEPACK's two headers:
[dos-programs.md](../../../common/dos-programs.md).

## The code, by part

By the text each part uses and what calls it *(inferred)*:

| Segment | Bytes | What |
|---|---|---|
| 0bf8, 0ca8 | 8,500 | Drawing on EGA, the pointer, the menus and alerts |
| 0152, 0392, 0498 | 12,200 | The screen's parts: cards, notes, the board, typed lines |
| 0452 | 1,100 | Choosing the players |
| 0ad1, 0b31 | 2,700 | The figures walking, and the ending |
| 04b9, 05fb, 097f | 7,200 | A turn: the dice, squares, ways and moves |
| 0608, 0641, 0649 | 3,600 | Snooping, wrong accusations, answers and the history |
| 06f5 | 10,400 | The computer players; suggesting and accusing |
| 042c | 600 | Saving and loading |
| 0a11 | 3,100 | Printing |

The rest: 0b90 alerts, 0b7a comments, 013a timing, and the C library in 0000
and from 0e0b on.

## The data

Every message and name, and the board, about 14 KB in all:
[program-data.md](../formats/program-data.md).

The walking's three tables are at ds:328c (which figure), ds:0419 (pixels
moved) and ds:329c (frames to wait); what's in them is in
[playing.md](../systems/playing.md#coming-into-a-room).

For each room, ds:320a has two bytes: its first sound, and how many there
are to choose from, or 0 for no sound *(from the code)*.

A player's record is 0162 bytes, from ds:371e: flags at 0 (0200 out, 0400 a
computer, 0100 *Auto Reply*, 0080 brought to a room by a suggestion; bits 13 to
15 who plays it, 0 to 4; bits 11 and 12 the level that's read but never set),
the place at 2, how many cards at 4, the cards at 6, the notes at 0f, the name
at 0159. A computer player's notes are 11 rows of 30 bytes
([computers.md](../systems/computers.md#what-it-knows)).

Before the players, from ds:3702:

| Address | What |
|---|---|
| ds:3702 | Flags: 8000 *Comments*, 4000 *Fast Game*, 2000 the dice are shown, 1000 *SUGGEST*, 0800 *NEXT PLAYER*, 0400 a game is being played |
| ds:3704 | Whose turn it is |
| ds:3706 | The solution: the room, the suspect, the weapon |
| ds:3709 | The two dice, then the steps left of the throw |
| ds:370d, ds:370f | How many steps are chosen, and how many walked |
| ds:3711 | The way: where the turn began, then each step |

This and the players are what a [saved game](../formats/saves.md) starts with.

What the computer players last had to say is at ds:32ae, its weight, and
ds:32af, who. The levels' three numbers are at ds:182a.

Three lists give the order the printed notes are in: suspects at ds:2f9a,
weapons at ds:2fa4, rooms at ds:2fac *(inferred)*.

## What it uses of the computer

- **The mouse**, by its driver (int 33h), and the keyboard for names and
  Enter, as far as it was played.
- **Time:** the PC's 18.2 ticks a second, counted at 0ca8:067d into
  0f01:00e4 *(from the code)*.
- **Sound:** DOS's bell, by int 21h with AH 2 and DL 7. Nothing in the code
  makes any other *(from the code)*
  ([interface.md](../systems/interface.md#the-bell)).
- **The printer**, by int 17h, for *Print Note* and *Print Game*
  ([printing.md](../systems/printing.md)).
- **No copy protection** was met in play or seen in the programs' text.

## The random numbers

- Each is the last times 3677, plus 3, kept to 15 bits (0e31:0007).
- The start is the clock's hundredths of a second, set by 0e31:0023 from
  00a4:051d *(from the code)*, so there are 100.
- The game uses only the low 8 bits (0152:1dbb), and those depend on
  nothing above them, so they repeat every 256 numbers. That leaves at most
  256 deals for one choice of players *(inferred)*.

Checked by calling the game's own code: 5,000 numbers, none different, and
its bytes repeat every 256.

## Seen in play

In DOSBox 0.74-3, `EGACLUE.EXE`:

- The title, the study with Mr. Boddy alive, then dead, and the choice of
  players: ten suspects, each *Neutral* until clicked, then *Human* (and a
  name is typed), then *Comp 1* to *Comp 3*. *Start* needs three players.
- The board, with four menus: CLUE, File, Options, Play. The dice are in a
  panel at the top right, and the way to a square is shown in dots.
- Entering a room, the board is enlarged to twice its size, and the suspect
  walks in it.
- The suspects start on the stairs, in the Cloak Room.
- Enter answers an alert.
