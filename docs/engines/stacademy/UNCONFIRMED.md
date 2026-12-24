# Star Trek: Starfleet Academy: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **How many can play over a network.** The program's table of players has
  nine places (`0x5e3350`, from the code), and
  [Wikipedia](https://en.wikipedia.org/wiki/Star_Trek:_Starfleet_Academy_(1997_video_game))
  says 32. Three were tried ([network.md](systems/network.md)).

## Seen running, not traced in the code

- **The game goes by time, not by frames.** Turning and speeding up for the
  same time came out nearly the same at 30, 60 and 100 frames a second.
  What's said after a warp comes at the same moments as in
  [a recording](systems/missions.md#beside-a-recording) of version 1.20.
  Whether everything goes so (the AI, mines, repairs, firing) isn't known.
- **Three commands with nothing seen to change**: photon targeting mode,
  disabling weapons and the next subsystem, tried on the first mission's
  bridge ([controls.md](systems/controls.md)).

## Inferred

- **Where a model's pictures are,** and what the points of a ship's other
  scenes are for ([lwo.md](formats/lwo.md), [lws.md](formats/lws.md)).
- **What the values of ships, objects and star systems mean**
  ([definitions.md](formats/definitions.md), [sys.md](formats/sys.md)).

- **Version 1.20 has other pictures for some planets.** In a
  [recording](systems/missions.md#beside-a-recording) of it the banded ones
  (`PLTXT5`, `PLTXT10`, `PLTXT14`) are grey, orange and gold; on the CDs of
  1.00 they're orange, blue and yellow-green, and Reluva draws them so. The
  patch wasn't at hand to look.

## Guessed

- **Other releases' files.** Digital releases are said to exist
  ([Wikipedia](https://en.wikipedia.org/wiki/Star_Trek:_Starfleet_Academy_(1997_video_game)),
  read December 2026). None was at hand. One that keeps the CDs' `MOVIES`
  and `SOUNDS` folders, together or apart, should import; one that names
  them otherwise won't.

## Settled

- **A film's sound** (December 2026): as in recordings of the original
  ([interplay-mve.md](../../common/video/interplay-mve.md)).
