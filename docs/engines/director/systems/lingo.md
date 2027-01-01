# Director: running Lingo

> **Status:** partial · **Code:** `src/engines/director/lingo/interpreter.cpp`, `src/engines/director/player/player.cpp` · **Checked against:** Battlegammon's menus and boards, and a recording of the original · **Confidence:** from the code unless marked

## Overview

How a movie's scripts are run: what a value is, when each script is
called, and what the commands and properties do. The bytecode itself is in
[scripts.md](../formats/scripts.md). Only what Battlegammon's scripts use
is here. Addresses are in Director 6's player as Battlegammon has it,
`Battlegammon.exe`, loaded at 0x400000.

## How it works

### Values

A value is nothing (void), a whole number, a text, a symbol (`#Up`), a
point, a list, a property list, a member, a sprite, a picture or an
object. No script read has a fraction in it.

Names, symbols and texts are compared without regard to case. A text that
reads as a number is one where a number is wanted *(published)*.

A member is also a number: its cast in the high 16 bits and its own in the
low. The movie's own cast, 1, is written as 0 there (0x4938ad, 0x4938d8),
and 0 is read as 1 (0x4937f5, 0x493848).

### Events

Going into a frame and out of it, in order:

| Event | When |
|---|---|
| `beginSprite` | as the frame a sprite's span begins in is next drawn (0x434835) |
| `enterFrame` | once the frame is drawn |
| `mouseWithin` | once a frame, to the sprite under the mouse (0x4f817c) |
| `exitFrame` | when the frame's time is over (0x4f8027) |

A frame's event goes to every sprite's scripts, from the first channel to
the last, then to the frame's (0x4f5e4f, 0x4f5f76). A mouse event goes to
the one sprite it is for, and to the frame's script if that has no handler
for it. In each place:

1. the behaviours attached to the sprite or the frame, all of them, in
   their order;
2. without one that handles it, the member's own script;
3. for the frame, without either, the movie scripts.

A behaviour is one object for as long as its sprite's span goes on. Its
settings in the score become its properties, with `spriteNum` for its
channel.

The mouse's events are for the topmost sprite under it whose scripts
handle any of them (0x4f9529). With the Matte ink a sprite is under the
mouse only where its picture is (0x4f94cd). A press and a release on the
same sprite are its `mouseDown` and `mouseUp`; released elsewhere, the
first sprite gets `mouseUpOutSide` (0x4f73b8).

### `go`

`go` acts at once (0x496822): the new frame is entered in the middle of
the handler, its sprites there to be changed, and its `enterFrame` sent.
The frame is drawn when the handler is over or calls `updateStage`. The
rest of the handler is still run, but the event that called it goes to no
other script *(inferred)*. An `enterFrame` that goes on to another frame
gets that one's `enterFrame` too, but not a third's (0x4f80fd).

`go frame, movie` opens the other movie the same way. Global variables
stay.

### Sprites changed by scripts

What a script gives a sprite, its member or its place, holds until the
sprite's span is over (0x43a333), whatever the score has in the frames
between. `visible` belongs to the channel and stays *(published)*.

A new `member` brings its own size with it (0x49831f, 0x415289)
*(inferred)*.

`updateStage` draws the stage as it is, in the middle of a handler, and
takes as long as the computer needs for it: nothing else holds it back.
In a recording a piece that moves a pixel with each goes about 1,600
pixels a second, so 0.6 ms each *(confirmed)*, on a computer some ten
years younger than the game. A film loop goes on by a frame with each
*(inferred)*.

### Numbered properties

Instructions 0x5c and 0x5d name a property by its owner's kind and a
number. By their use *(inferred)*:

| Kind | Number and property |
|---|---|
| 6, a sprite | 4 `castNum`, 13 `locH`, 14 `locV`, 25 `visible`, 33 `loc`, 35 `memberNum`, 36 `castLibNum`, 37 `member` |
| 7, the player | 26 `soundLevel` |
| 9, a member | 10 `number`, 17 `foreColor` |

