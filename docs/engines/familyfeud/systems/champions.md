# Family Feud: names and champions

> **Status:** done · **Code:** `src/engines/familyfeud/game/game.h`, `src/engines/familyfeud/formats/player_files.h` · **Checked against:** the original's own code, in whole games · **Confidence:** confirmed unless marked

## Overview

The ten families with the highest winnings are kept in `champs.lst`
([champs-lst.md](../formats/champs-lst.md)). A family can come back as one
of them, to add to what it has won or to lose its place.

## How it works

### Names

In `0x47c9`, for each family that plays.

- If there are champions, the family is asked whether it's one of them. It
  then picks itself from the list with the up and down arrows and Return, or
  Esc for none.
- Otherwise it types a name, of 1 to 15 characters. The name of a champion
  can be typed, and is then another family of that name.
- Family 2 can't take family 1's name either way.
- **The computer's family** gets one of five names in the program, by
  chance, or the next of them if the player has that one.

An empty `champs.lst` is deleted.

### Winnings

After Fast Money the winner's total ([fast-money.md](fast-money.md)) goes on
the list (`0x500b`):

- **A returning champion's** is changed to the new total, which includes the
  old.
- **A new family's** is added at the end. If the list has ten already, it
  takes the tenth's place, even with less.
- The list is then put in order, the highest first. Two with the same stay
  in the order they were.

**A returning champion that loses is taken off the list,** whether to the
other family or to the computer's (`0x5215`). Nobody wins the game when the
computer's family does, so nothing else changes then.

`champs.lst` is written each time the list changes.

### Playing again

The list is shown with the winner marked (`0x539c`), and the game asks for
another. It starts from the names again.

## In Reluva

- **`Game`** takes the families' names, new or from the list, gives the
  computer's family its own, and works out the winnings.
- **`recordWinner()`** puts the winner in the list and takes the loser out.
- Winnings are added up in 32 bits, as in the original, so that a list
  edited by hand can't do harm.
- **`RecordFiles`** reads `champs.lst` and `flags.ff` from the player's saves,
  or from the game's folder the first time, which stays as it is. It writes
  them when the original does. A list left empty is written as an empty
  file, so that the game folder's doesn't come back.

## Sources and checks

- **Where the facts come from:** `menu.exe`, at the addresses given.
- **How it was checked:** in whole games played by the original's own
  program, by a model of these rules and by Reluva, with lists of none, one, three, nine
  and ten champions; the lists they ended with were the same
  ([how](../TESTING.md#against-the-originals-own-code)).
