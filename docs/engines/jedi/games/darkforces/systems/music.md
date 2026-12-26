# Dark Forces: the missions' music

> **Status:** done · **Code:** `src/engines/jedi/game/mission_music.cpp`, `src/engines/jedi/world/fight_watch.cpp` · **Checked against:** the original's own code, note by note, in all 14 missions of the copy at hand · **Confidence:** confirmed unless marked

## Overview

Each mission has a calm tune and one for a fight. When enemies notice the player
the music goes over to the second, and some time after they've lost them back to
the first: not at once, but at places the tunes have for it, by a short piece
written for that move.

How iMUSE plays a tune is in [its own page](../../../../../common/audio/imuse.md), and
the files in [gmd.md](../formats/gmd.md). Addresses are `DARK.EXE`'s.

## How it works

### Tunes and moods

A mission has its tunes by its number, `STALK-01.GMD` and `FIGHT-01.GMD` for the first
(a table at `0xe5fec`). The missions 7 to 12 have the notes of 1 to 6 again. The
program keeps the mission's *state* (`0x241c4`):

| State | Tune | When |
|---|---|---|
| 0 | None | Out of a mission |
| 1 | `BOSS`: missions 5, 8, 10, 11 and 14 | Never |
| 2 | `FIGHT` | In a fight |
| 3, 5 | None: *engage* and *explore* have no files | Never |
| 4 | `STALK` | Otherwise, from the start |

The five `BOSS` tunes are in the game, and the others have places to come from them
and to go to them. But nothing in the program sets the state 1 *(from the code)*.

### When it's a fight

The program keeps a time till which the mission is hot (`0xe5fe8`), and a flag for a
fight. Each notice (`0x23910`) adds to it:

- When that time is more than `0x48d` ticks from now, it's set to `0x369` ticks ago.
  The difference is taken without a sign, so that this holds too when it's still to come.
- Otherwise it's put off by `0x1b4` ticks, 3 seconds.
- If it's then still to come, the fight begins, or goes on for `0x1b4` ticks from now.

So the fourth notice in a short time begins a fight. These are notices:

| What | Where |
|---|---|
| An enemy that waits sees the player, or hears them | `0x25fc5` |
| One that waits is told by another, or hears a shot | `0x2662e` |
| One that waits is hit, or caught in an explosion | `0x2672d` |
| One that's awake looks for the player before an attack, whether it sees them or not; only in a fight | `0x2723a`, and `0x278b7` for the sewers' creature |

An enemy that sees the player is told so itself, so it counts twice, and one more for
each that hears it. A fight ends when its time is over (`0x239ae`), which the program
looks at after the mouse bots' turn and before the explosions'.

### From one tune to the other

The tunes have texts among their notes, *markers*, each at a place the music can leave
at or come in at. The program waits for one after the other, and does what they say:

1. **To leave** (`0x248bc`). In the tune that plays, `to B` names the piece to go over by,
   a track of the same file. The end of a fight waits for one with `slow` after
   it, as `to Cslow`; its start for one without. The music jumps to the start of that
   piece, and the notes that sound go on.
2. **To cross** (`0x24a1e`). That piece begins with `fight trans 10,20,30`: the measures at which
   it can be entered for that state. One is taken by chance, and the music jumps
   to beat 4, tick 300, of the measure before it. At `start new` the other tune starts from its beginning,
   and the piece goes on for a quarter of a second beside it.
3. **To enter** (`0x24bb4`). The new tune begins with `from stalk 2,17,32`: the measures at which it
   can be come into from that state. One is taken by chance, up to twice again if it's the one
   it was entered at last, and the music jumps to beat 4, tick 400, of the measure before.

What follows from it:

- **A fight that's over before the music has left** the calm tune leaves it playing: the
  tune has no slow markers. One that begins again before the music has left the fight's
  tune leaves that playing.
- **A change while the piece between the tunes plays** counts at `start new`. If the mood is that of the
  tune the music came from, it goes back to the measure and beat it left at, tick 300.
- **A marker of any other text** ends the wait to leave. The first of a tune is one, at
  tick 100, so a fight that begins in its first 70 milliseconds leaves the calm
  tune playing till the next change.
- **`clear callback`,** where a tune's beginning has named no place for that move, ends the wait to
  enter: the tune plays from there.

### The mission around it

The calm tune starts from its beginning with the mission (`0x129e5`), and ends with it
(`0x12a13`). Dying and starting again change nothing. The menu and the data pad silence the
music and hold it where it is (`0x23e32`, `0x23db8`), and it goes on from there *(from the code)*. It's as loud
as [the settings](menus.md) say.

## In Reluva

- `FightWatch` (`src/engines/jedi/world/fight_watch.h`) tells the mission's host of each change;
  `Actors` and the enemies' parts in `minds.cpp` give it the notices.
- `MissionTunes` (`src/engines/jedi/game/mission_music.h`) waits for the markers. The shared
  `audio::ImuseSequencer` calls it as the music comes to each, on the audio's
  thread. `MissionMusic` puts it on the player that the cut scenes have too.
- `reluva-tool jedi music <install> <mission> stalk:4000 fight:9000` writes what the synthesizer
  is told, and the markers passed.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` and `IMUSE.ENG` at the addresses given, and the
  markers of the 33 files.
- **How the tunes were checked:** DOSBox was stopped in each mission as it played to its General MIDI
  driver, and its memory saved. A processor emulator then ran the original's timer on
  that memory, with the state changed by its own routine, and what it sent was written down.
  Reluva was given the same changes and the same picks. In 126 runs over the 14
  missions, with changes from a twentieth of a second to half a minute apart, all 117,000 notes
  were the same, each on the same channel with the same instrument, volume, pan and bend.
  The original's come up to 7 milliseconds later, one step of its timer, and the way from
  one tune to the other takes it about 15 longer.
- **How the fights were checked:** beside every frame of the fights compared
  ([how](../REVERSE_ENGINEERING.md#methods)): three wins of the Secret Base, one at each
  difficulty, of 38,171 frames; and 120 fights beside enemies in `SEWERS`, `TALAY` and
  `RAMSHED`. Every change came in the same frame.
- **Checked** by `jedi.unit.music`: a fight's beginning and end, the ways between two tunes made for it,
  changes of mind, a tune that's missing, and the menu's silence.
- **Not checked:** the music in the menu, heard beside the original.

## Open questions

None. That the bosses' tunes are never played follows from the code: a boss
fought in the original would show it.
