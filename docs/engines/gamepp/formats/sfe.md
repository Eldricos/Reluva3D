# Game++: players and options (`.sfe`, `FoCom.opt`)

> **Status:** partial · **Code:** `src/engines/gamepp/commands/settings.cpp` · **Checked on:** files the hosted US retail 1.0 wrote · **Confidence:** confirmed unless marked

## Overview

A player is a file `Players/FoCom000.sfe`, numbered from 000, and the
options are `Options/FoCom.opt`, both in the game's `Resource` folder.
What's in them is what the scripts write, value after value, with nothing
to say what each is.

## Layout

All numbers are little-endian. First a string: the player's name, or
`FoCom.opt`. Then values in the order the scripts write them:

| Value | Size |
|---|---|
| Bool | 1, 0 or 1 |
| Int, Float | 4 |
| String | 4 for its length, then its characters |

A new player's file is 1,898 bytes. The options' is 13 when the game
first writes it: the name alone.

## Behaviour

- A new player's file has the first number that's free. The players are
  listed in the order of their files' names.
- Saving writes the whole file again, by the scripts' own list: the same
  script reads it back.

## In Reluva

`SavedValues` reads and writes them; the files go in the game's save
folder. Past the end of a file, or where there's none, everything reads as
0 and empty. A player of the original's can be copied in.

## Sources and checks

- **Where the facts come from:** the scripts that write them, and the
  files the hosted game wrote.
- **How it was checked:** a player of the same name made in both: the two
  `.sfe` are the same byte for byte, and so are the two `.opt`.
  `gamepp.unit.commands` tries made-up ones, one of them damaged.
- **Confidence:** confirmed.

## Open questions

- What each value is: the scripts say, but it isn't listed here.
- The saved games, which nothing has made yet.