A member that isn't there has the number -1 (0x493f08), which is no
fault; asking it for anything else is one (0x491062). `marker` of a label
that isn't there is 0 *(inferred)*.

### Sounds

`puppetSound channel, member` plays a sound in one of the two channels
and keeps the score's own out of it, until `puppetSound channel, 0`. By a
name it takes a sound alone (0x4895cf, 0x493f2a): a film loop may have the
same name. One that isn't there is a fault.
`the soundLevel` goes from 0 to 7 *(published)*.

### Xtras

Two of Macromedia's are used, by `new(xtra "name")`:

- **FileIO:** `setFilterMask` with a text such as
  `Name (*.ext),*.ext`; `displayOpen` and `displaySave`, which show
  Windows' own boxes and answer the file's path, or an empty text.
- **MUI:** `alert` with a property list: `#title`, `#message`, `#buttons`
  (`#Ok` or `#YesNo`), `#icon`, `#movable`. The answer is the button's
  place, from 1.

## In Reluva

| File | What |
|---|---|
| `lingo/value.cpp` | values, their comparing and arithmetic, and a value read from its text |
| `lingo/chunks.cpp` | parts of a text: characters, words, items, lines |
| `lingo/interpreter.cpp` | `Interpreter`: runs handlers |
| `lingo/built_in.cpp` | functions of values alone |
| `lingo/movie_scripts.cpp` | the scripts of a movie and its casts |
| `player/player.cpp` | `Player`: the events, the mouse, the pace |
| `player/commands.cpp`, `player/properties.cpp` | what scripts call and ask for |
| `player/xtras.cpp`, `player/dialogs.cpp` | the two Xtras, and the boxes they and Windows showed |
| `stage/score_player.cpp` | the sprites as scripts changed them ([stage.md](stage.md)) |

A game's own Xtra is a `ScriptLibrary`, asked for the names nothing else
has.

A script that asks for something that isn't done, or isn't there, ends
there. It is logged once by its name, and the movie goes on. A cursor
whose picture isn't there changes nothing *(inferred)*. Handlers
calling each other more than 64 deep are ended too.

A loop in a script turns 60,000 times a second *(guessed)*, so that one
that counts takes about the time it did, and `updateStage` takes the 0.6
ms of the recording. Where the display holds it up for longer, as with
vertical sync, the updates that were due meanwhile aren't shown, so what
scripts move keeps its speed. A script that waits between its updates has
each shown.

Lists and objects are freed when nothing holds them, so one put inside
itself stays in memory until Reluva ends. None of Battlegammon's scripts
does that.

A file's path is only its name here. FileIO's boxes list the player's
saved games first, then the game's own, and a file is saved nowhere else.
`open "WinHelp <file>"` shows the help in Reluva; no other program is
started. `puppetTransition` does nothing, as the one kind of it used takes
no time.

`reluva-tool director run <game folder> <saves folder> <step>...` plays
with a mouse and keys given as steps, without a window. Each step is
listed with the frame it came in and a checksum of the stage.

## Sources and checks

- **Where the facts come from:** the player's disassembly, at the
  addresses given, and the scripts of Battlegammon. What the commands and
  properties are for is *published*, in Macromedia's manuals.
- **How it was checked:** `director.unit.lingo` runs every instruction and
  function, and scripts that ask for what they can't have;
  `director.unit.player` plays movies made in code: the order of events,
  the mouse's, `go` in the middle of a handler and to another movie, and
  the boxes. Thousands of handlers of random instructions were run with
  the compiler's checks on. Every button of Battlegammon's menu, options
  and setup page was clicked, and its three boards opened in each view
  ([TESTING.md](../games/battlegammon/TESTING.md)).

## Open questions

- How fast a script's loop ran, and how long `updateStage` took, on a
  computer of 1999.
- How fast a film loop goes in a script that waits. In the recording a
  dying piece goes through its frames far faster than 30 a second, so they
  go on with `updateStage` and not by the clock *(inferred)*.
