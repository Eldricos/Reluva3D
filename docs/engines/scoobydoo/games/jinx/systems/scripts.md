# Scooby-Doo! Jinx at the Sphinx: the scripts

> **Status:** partial · **Code:** `src/engines/scoobydoo/formats/scripts.cpp` · **Checked against:** the GSP CD's `Mummy.mms`, read with a script of our own, and the original running in `reluva-tool scoobydoo play` · **Confidence:** inferred from the data and from playing, unless marked

## Overview

The game's places, the people in them, what can be clicked, what is said
and what happens are data, not code: the 1,666 entries of `Mummy.mms`
([its layout](../formats/mmfw.md#the-scripts-table)). Each entry is
named and has a class, and an entry's records are its class's fields.
This page says what the records were found to mean: first from their
names and numbers, then by playing the game with what they said, which
worked at each step tried, from the rug game to the Sphinx's door
([running the game](running.md#the-third-and-fourth-clues-and-the-sphinxs-door)).

## How it works

### The application and its scenes

Entry 0, `theMummyApplication`, lists every scene, from
`theGameCenterScene` to `theBrandScene`, then the cursors, the common
data, the suspects and the clues. A place that changes as the story
goes on is more than one scene: the dock is
`theBoatDockNoPullyScene`, `theBoatDockPullyCompletedScene` and
`theBoatDockEmptyScene`, and the pyramid's corridor is one scene with
Daphne and one without.

Most places are a `GenericScene` that names a `CommonInteractionScene`.
Its records are pairs: a kind, and a number or an entry.

| Kind | What it is |
|---|---|
| 0 | The scene's number, its own and not the place's |
| 1 | Its music: a sound in `Mummy.MMA`, as 1142 is `DigSite.aif` and 1144 `GameCenter.aif` |
| 2 | Its exits (`ExitMolecule`) |
| 3 | The gang and others in it (`AvatarInstance`), each at a point |
| 4, 5 | The sequences played on coming in and going out, by where from or to |
| 8 | What can be clicked (`Clickable`), each with its animation |
| 9 | The toolbar |
| 10 | Its pictures that come and go (`PictureObject`), each numbered and at a point |
| 19 | Its logic statements (`LogicStatementPool`) |
| 23 | Its sequences (`SequenceSet`), numbered in order |

The puzzles have classes of their own, such as `BoatPuzzleScene`,
`SuspectsAndCluesScene` and `MiniComputerGameScene`, with their levels
as data: the boat puzzle's counterweights and its fish, for each of its
nine levels, are `BoatPuzzleCounterweightList` and
`BoatPuzzleFishCount` entries.

### Places

An exit's record is the place it leads to, then the rectangle that is
clicked, left, top, right and bottom, then the cursor shown over it.
The places' numbers are those byte 123 of a save holds
([saves](running.md#the-way-to-the-stone)), which fits it holding the
place:

| Place | Where |
|---|---|
| 12 | The camp |
| 13 | The souvenir stall by the pyramid |
| 14 | The pyramid, outside |
| 15, 16 | The pyramid's entrance, and its corridor |
| 18, 20 | The servants' chamber, and the King's Chamber |
| 19 | The fruit stall |
| 21 | The market |
| 22, 23 | Joseph's rug tent, and its rug game |
| 24, 25, 26 | Papyrus Pizza, its bottle game, and its prize machine |
| 27, 28, 29 | The boat trip, the dock, and the pulley puzzle |
| 31 | The dig site |
| 33, 34 | The Sphinx's rear, and its front |
| 35, 36 | The Sphinx's inside, and its hidden chamber |
| 38 | The large map |

### Logic statements

A `LogicStatement` is the rule for one thing that can happen in a scene:
a list of pairs, all but the last a condition, the last what to play.

| Kind | Meaning |
|---|---|
| 0 | What happened: 0 a click, 1 an item used from the toolbar, 3 the scene entered |
| 1 | The item used |
| 2 | The person clicked |
| 3 | The picture object or clickable clicked, by its number |
| 4 | The exit clicked, by the place it leads to |
| 5 | The place the gang came from |
| 6, 7 | An item the gang has, or hasn't |
| 8 | How the next value is compared: 0 equal, 1 not equal |
| 9, 11 | A variable, and the value it is compared with |
| 10, 12 | A flag, and the value it is compared with |
| 14 | The sequence to play, by its number in the scene's set |

`theDigSiteOnClickOnCharcoal` is "a click, on picture object 7: play
sequence 29"; `theSphinxRearClickWithPoinsettaStone` is "an item used,
on the exit to place 35, the item 11: play sequence 274".

### Sequences

A `Sequence` is a list of steps, an operation and its numbers:

| Step | What it does |
|---|---|
| 0, 1, 33 | Who speaks, the line they say, and waiting for it to end |
| 2, 3 | A person, and what they do |
| 4 | A wait, the number in milliseconds *(guessed)* |
| 7, 8 | An item given, or taken away |
| 9 | Going to a place |
| 14 | A picture object shown, or hidden if it is shown |
| 29, 30 | A variable set, and its value |
| 31, 32 | A flag set, and its value |

Picking up the charcoal, for one, is three lines, the charcoal's picture
hidden, item 2 given, and flag 3 cleared; finding the stone turns the
five flagstones' pictures over, takes the map (item 10) away and gives the stone
(item 11).

### Animations

An `Animation` entry is a run of 10-byte records, each a kind and four
numbers, then the animation's name. The game's people, the places'
backgrounds and the things that react to a click are each one: a
`Clickable` names its animation, as the dig site's tent names
`DSclickTent`. All 134 read as this table says, with no record left
over:

| Kind | Numbers | What it is |
|---|---|---|
| 0, 3 | 0 | The first and fourth records, always 0 |
| 1 | The number of layers | The second record: the layers it draws in, numbered from 0. No layer past it is used |
| 2 | 0 to 4 | The third record, its meaning not known |
| 5 | A mark, and a time | A frame begins. The mark is 0, or a number for a part that starts here; the last frame's is 32767. The time is how long it shows, in milliseconds: 83 most often, a twelfth of a second. 65535 is a frame that waits |
| 6 | A layer, its number plus one or 65535, and a point | What the layer shows from this frame on: at the point, or nothing (65535) |
| 7 | A picture, and its file | The picture the layer before it shows now; without it, a layer keeps its picture and moves |
| 8 | Two numbers | Before a sound, mostly `1 1` |
| 9 | A sound, and its file | A sound played at the frame |
| 10, 11 | A number | Not known: 10 is 0 to 5, 11 is 1 to 8 in most, and 178, 179, 180 and 228 in the prize machine's lights and coin and the toolbar's main menu |

Pictures and sounds are named as in the rest of the script, by their
number and the file's: `DSclickTent`'s first picture is 67 in
`Mummy.MMP`, `DSclickTent_HS`, and its first sound 1165 in `Mummy.MMA`,
`DSclickFireworks01.aif`. The parts by mark fit what a click does: the
tent holds still on its first part, and its three other parts are the
fireworks the gang set off by clicking it, one each time *(inferred)*.

Among the prize machine's animations are prizes named
`RGprizeScarab` and `RGprizeSSnacks`, so the coins probably buy the
scarab's other half there *(guessed)*.

### Items, flags and variables

The items (`InventoryData`) are numbered from 0: half a scarab, the
whole scarab, the charcoal, the coin, the flashlight, the papyrus (the
napkin), the charcoal and papyrus together, the statue, two
sarcophagus pictures, the map and the Poinsettia Stone.

Of the flags and variables, these were read from where they are set and
tested:

- **Flag 3:** the charcoal is still at the dig site.
- **Flag 62:** the large map has been looked at.
- **Flag 71:** the Sphinx's door is open.
- **Flag 88:** the napkin has been taken.
- **Variable 20:** the Scooby Snacks still needed to go into the
  Sphinx: 2, 3 or 4 by the level.
- **Variables 7 and 8:** at the finale, the suspect named and the one
  who did it, numbered 0 Helmut, 1 Starry, 2 Ishmael, 3 Joseph and 4 the
  Turnbuckles. That the culprit is a variable suggests it changes from
  one game to another *(guessed)*.

## In Reluva

`src/engines/scoobydoo/formats/scripts.cpp` (`ScriptFile`) reads the
classes and entries, and gives an entry's records as bytes and the entry
a reference names. `reluva-tool scoobydoo mms-dump <file> [entry...]`
prints entries as this page reads them, such as
`theDigSiteOnClickOnCharcoal`:

```text
#1242 theDigSiteOnClickOnCharcoal [LogicStatement] x3
    0 0 0 0 0
    3 7 0 0 0
    14 29 0 0 0
```

`ScriptFile::readAnimation` reads an animation as frames, each with its
layers' changes, pictures, sounds and other events, and
`reluva-tool scoobydoo mms-animation <file> <entry>...` prints them.
What the other classes' fields mean isn't read by the code yet: no
scene, logic statement or sequence is run from them, and no animation
is drawn.

## Sources and checks

- **Where the facts come from:** `Mummy.mms` from the GSP CD, its
  entries' names, classes and records, read with `mms-dump`.
- **The animations' pictures and sounds:** their numbers looked up in
  the resource files with `mmfw-list`, and every animation read by
  `mms-animation` without an error.
- **How it was checked:** each meaning above was used to play: the exits'
  rectangles were clicked, the pictures' points found the charcoal and
  the napkin, the boat puzzle's weights solved it, and the rug tent's
  rectangle led to its game.

## Open questions

- The animations' third record, and their kinds 8, 10 and 11; whether
  a point is a picture's corner or its own origin.
- The rest of most classes' fields.
- The steps and kinds not listed, such as step 15 and 16 and kind 13.
- Whether the culprit changes between games, and how it is chosen.
