# Family Feud: the screens

> **Status:** done · **Code:** `src/engines/familyfeud/render/screen.h`, `src/engines/familyfeud/ui/` · **Checked against:** the original's own code, picture by picture · **Confidence:** confirmed unless marked

## Overview

What's on the screen from the credits to the question for another game, in
which order, and how the game takes keys. What the families may do is in
[rounds.md](rounds.md), [fast-money.md](fast-money.md) and
[champions.md](champions.md), and how long everything lasts in
[time-and-sound.md](time-and-sound.md).

## How it works

The screen is CGA's 320 by 200 in four colours: black, green, red and yellow
([cut.md](../formats/cut.md)). Places are in pixels from the top left. A
text's height is that of the row its letters stand on.

### Letters

- **The large ones** (`mono.esi`) are put 9 pixels apart, and a space is 4
  (`0x5edd`). Text in the middle of the screen starts at 160 less half of 9
  pixels for each character, spaces too.
- **The small ones** (`micprint.esi`), on the board, are each their own width
  and one more, and a space is 4.

### The order

1. **The credits,** then the **title** (`0x54a4`, `0x38a8`), once.
2. **How many families** (`0x46cf`), under the board with all twelve places
   covered. Then for each one that plays, whether it's a returning champion,
   and the list or a name to type (`0x47c9`). A name that's taken is said to
   be, and asked for again.
3. **A round:** the board with as many places covered as the question has
   answers, the round's number, and a key to go on; the member who faces off,
   by name; the face-off; and the board, with a family at its desk under it.

4. **After the last round** (`0x1360`): the board, covered for Fast Money,
   with who hasn't won and its points, and who goes on; and a key.
5. **Fast Money** (`0x231f`), if a player's family does. For each of its two
   members: who plays, on a screen of its own; the member at a small desk,
   the first at the left and the second at the right; five questions, typed
   one after another; and then the five answers, opened on the board.
   **Or an excuse** (`0x27ef`), if it's the computer's family: three or four
   lines, and a key.
6. **The total** (`0x573c`), after Fast Money: a banner in place of the
   member, one for the $10,000 and another without it, what the family has
   won in this game, and a key.
7. **The champions** (`0x539c`): their list, the winner's line on red, and
   whether to play again. An empty list leaves only the question.

### The board

The board is the screen's top 70 rows (`0x3e24`). Once it has something on
it, the game keeps a copy, to put back after a cross or another screen has
been over it.

| What | Where |
|---|---|
| Places | Two columns of six, 8 rows apart, the left one first |
| An answer | Its first wording in capitals, without its marks, 18 letters at most (`0x5d74`) |
| The pot; each family's points | The windows at the top, the left and the right. Each has room for three digits, and stays empty for more |
| What a round is worth | At the top left, in rounds 3 and 4 only |
| Crosses | One in the middle; two, one on either side of it; or three |
| Strikes | A small crossed box each under the board, from the right (`0x56c0`) |
| The clock | Under the board at the left, from 0:30 down to 0:00 |

In Fast Money five places are covered in either column, the left one for the
member who plays first. The pot's window has the two's points together. The
first member's answers are covered again while the second plays, and opened
once more beside the second's, one by one.

A computer's family that fails to steal gets a strike's mark besides its
cross. A player's doesn't.

### The families

Under the board a family stands at its desk, its name in the desk's middle
with the ending that the program adds. As a member's turn comes, the others
turn to them one after another, and an answer makes all five glad or sorry
(`0x3ab3`): each stands straight in turn, then seven pictures, then
straight again. The pictures are in
[menu-exe.md](../formats/menu-exe.md#pictures-of-people), but for three of the turn
that are in the code.

After each answer of a face-off the board shows, with the answer opened or a
cross, and then the two who face off again. They don't come back when both
were wrong; nor against the computer, when the player's top answer follows
its wrong one, where the board stays (`0x67af`).

**In Fast Money** the member stands behind the small desk, the mother and the
sister 8 rows higher than behind the family's (`0x3c17`). Two of the
original's slips show there:

- As the second member plays, the family's name is put in the middle by the
  length of the first family's name, whichever family it is (`0x264f`). A
  longer one runs under the desk.
- The first member's points, opened again, stand where two digits would,
  even a single one (`0x2c86`).

### A question

At the bottom, in one line, or two if it's longer than 37 characters: it's
cut at the last space up to the 38th (`0x5b16`).

### Keys

- **A choice** waits for one of its keys, in small letters or capitals, and
  shows it in place of the cursor.
- **A line** shows a cursor after what's typed. Backspace takes back a
  letter, Return ends the line, and small letters turn into capitals. What
  was pressed before it's asked for is thrown away.
- **Keys pressed too soon** wait in the PC's own buffer, 15 at most. The game
  throws them away before a line, a face-off, and "press any key"; any
  other question takes them.
- **A key that makes no character,** an arrow or F2, switches the sound like
  F1 where the game waits for a key, and does nothing where it only looks
  for one (`0x432d`, `0x789f`).

## In Reluva

- **`Screen`** draws, at the original's places. **`Stage`** adds waits,
  tunes, choices and typing to it; **`askFamilies()`** and
  **`RoundScreens`**, **`FastMoneyScreens`** and **`Ending`** are the game's
  screens in their order, and **`Show`** goes from the credits through one
  game after another.
- **`Host`** is all they know of the world: showing a picture for a time,
  keys, tunes and the clock. **`Platform`** is the one the player has, on
  Reluva's window and mixer. `reluva-tool familyfeud watch` has another,
  whose keys and clock are a script's.
- **The picture fills a 4:3 screen,** as it did a CGA monitor: every five
  rows make twelve in a frame of 640 by 480, the rows between two mixed.
- **Controls** are in Game Controls, by what the game waits for: the sound's
  key, ringing in, choices, the champions' list, and a line's Return and
  Backspace. Names and answers are typed as ever. A key is taken for what's
  asked when the game comes to it, so one may be bound to several things.
- **Differences:** which keys switch the sound
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).
- **Wanting no other game** ends the engine's run, which goes back to the
  launcher if the game was started there.

## Sources and checks

- **Where the facts come from:** `menu.exe`, at the addresses given.
- **How it was checked:** the original's program and Reluva played the same
  games, both drawing, and each picture shown was compared to the pixel
  ([how](../TESTING.md#against-the-originals-own-code)).
- **The screen's shape** is the CGA monitor's, not something the program
  says. *(inferred)*

## Open questions

None.
