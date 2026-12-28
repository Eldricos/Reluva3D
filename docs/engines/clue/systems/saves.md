# Clue: Murder at Boddy Mansion: saved games

> **Status:** done · **Code:** `src/engines/clue/game/rules.h`, `src/engines/clue/ui/frontend.cpp` · **Checked against:** screenshots of the original · **Confidence:** the screens seen, not traced; the file is Reluva's own

## Overview

Saved games: eight slots, saved from the Esc menu and loaded from the main
menu's Load Game.

## How it works

From the Esc menu, **Save** (when it's a human's turn and nothing is
going on) opens the original's Save window: eight slots; click one,
type its name, OK (or Enter). **Load Game** on the main menu lists them
(as the original's, from screenshots: each name in the small font,
centred in its slot; an empty slot lights under the pointer but does
nothing);
choosing one goes into the mansion and on from where it was saved,
without the deal.

## In Reluva

Reluva neither reads nor writes the original's own saved games, which
`Clue.exe` keeps in a `SaveGames` folder in the game's own data folder
(0x42f308); their names and form haven't been traced
([UNCONFIRMED.md](../UNCONFIRMED.md#the-originals-saved-games)).

They are kept in Reluva's folder for the game, `saves/slot1.sav` ...
`slot8.sav`: text, a header line `reluva-clue-save 1`, the name, then
the game: the players, the rules' state (cards, places, the turn, the
die's random numbers), each computer player's notebook and random
numbers, each human's notepad, and where the suspects stand. A save is
written beside the old one and then put in its place; one that can't be
written leaves the Save Game window up, to try again. The random numbers
are kept as their seed and how many have been drawn, read back by drawing
as many again: `std::mt19937`'s own text isn't the same in every standard
library, and a save has to load on any system Reluva runs on.

The original writes its saves in the install's `Data/Classic/SaveGames`
(the CD's `Data/LangIndepend/SaveGames`), a folder its `placeholder.txt`
is there to make; Clue.exe names the folder (`SaveGames\`, 0x45e1e8),
not the files, and no install seen holds one. A capture of an install
(the content system's P8.6) takes everything in those folders but the
placeholder as the player's own, and never keeps it in a mod.

A damaged save is refused whole. Every value is checked as it's read
against what a game can hold: each card dealt once, the seats and
players there are, squares and rooms of the board, a turn that can go
on, a person's. Nothing is taken from it until all of it has been
checked. Load Game then says "The Saved Game Is Damaged", on the window
that tells of a lost network game, and goes back to the main menu;
resumed from the launcher, it's reported there. A file whose first line
or name can't be read isn't listed: its slot shows as a free one.

## Sources and checks

- **Where the facts come from:** screenshots of the original's Load Game
  screen.
